#include "platforms_engine.h"
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <cstdio>
#include <cstring>
#include <algorithm>

static volatile sig_atomic_t g_sigchld_events = 0;

static void sigchld_handler(int sig) {
    (void)sig;
    g_sigchld_events++;
}

PlatformsEngine::PlatformsEngine()
    : fifo_in_fd(-1), fifo_out_fd(-1), train_pgid(0),
      rr_cursor(0), active_workers(0), completed_trips(0), diverted_trains(0), running(false) {
    pthread_mutex_init(&mtx_platforms, nullptr);
    pthread_cond_init(&cond_workers_done, nullptr);
    sem_init(&sem_free_platforms, 0, 4);
    sem_init(&sem_pending_trains, 0, 0);

    for (int i = 0; i < 4; ++i) {
        platform_slots[i] = {i + 1, false, false, 0, "IDLE", -1, 0};
    }
}

PlatformsEngine::~PlatformsEngine() {
    stop();
    pthread_mutex_destroy(&mtx_platforms);
    pthread_cond_destroy(&cond_workers_done);
    sem_destroy(&sem_free_platforms);
    sem_destroy(&sem_pending_trains);
}

void PlatformsEngine::start() {
    if (running) return;
    running = true;

    struct sigaction sa;
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa, nullptr);

    mkfifo(FIFO_M1_TO_M2, 0666);
    mkfifo(FIFO_M2_TO_M3, 0666);
    fifo_in_fd = open(FIFO_M1_TO_M2, O_RDWR);
    fifo_out_fd = open(FIFO_M2_TO_M3, O_RDWR);

    pthread_create(&reader_tid, nullptr, readerThreadFunc, this);

    pthread_attr_t stack_attr;
    pthread_attr_init(&stack_attr);
    pthread_attr_setstacksize(&stack_attr, 2 * 1024 * 1024);
    pthread_create(&allocator_tid, &stack_attr, allocatorThreadFunc, this);
    pthread_attr_destroy(&stack_attr);
}

void PlatformsEngine::stop() {
    if (!running) return;
    running = false;
    sem_post(&sem_pending_trains);
    sem_post(&sem_free_platforms);

    if (fifo_in_fd >= 0) {
        close(fifo_in_fd);
        fifo_in_fd = -1;
    }

    pthread_join(reader_tid, nullptr);
    pthread_join(allocator_tid, nullptr);

    pthread_mutex_lock(&mtx_platforms);
    pid_t pg = train_pgid;
    pthread_mutex_unlock(&mtx_platforms);

    if (pg > 0 && pg != getpgrp() && kill(-pg, 0) == 0) {
        kill(-pg, SIGTERM);
    }

    pthread_mutex_lock(&mtx_platforms);
    while (active_workers > 0) {
        pthread_cond_wait(&cond_workers_done, &mtx_platforms);
    }
    pthread_mutex_unlock(&mtx_platforms);

    if (fifo_out_fd >= 0) {
        close(fifo_out_fd);
        fifo_out_fd = -1;
    }

    while (waitpid(-1, nullptr, WNOHANG) > 0) {}

    unlink(FIFO_M1_TO_M2);
    unlink(FIFO_M2_TO_M3);
}

bool PlatformsEngine::togglePlatformOutage(int idx) {
    if (idx < 0 || idx >= 4) return false;

    pthread_mutex_lock(&mtx_platforms);
    if (!platform_slots[idx].offline) {
        int healthy = 0;
        for (int i = 0; i < 4; ++i) {
            if (!platform_slots[i].offline) healthy++;
        }
        // Keep at least 1 platform online so the railway network stays operational
        if (healthy <= 1) {
            pthread_mutex_unlock(&mtx_platforms);
            return false;
        }
        platform_slots[idx].offline = true;
        if (!platform_slots[idx].occupied) {
            sem_trywait(&sem_free_platforms);
        }
    } else {
        platform_slots[idx].offline = false;
        if (!platform_slots[idx].occupied) {
            sem_post(&sem_free_platforms);
        }
    }
    pthread_mutex_unlock(&mtx_platforms);
    return true;
}

std::vector<PlatformSlot> PlatformsEngine::getPlatformSnapshot() {
    pthread_mutex_lock(&mtx_platforms);
    std::vector<PlatformSlot> copy(platform_slots, platform_slots + 4);
    pthread_mutex_unlock(&mtx_platforms);
    return copy;
}

int PlatformsEngine::getCompletedTrips() {
    pthread_mutex_lock(&mtx_platforms);
    int c = completed_trips;
    pthread_mutex_unlock(&mtx_platforms);
    return c;
}

int PlatformsEngine::getDivertedCount() {
    pthread_mutex_lock(&mtx_platforms);
    int d = diverted_trains;
    pthread_mutex_unlock(&mtx_platforms);
    return d;
}

int PlatformsEngine::getHealthyPlatformCount() {
    pthread_mutex_lock(&mtx_platforms);
    int healthy = 0;
    for (int i = 0; i < 4; ++i) {
        if (!platform_slots[i].offline) healthy++;
    }
    pthread_mutex_unlock(&mtx_platforms);
    return healthy;
}

int PlatformsEngine::getActivePlatformCount() {
    pthread_mutex_lock(&mtx_platforms);
    int active = 0;
    for (int i = 0; i < 4; ++i) {
        if (platform_slots[i].occupied) active++;
    }
    pthread_mutex_unlock(&mtx_platforms);
    return active;
}

pid_t PlatformsEngine::getTrainProcessGroup() const {
    return train_pgid;
}

bool PlatformsEngine::isBankerSafe(int free_healthy, int total_healthy) {
    if (total_healthy <= 0) return false;
    return free_healthy >= 1;
}

void *PlatformsEngine::readerThreadFunc(void *arg) {
    auto *self = static_cast<PlatformsEngine *>(arg);
    ClearedTrain train;
    while (self->running) {
        ssize_t n = read(self->fifo_in_fd, &train, sizeof(ClearedTrain));
        if (n == sizeof(ClearedTrain)) {
            pthread_mutex_lock(&self->mtx_platforms);
            self->incoming_trains.push_back(train);
            pthread_mutex_unlock(&self->mtx_platforms);
            sem_post(&self->sem_pending_trains);
        } else if (n <= 0) {
            break;
        }
    }
    return nullptr;
}

void *PlatformsEngine::allocatorThreadFunc(void *arg) {
    auto *self = static_cast<PlatformsEngine *>(arg);
    while (self->running) {
        sem_wait(&self->sem_pending_trains);
        if (!self->running) break;

        sem_wait(&self->sem_free_platforms);
        if (!self->running) break;

        pthread_mutex_lock(&self->mtx_platforms);
        if (self->incoming_trains.empty()) {
            pthread_mutex_unlock(&self->mtx_platforms);
            sem_post(&self->sem_free_platforms);
            continue;
        }

        int free_healthy = 0;
        int total_healthy = 0;
        for (int i = 0; i < 4; ++i) {
            if (!self->platform_slots[i].offline) {
                total_healthy++;
                if (!self->platform_slots[i].occupied) free_healthy++;
            }
        }

        if (!self->isBankerSafe(free_healthy, total_healthy)) {
            pthread_mutex_unlock(&self->mtx_platforms);
            continue;
        }

        // Load-balanced + fault-aware allocation:
        // Skips any OFFLINE or OCCUPIED platform and picks the healthy free platform
        // with the lowest served count.
        int preferred_idx = self->rr_cursor;
        int chosen_idx = -1;
        int min_served = 1e9;
        for (int offset = 0; offset < 4; ++offset) {
            int idx = (preferred_idx + offset) % 4;
            if (!self->platform_slots[idx].offline && !self->platform_slots[idx].occupied) {
                if (self->platform_slots[idx].served_count < min_served) {
                    min_served = self->platform_slots[idx].served_count;
                    chosen_idx = idx;
                }
            }
        }

        if (chosen_idx < 0) {
            pthread_mutex_unlock(&self->mtx_platforms);
            continue;
        }

        bool diverted = (total_healthy < 4) && (chosen_idx != preferred_idx || self->platform_slots[preferred_idx].offline);
        if (diverted) {
            self->diverted_trains++;
        }

        ClearedTrain current = self->incoming_trains.front();
        self->incoming_trains.pop_front();

        self->rr_cursor = (chosen_idx + 1) % 4;
        self->platform_slots[chosen_idx].occupied = true;
        self->platform_slots[chosen_idx].train_id = current.train_id;
        self->platform_slots[chosen_idx].route = QString::fromUtf8(current.route);
        self->active_workers++;
        pthread_mutex_unlock(&self->mtx_platforms);

        auto *job = new WorkerJob{self, chosen_idx, current, diverted};
        pthread_t worker_tid;
        pthread_attr_t detached_attr;
        pthread_attr_init(&detached_attr);
        pthread_attr_setdetachstate(&detached_attr, PTHREAD_CREATE_DETACHED);
        if (pthread_create(&worker_tid, &detached_attr, platformWorkerThreadFunc, job) != 0) {
            delete job;
            pthread_mutex_lock(&self->mtx_platforms);
            bool still_offline = self->platform_slots[chosen_idx].offline;
            self->platform_slots[chosen_idx].occupied = false;
            self->platform_slots[chosen_idx].train_id = 0;
            self->platform_slots[chosen_idx].route = "IDLE";
            self->active_workers--;
            if (self->active_workers == 0) pthread_cond_signal(&self->cond_workers_done);
            pthread_mutex_unlock(&self->mtx_platforms);
            if (!still_offline) sem_post(&self->sem_free_platforms);
        }
        pthread_attr_destroy(&detached_attr);
    }
    return nullptr;
}

void *PlatformsEngine::platformWorkerThreadFunc(void *arg) {
    auto *job = static_cast<WorkerJob *>(arg);
    PlatformsEngine *self = job->self;
    int chosen_idx = job->slot_idx;
    ClearedTrain current = job->train;
    bool was_diverted = job->was_diverted;
    delete job;

    pthread_mutex_lock(&self->mtx_platforms);
    pid_t target_pgid = 0;
    if (self->train_pgid > 0 && kill(-self->train_pgid, 0) == 0) {
        target_pgid = self->train_pgid;
    }
    pthread_mutex_unlock(&self->mtx_platforms);

    int worker_pipe[2];
    if (pipe(worker_pipe) != 0) {
        pthread_mutex_lock(&self->mtx_platforms);
        bool still_offline = self->platform_slots[chosen_idx].offline;
        self->platform_slots[chosen_idx].occupied = false;
        self->platform_slots[chosen_idx].train_id = 0;
        self->platform_slots[chosen_idx].route = "IDLE";
        self->active_workers--;
        if (self->active_workers == 0) pthread_cond_signal(&self->cond_workers_done);
        pthread_mutex_unlock(&self->mtx_platforms);
        if (!still_offline) sem_post(&self->sem_free_platforms);
        return nullptr;
    }

    pid_t pid = fork();
    if (pid == 0) {
        if (target_pgid > 0) {
            if (setpgid(0, target_pgid) != 0) setpgid(0, 0);
        } else {
            setpgid(0, 0);
        }
        dup2(worker_pipe[1], STDOUT_FILENO);
        close(worker_pipe[0]);
        close(worker_pipe[1]);
        char id_str[16], dwell_str[16];
        std::snprintf(id_str, sizeof(id_str), "%d", current.train_id);
        std::snprintf(dwell_str, sizeof(dwell_str), "%d", current.dwell_sec);
        execl("./train_worker", "train_worker", id_str, dwell_str, nullptr);
        _exit(1);
    }

    pthread_mutex_lock(&self->mtx_platforms);
    if (pid > 0) {
        if (target_pgid > 0 && setpgid(pid, target_pgid) == 0) {
            self->train_pgid = target_pgid;
        } else {
            setpgid(pid, pid);
            self->train_pgid = pid;
        }
    }
    self->platform_slots[chosen_idx].worker_pid = pid;
    pthread_mutex_unlock(&self->mtx_platforms);

    close(worker_pipe[1]);
    int finished_id = 0;
    read(worker_pipe[0], &finished_id, sizeof(int));
    close(worker_pipe[0]);
    if (pid > 0) {
        waitpid(pid, nullptr, 0);
    }

    int free_now = 0;
    bool became_offline = false;
    pthread_mutex_lock(&self->mtx_platforms);
    became_offline = self->platform_slots[chosen_idx].offline;
    self->platform_slots[chosen_idx].occupied = false;
    self->platform_slots[chosen_idx].train_id = 0;
    self->platform_slots[chosen_idx].route = "IDLE";
    self->platform_slots[chosen_idx].worker_pid = -1;
    self->platform_slots[chosen_idx].served_count++;
    self->completed_trips++;
    for (int i = 0; i < 4; ++i) {
        if (!self->platform_slots[i].occupied && !self->platform_slots[i].offline) free_now++;
    }
    self->active_workers--;
    if (self->active_workers == 0) {
        pthread_cond_signal(&self->cond_workers_done);
    }
    pthread_mutex_unlock(&self->mtx_platforms);

    // Only return the semaphore permit if the platform was not taken offline during boarding
    if (!became_offline) {
        sem_post(&self->sem_free_platforms);
    }

    PlatformReport rep;
    rep.train_id = current.train_id;
    std::strncpy(rep.route, current.route, 31);
    rep.route[31] = '\0';
    rep.platform_id = chosen_idx + 1;
    rep.turnaround_sec = current.dwell_sec;
    rep.free_platforms = free_now;
    rep.rerouted = was_diverted ? 1 : 0;

    if (self->running && self->fifo_out_fd >= 0) {
        write(self->fifo_out_fd, &rep, sizeof(PlatformReport));
    }
    return nullptr;
}

DeadlockBenchmarkResult PlatformsEngine::runDeadlockBenchmark() {
    int total_platforms = 4;
    int requests[10] = {1, 2, 1, 2, 1, 3, 1, 1, 2, 1};

    int available = total_platforms;
    int banker_grants = 0;
    int banker_denies = 0;
    for (int i = 0; i < 10; ++i) {
        int req = requests[i];
        if (available - req >= 1) {
            available -= req;
            banker_grants++;
        } else {
            banker_denies++;
        }
        if (i % 2 == 1) {
            available = std::min(total_platforms, available + 2);
        }
    }

    available = total_platforms;
    int fcfs_safe = 0;
    int fcfs_unsafe = 0;
    for (int i = 0; i < 10; ++i) {
        int req = requests[i];
        if (req <= available) {
            available -= req;
            if (available > 0) {
                fcfs_safe++;
            } else {
                fcfs_unsafe++;
            }
        } else {
            fcfs_unsafe++;
        }
        if (i % 2 == 1) {
            available = std::min(total_platforms, available + 2);
        }
    }

    return {banker_grants, banker_denies, fcfs_safe, fcfs_unsafe};
}

OutageBenchmarkResult PlatformsEngine::runOutageBenchmark() {
    // Simulates 16 trains arriving every 1.0s with 2.5s service dwell across 4, 3, and 2 active platforms
    auto simulateWait = [](int activePlats) -> double {
        std::vector<double> freeAt(activePlats, 0.0);
        double totalWait = 0.0;
        for (int t = 0; t < 16; ++t) {
            double arrival = t * 1.0;
            auto earliest = std::min_element(freeAt.begin(), freeAt.end());
            double start = std::max(arrival, *earliest);
            totalWait += (start - arrival);
            *earliest = start + 2.5;
        }
        return totalWait / 16.0;
    };

    return {simulateWait(4), simulateWait(3), simulateWait(2)};
}