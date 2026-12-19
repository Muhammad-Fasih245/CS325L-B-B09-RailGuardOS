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
      last_event{0, 2, ""}, event_seq(0),
      q1_count(0), q2_count(0), q3_count(0), last_snapshot_total(0),
      train_interval_ms(1800), running(false) {
    pipe_from_gen[0] = -1;
    pipe_from_gen[1] = -1;
    pipe_to_gen[0] = -1;
    pipe_to_gen[1] = -1;
    pthread_mutex_init(&mtx_mlq, nullptr);
    pthread_mutex_init(&mtx_gen, nullptr);
    sem_init(&sem_alarm, 0, 0);
    g_alarm_sem_ptr = &sem_alarm;
}

TimetableEngine::~TimetableEngine() {
    stop();
    pthread_mutex_destroy(&mtx_mlq);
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
    pthread_create(&snapshot_tid, &sched_attr, snapshotThreadFunc, this);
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
    pthread_join(snapshot_tid, nullptr);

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

int TimetableEngine::classifyQueueLevel(const QString &route, QString &labelOut) const {
    if (route.contains("Express Train", Qt::CaseInsensitive) || route.contains("VIP", Qt::CaseInsensitive)) {
        labelOut = "Q1 • VIP (P10)";
        return 1;
    }
    if (route.contains("Freight", Qt::CaseInsensitive)) {
        labelOut = "Q3 • Freight (P2)";
        return 3;
    }
    labelOut = "Q2 • Express (P8)";
    return 2;
}

int TimetableEngine::getQ1Count() {
    pthread_mutex_lock(&mtx_mlq);
    int c = q1_count;
    pthread_mutex_unlock(&mtx_mlq);
    return c;
}

int TimetableEngine::getQ2Count() {
    pthread_mutex_lock(&mtx_mlq);
    int c = q2_count;
    pthread_mutex_unlock(&mtx_mlq);
    return c;
}

int TimetableEngine::getQ3Count() {
    pthread_mutex_lock(&mtx_mlq);
    int c = q3_count;
    pthread_mutex_unlock(&mtx_mlq);
    return c;
}

int TimetableEngine::getAlarmTicks() const {
    return g_alarm_ticks;
}

std::vector<QString> TimetableEngine::getQueueLaneSnapshot(int level) {
    pthread_mutex_lock(&mtx_mlq);
    std::vector<QString> out;
    if (level == 1) {
        out.assign(q1_recent.begin(), q1_recent.end());
    } else if (level == 2) {
        out.assign(q2_recent.begin(), q2_recent.end());
    } else if (level == 3) {
        out.assign(q3_recent.begin(), q3_recent.end());
    }
    pthread_mutex_unlock(&mtx_mlq);
    return out;
}

QueueEvent TimetableEngine::getLastQueueEvent() {
    pthread_mutex_lock(&mtx_mlq);
    QueueEvent ev = last_event;
    pthread_mutex_unlock(&mtx_mlq);
    return ev;
}

std::vector<DepartureRecord> TimetableEngine::fetchDepartures() {
    pthread_mutex_lock(&mtx_mlq);
    std::vector<DepartureRecord> out(departure_logs.begin(), departure_logs.end());
    departure_logs.clear();
    pthread_mutex_unlock(&mtx_mlq);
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
            QString queueLabel;
            int level = self->classifyQueueLevel(routeName, queueLabel);
            QString chip = QString("TR-%1 • %2").arg(rep.train_id).arg(routeName);
            QString platLabel = rep.rerouted
                                    ? QString("Platform %1 (Rerouted)").arg(rep.platform_id)
                                    : QString("Platform %1").arg(rep.platform_id);

            pthread_mutex_lock(&self->mtx_mlq);
            if (level == 1) {
                self->q1_count++;
                self->q1_recent.push_front(chip);
                if (self->q1_recent.size() > 4) self->q1_recent.pop_back();
            } else if (level == 2) {
                self->q2_count++;
                self->q2_recent.push_front(chip);
                if (self->q2_recent.size() > 4) self->q2_recent.pop_back();
            } else {
                self->q3_count++;
                self->q3_recent.push_front(chip);
                if (self->q3_recent.size() > 4) self->q3_recent.pop_back();
            }
            self->event_seq++;
            self->last_event = {self->event_seq, level, routeName};

            self->departure_logs.push_back({
                rep.train_id,
                routeName,
                platLabel,
                rep.turnaround_sec,
                queueLabel,
                level,
                rep.rerouted != 0
            });
            if (self->departure_logs.size() > 50) self->departure_logs.pop_front();
            pthread_mutex_unlock(&self->mtx_mlq);
        } else if (n <= 0) {
            break;
        }
    }
    return nullptr;
}

void *TimetableEngine::snapshotThreadFunc(void *arg) {
    auto *self = static_cast<TimetableEngine *>(arg);
    while (self->running) {
        sem_wait(&self->sem_alarm);
        if (!self->running) break;

        pthread_mutex_lock(&self->mtx_mlq);
        self->last_snapshot_total = self->q1_count + self->q2_count + self->q3_count;
        pthread_mutex_unlock(&self->mtx_mlq);
    }
    return nullptr;
}

SchedCompareResult TimetableEngine::runTimetableBenchmark() {
    struct Job {
        int burst;
        int priority;
    };

    std::vector<Job> jobs = {
        {6, 2}, {2, 8}, {4, 5}, {1, 10},
        {5, 2}, {3, 8}, {4, 5}, {2, 8}
    };

    double fcfsWait = 0.0;
    double fcfsTat = 0.0;
    double elapsed = 0.0;
    for (const auto &j : jobs) {
        fcfsWait += elapsed;
        elapsed += j.burst;
        fcfsTat += elapsed;
    }

    std::vector<Job> ordered = jobs;
    std::stable_sort(ordered.begin(), ordered.end(), [](const Job &a, const Job &b) {
        return a.priority > b.priority;
    });

    double prioWait = 0.0;
    double prioTat = 0.0;
    elapsed = 0.0;
    for (const auto &j : ordered) {
        prioWait += elapsed;
        elapsed += j.burst;
        prioTat += elapsed;
    }

    double n = static_cast<double>(jobs.size());
    return {fcfsWait / n, prioWait / n, fcfsTat / n, prioTat / n};
}
