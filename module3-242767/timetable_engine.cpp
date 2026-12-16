#include "timetable_engine.h"
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <cstdio>
#include <cstring>
#include <algorithm>

static volatile sig_atomic_t g_alarm_ticks = 0;
static sem_t *g_alarm_sem_ptr = nullptr;

static void sigalrm_handler(int sig) {
    (void)sig;
    g_alarm_ticks++;
    if (g_alarm_sem_ptr) {
        sem_post(g_alarm_sem_ptr);
    }
    alarm(4);
}

TimetableEngine::TimetableEngine()
    : gen_pid(-1), fifo_out_fd(-1), fifo_in_fd(-1), gen_reader_active(false),
      cache_hits(0), cache_misses(0), train_interval_ms(1800), running(false) {
    pipe_from_gen[0] = -1;
    pipe_from_gen[1] = -1;
    pipe_to_gen[0] = -1;
    pipe_to_gen[1] = -1;
    pthread_mutex_init(&mtx_cache, nullptr);
    pthread_mutex_init(&mtx_gen, nullptr);
    sem_init(&sem_alarm, 0, 0);
    g_alarm_sem_ptr = &sem_alarm;
}

TimetableEngine::~TimetableEngine() {
    stop();
    pthread_mutex_destroy(&mtx_cache);
    pthread_mutex_destroy(&mtx_gen);
    sem_destroy(&sem_alarm);
}

void TimetableEngine::stopScheduleGeneratorLocked() {
    if (pipe_to_gen[1] >= 0) {
        close(pipe_to_gen[1]);
        pipe_to_gen[1] = -1;
    }
    if (gen_pid > 0) {
        kill(gen_pid, SIGTERM);
        waitpid(gen_pid, nullptr, 0);
        gen_pid = -1;
    }
    if (gen_reader_active) {
        pthread_join(gen_reader_tid, nullptr);
        gen_reader_active = false;
    }
    if (pipe_from_gen[0] >= 0) {
        close(pipe_from_gen[0]);
        pipe_from_gen[0] = -1;
    }
}

void TimetableEngine::spawnScheduleGeneratorLocked() {
    if (pipe(pipe_from_gen) != 0) return;
    if (pipe(pipe_to_gen) != 0) {
        close(pipe_from_gen[0]);
        close(pipe_from_gen[1]);
        return;
    }

    gen_pid = fork();
    if (gen_pid == 0) {
        dup2(pipe_to_gen[0], STDIN_FILENO);
        dup2(pipe_from_gen[1], STDOUT_FILENO);
        close(pipe_to_gen[0]);
        close(pipe_to_gen[1]);
        close(pipe_from_gen[0]);
        close(pipe_from_gen[1]);

        char env_interval[32];
        std::snprintf(env_interval, sizeof(env_interval), "TRAIN_INTERVAL_MS=%d", train_interval_ms);

        char *argv[] = {(char *)"./schedule_gen", nullptr};
        char *envp[] = {env_interval, nullptr};
        execve("./schedule_gen", argv, envp);
        _exit(1);
    }

    close(pipe_to_gen[0]);
    pipe_to_gen[0] = -1;
    close(pipe_from_gen[1]);
    pipe_from_gen[1] = -1;

    if (gen_pid > 0) {
        pthread_create(&gen_reader_tid, nullptr, genPipeReaderFunc, this);
        gen_reader_active = true;
    }
}

void TimetableEngine::start() {
    if (running) return;
    running = true;

    struct sigaction sa;
    sa.sa_handler = sigalrm_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGALRM, &sa, nullptr);
    alarm(4);

    mkfifo(FIFO_M3_TO_M1, 0666);
    mkfifo(FIFO_M2_TO_M3, 0666);
    fifo_out_fd = open(FIFO_M3_TO_M1, O_RDWR);
    fifo_in_fd = open(FIFO_M2_TO_M3, O_RDWR);

    pthread_mutex_lock(&mtx_gen);
    spawnScheduleGeneratorLocked();
    pthread_mutex_unlock(&mtx_gen);

    pthread_create(&report_reader_tid, nullptr, reportReaderFunc, this);

    pthread_attr_t sched_attr;
    pthread_attr_init(&sched_attr);
    pthread_attr_setinheritsched(&sched_attr, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&sched_attr, SCHED_OTHER);
    pthread_create(&evictor_tid, &sched_attr, evictorThreadFunc, this);
    pthread_attr_destroy(&sched_attr);
}

void TimetableEngine::stop() {
    if (!running) return;
    running = false;
    alarm(0);
    sem_post(&sem_alarm);

    pthread_mutex_lock(&mtx_gen);
    stopScheduleGeneratorLocked();
    pthread_mutex_unlock(&mtx_gen);

    if (fifo_out_fd >= 0) {
        close(fifo_out_fd);
        fifo_out_fd = -1;
    }
    if (fifo_in_fd >= 0) {
        close(fifo_in_fd);
        fifo_in_fd = -1;
    }

    pthread_join(report_reader_tid, nullptr);
    pthread_join(evictor_tid, nullptr);

    unlink(FIFO_M3_TO_M1);
    unlink(FIFO_M2_TO_M3);
}

void TimetableEngine::setTrainIntervalMs(int interval_ms) {
    if (interval_ms < 300) interval_ms = 300;
    if (interval_ms > 5000) interval_ms = 5000;

    pthread_mutex_lock(&mtx_gen);
    train_interval_ms = interval_ms;
    if (running && pipe_to_gen[1] >= 0) {
        write(pipe_to_gen[1], &train_interval_ms, sizeof(int));
    }
    pthread_mutex_unlock(&mtx_gen);
}

int TimetableEngine::getTrainIntervalMs() const {
    return train_interval_ms;
}

bool TimetableEngine::lookupRouteCache(const QString &route) {
    pthread_mutex_lock(&mtx_cache);
    auto it = std::find(lru_frames.begin(), lru_frames.end(), route);
    bool hit = (it != lru_frames.end());
    if (hit) {
        lru_frames.erase(it);
        lru_frames.push_front(route);
        cache_hits++;
    } else {
        if (lru_frames.size() >= 4) {
            lru_frames.pop_back();
        }
        lru_frames.push_front(route);
        cache_misses++;
    }
    pthread_mutex_unlock(&mtx_cache);
    return hit;
}

int TimetableEngine::getCacheHits() {
    pthread_mutex_lock(&mtx_cache);
    int h = cache_hits;
    pthread_mutex_unlock(&mtx_cache);
    return h;
}

int TimetableEngine::getCacheMisses() {
    pthread_mutex_lock(&mtx_cache);
    int m = cache_misses;
    pthread_mutex_unlock(&mtx_cache);
    return m;
}

int TimetableEngine::getAlarmTicks() const {
    return g_alarm_ticks;
}

std::vector<DepartureRecord> TimetableEngine::fetchDepartures() {
    pthread_mutex_lock(&mtx_cache);
    std::vector<DepartureRecord> out(departure_logs.begin(), departure_logs.end());
    departure_logs.clear();
    pthread_mutex_unlock(&mtx_cache);
    return out;
}

void *TimetableEngine::genPipeReaderFunc(void *arg) {
    auto *self = static_cast<TimetableEngine *>(arg);
    TrainPacket pkt;
    while (self->running) {
        ssize_t n = read(self->pipe_from_gen[0], &pkt, sizeof(TrainPacket));
        if (n == sizeof(TrainPacket)) {
            if (self->fifo_out_fd >= 0) {
                write(self->fifo_out_fd, &pkt, sizeof(TrainPacket));
            }
        } else {
            break;
        }
    }
    return nullptr;
}

void *TimetableEngine::reportReaderFunc(void *arg) {
    auto *self = static_cast<TimetableEngine *>(arg);
    PlatformReport rep;
    while (self->running) {
        ssize_t n = read(self->fifo_in_fd, &rep, sizeof(PlatformReport));
        if (n == sizeof(PlatformReport)) {
            QString routeName = QString::fromUtf8(rep.route);
            bool hit = self->lookupRouteCache(routeName);
            QString platLabel = rep.rerouted
                                    ? QString("Platform %1 (Rerouted)").arg(rep.platform_id)
                                    : QString("Platform %1").arg(rep.platform_id);

            pthread_mutex_lock(&self->mtx_cache);
            self->departure_logs.push_back({
                rep.train_id,
                routeName,
                platLabel,
                rep.turnaround_sec,
                hit ? "CACHE HIT (LRU)" : "CACHE MISS",
                rep.rerouted != 0
            });
            if (self->departure_logs.size() > 50) self->departure_logs.pop_front();
            pthread_mutex_unlock(&self->mtx_cache);
        } else if (n <= 0) {
            break;
        }
    }
    return nullptr;
}

void *TimetableEngine::evictorThreadFunc(void *arg) {
    auto *self = static_cast<TimetableEngine *>(arg);
    while (self->running) {
        sem_wait(&self->sem_alarm);
        if (!self->running) break;

        pthread_mutex_lock(&self->mtx_cache);
        if (self->lru_frames.size() > 4) {
            self->lru_frames.pop_back();
        }
        pthread_mutex_unlock(&self->mtx_cache);
    }
    return nullptr;
}

CacheBenchmarkResult TimetableEngine::runCacheBenchmark() {
    std::vector<int> trace = {1, 2, 3, 1, 4, 2, 5, 1, 2, 3, 4, 5, 1, 2, 1, 3};
    int capacity = 3;

    std::deque<int> lru;
    int lru_hits = 0;
    for (int page : trace) {
        auto it = std::find(lru.begin(), lru.end(), page);
        if (it != lru.end()) {
            lru_hits++;
            lru.erase(it);
            lru.push_front(page);
        } else {
            if (static_cast<int>(lru.size()) == capacity) lru.pop_back();
            lru.push_front(page);
        }
    }

    std::vector<int> frames(capacity, -1);
    std::vector<int> ref_bit(capacity, 0);
    int pointer = 0, clock_hits = 0;
    for (int page : trace) {
        bool found = false;
        for (int i = 0; i < capacity; ++i) {
            if (frames[i] == page) {
                clock_hits++;
                ref_bit[i] = 1;
                found = true;
                break;
            }
        }
        if (!found) {
            while (ref_bit[pointer] == 1) {
                ref_bit[pointer] = 0;
                pointer = (pointer + 1) % capacity;
            }
            frames[pointer] = page;
            ref_bit[pointer] = 1;
            pointer = (pointer + 1) % capacity;
        }
    }

    double total = static_cast<double>(trace.size());
    return {(lru_hits / total) * 100.0, (clock_hits / total) * 100.0};
}