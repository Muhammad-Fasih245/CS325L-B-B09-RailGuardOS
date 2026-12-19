#include "signalling_engine.h"
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <cstring>
#include <algorithm>

static volatile sig_atomic_t g_emergency_red = 0;

static void sigusr1_handler(int sig) {
    (void)sig;
    g_emergency_red = !g_emergency_red;
}

SignallingEngine::SignallingEngine()
    : switch_pid(-1), fifo_in_fd(-1), fifo_out_fd(-1),
      cleared_total(0), healthy_platforms(4), running(false) {
    pthread_mutex_init(&mtx_queue, nullptr);
    sem_init(&sem_items, 0, 0);
}

SignallingEngine::~SignallingEngine() {
    stop();
    pthread_mutex_destroy(&mtx_queue);
    sem_destroy(&sem_items);
}

void SignallingEngine::start() {
    if (running) return;
    running = true;

    struct sigaction sa;
    sa.sa_handler = sigusr1_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGUSR1, &sa, nullptr);

    mkfifo(FIFO_M3_TO_M1, 0666);
    mkfifo(FIFO_M1_TO_M2, 0666);
    fifo_in_fd = open(FIFO_M3_TO_M1, O_RDWR);
    fifo_out_fd = open(FIFO_M1_TO_M2, O_RDWR);

    pipe(pipe_to_child);
    pipe(pipe_from_child);

    switch_pid = fork();
    if (switch_pid == 0) {
        dup2(pipe_to_child[0], STDIN_FILENO);
        dup2(pipe_from_child[1], STDOUT_FILENO);
        close(pipe_to_child[0]);
        close(pipe_to_child[1]);
        close(pipe_from_child[0]);
        close(pipe_from_child[1]);
        char *args[] = {(char *)"./signal_switch", nullptr};
        execv("./signal_switch", args);
        _exit(1);
    }

    close(pipe_to_child[0]);
    close(pipe_from_child[1]);

    pthread_create(&reader_tid, nullptr, readerThreadFunc, this);

    pthread_attr_t detached_attr;
    pthread_attr_init(&detached_attr);
    pthread_attr_setdetachstate(&detached_attr, PTHREAD_CREATE_DETACHED);
    pthread_create(&dispatch_tid, &detached_attr, dispatchThreadFunc, this);
    pthread_attr_destroy(&detached_attr);
}

void SignallingEngine::stop() {
    if (!running) return;
    running = false;
    sem_post(&sem_items);

    if (fifo_in_fd >= 0) {
        close(fifo_in_fd);
        fifo_in_fd = -1;
    }
    if (fifo_out_fd >= 0) {
        close(fifo_out_fd);
        fifo_out_fd = -1;
    }

    pthread_join(reader_tid, nullptr);

    if (switch_pid > 0) {
        kill(switch_pid, SIGTERM);
        waitpid(switch_pid, nullptr, 0);
        switch_pid = -1;
    }

    close(pipe_to_child[1]);
    close(pipe_from_child[0]);

    unlink(FIFO_M3_TO_M1);
    unlink(FIFO_M1_TO_M2);
}

void SignallingEngine::toggleEmergencyHalt() {
    kill(getpid(), SIGUSR1);
}

void SignallingEngine::setHealthyPlatformCount(int count) {
    pthread_mutex_lock(&mtx_queue);
    healthy_platforms = count;
    pthread_mutex_unlock(&mtx_queue);
}

void SignallingEngine::enqueueManualTrain(int id, const QString &route, int priority, int dwell) {
    TrainPacket pkt;
    pkt.train_id = id;
    std::strncpy(pkt.route, route.toUtf8().constData(), 31);
    pkt.route[31] = '\0';
    pkt.priority = priority;
    pkt.dwell_sec = dwell;
    pkt.healthy_mask = (1 << healthy_platforms) - 1;

    pthread_mutex_lock(&mtx_queue);
    ready_queue.push_back(pkt);
    pthread_mutex_unlock(&mtx_queue);
    sem_post(&sem_items);
}

bool SignallingEngine::isEmergencyHalt() const {
    return g_emergency_red != 0;
}

int SignallingEngine::getQueueSize() {
    pthread_mutex_lock(&mtx_queue);
    int sz = static_cast<int>(ready_queue.size());
    pthread_mutex_unlock(&mtx_queue);
    return sz;
}

int SignallingEngine::getClearedCount() {
    pthread_mutex_lock(&mtx_queue);
    int c = cleared_total;
    pthread_mutex_unlock(&mtx_queue);
    return c;
}

int SignallingEngine::getHealthyPlatformCount() const {
    return healthy_platforms;
}

std::vector<TrainPacket> SignallingEngine::getQueueSnapshot() {
    pthread_mutex_lock(&mtx_queue);
    std::vector<TrainPacket> snap(ready_queue.begin(), ready_queue.end());
    pthread_mutex_unlock(&mtx_queue);
    return snap;
}

std::vector<SignalLogEntry> SignallingEngine::fetchRecentLogs() {
    pthread_mutex_lock(&mtx_queue);
    std::vector<SignalLogEntry> out(ui_logs.begin(), ui_logs.end());
    ui_logs.clear();
    pthread_mutex_unlock(&mtx_queue);
    return out;
}

void *SignallingEngine::readerThreadFunc(void *arg) {
    auto *self = static_cast<SignallingEngine *>(arg);
    TrainPacket pkt;
    while (self->running) {
        ssize_t n = read(self->fifo_in_fd, &pkt, sizeof(TrainPacket));
        if (n == sizeof(TrainPacket)) {
            pthread_mutex_lock(&self->mtx_queue);
            self->ready_queue.push_back(pkt);
            pthread_mutex_unlock(&self->mtx_queue);
            sem_post(&self->sem_items);
        } else if (n <= 0) {
            break;
        }
    }
    return nullptr;
}

void *SignallingEngine::dispatchThreadFunc(void *arg) {
    auto *self = static_cast<SignallingEngine *>(arg);
    while (self->running) {
        sem_wait(&self->sem_items);
        if (!self->running) break;

        while (g_emergency_red && self->running) {
            usleep(120000);
        }
        if (!self->running) break;

        pthread_mutex_lock(&self->mtx_queue);
        if (self->ready_queue.empty()) {
            pthread_mutex_unlock(&self->mtx_queue);
            continue;
        }

        auto best_it = std::min_element(
            self->ready_queue.begin(), self->ready_queue.end(),
            [](const TrainPacket &a, const TrainPacket &b) {
                if (a.priority != b.priority && (a.priority >= 10 || b.priority >= 10)) {
                    return a.priority > b.priority;
                }
                return a.dwell_sec < b.dwell_sec;
            });
        TrainPacket chosen = *best_it;
        self->ready_queue.erase(best_it);
        int active_plats = self->healthy_platforms;
        pthread_mutex_unlock(&self->mtx_queue);

        usleep(450000);

        while (g_emergency_red && self->running) {
            usleep(120000);
        }
        if (!self->running) break;

        int ack = 0;
        write(self->pipe_to_child[1], &chosen.train_id, sizeof(int));
        read(self->pipe_from_child[0], &ack, sizeof(int));

        ClearedTrain cleared;
        cleared.train_id = chosen.train_id;
        std::strncpy(cleared.route, chosen.route, 31);
        cleared.route[31] = '\0';
        cleared.priority = chosen.priority;
        cleared.dwell_sec = chosen.dwell_sec;
        cleared.resource_mask = (1 << active_plats) - 1;

        if (self->fifo_out_fd >= 0) {
            write(self->fifo_out_fd, &cleared, sizeof(ClearedTrain));
        }

        bool express = (chosen.priority >= 10);
        pthread_mutex_lock(&self->mtx_queue);
        self->cleared_total++;
        self->ui_logs.push_back({
            chosen.train_id,
            QString::fromUtf8(chosen.route),
            chosen.priority,
            "CLEARED",
            express ? "SJF Preempt" : "SJF Priority",
            express
        });
        if (self->ui_logs.size() > 50) self->ui_logs.pop_front();
        pthread_mutex_unlock(&self->mtx_queue);
    }
    return nullptr;
}

SchedBenchmarkResult SignallingEngine::runSchedulingBenchmark() {
    std::vector<int> bursts = {4, 2, 7, 1, 5, 3, 6, 2};
    std::vector<int> sorted = bursts;
    std::sort(sorted.begin(), sorted.end());

    double sjf_wait = 0, sjf_tat = 0, elapsed = 0;
    for (int b : sorted) {
        sjf_wait += elapsed;
        elapsed += b;
        sjf_tat += elapsed;
    }

    int quantum = 2;
    std::vector<int> rem = bursts;
    std::vector<int> finish(bursts.size(), 0);
    int t = 0, done = 0;
    while (done < static_cast<int>(bursts.size())) {
        for (size_t i = 0; i < rem.size(); ++i) {
            if (rem[i] > 0) {
                int step = std::min(quantum, rem[i]);
                rem[i] -= step;
                t += step;
                if (rem[i] == 0) {
                    finish[i] = t;
                    done++;
                }
            }
        }
    }

    double rr_wait = 0, rr_tat = 0;
    for (size_t i = 0; i < bursts.size(); ++i) {
        rr_tat += finish[i];
        rr_wait += (finish[i] - bursts[i]);
    }

    int n = static_cast<int>(bursts.size());
    return {sjf_wait / n, rr_wait / n, sjf_tat / n, rr_tat / n};
}
