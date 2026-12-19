#ifndef SIGNALLING_ENGINE_H
#define SIGNALLING_ENGINE_H

#include <QString>
#include <vector>
#include <deque>
#include <pthread.h>
#include <semaphore.h>
#include <sys/types.h>
#include "rail_ipc.h"

struct SignalLogEntry {
    int train_id;
    QString route;
    int priority;
    QString signal_state;
    QString algo_used;
    bool is_express;
};

struct SchedBenchmarkResult {
    double sjf_avg_wait;
    double rr_avg_wait;
    double sjf_turnaround;
    double rr_turnaround;
};

class SignallingEngine {
public:
    SignallingEngine();
    ~SignallingEngine();

    void start();
    void stop();
    void toggleEmergencyHalt();
    void setHealthyPlatformCount(int count);
    void enqueueManualTrain(int id, const QString &route, int priority, int dwell);

    bool isEmergencyHalt() const;
    int getQueueSize();
    int getClearedCount();
    int getHealthyPlatformCount() const;
    std::vector<TrainPacket> getQueueSnapshot();
    std::vector<SignalLogEntry> fetchRecentLogs();
    SchedBenchmarkResult runSchedulingBenchmark();

private:
    static void *readerThreadFunc(void *arg);
    static void *dispatchThreadFunc(void *arg);

    pid_t switch_pid;
    int pipe_to_child[2];
    int pipe_from_child[2];
    int fifo_in_fd;
    int fifo_out_fd;

    pthread_t reader_tid;
    pthread_t dispatch_tid;
    pthread_mutex_t mtx_queue;
    sem_t sem_items;

    std::deque<TrainPacket> ready_queue;
    std::deque<SignalLogEntry> ui_logs;
    int cleared_total;
    int healthy_platforms;
    bool running;
};

#endif
