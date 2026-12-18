#ifndef PLATFORMS_ENGINE_H
#define PLATFORMS_ENGINE_H

#include <QString>
#include <vector>
#include <deque>
#include <pthread.h>
#include <semaphore.h>
#include <sys/types.h>
#include "rail_ipc.h"

struct PlatformSlot {
    int platform_id;
    bool occupied;
    bool offline;
    int train_id;
    QString route;
    pid_t worker_pid;
    int served_count;
};

struct DeadlockBenchmarkResult {
    int banker_safe_grants;
    int banker_denied_unsafe;
    int waitdie_grants;
    int waitdie_aborts;
};

struct OutageBenchmarkResult {
    double four_healthy_wait;
    double three_active_wait;
    double two_active_wait;
};

class PlatformsEngine {
public:
    PlatformsEngine();
    ~PlatformsEngine();

    void start();
    void stop();
    bool togglePlatformOutage(int platform_idx);

    std::vector<PlatformSlot> getPlatformSnapshot();
    int getCompletedTrips();
    int getDivertedCount();
    int getHealthyPlatformCount();
    int getActivePlatformCount();
    pid_t getTrainProcessGroup() const;

    DeadlockBenchmarkResult runDeadlockBenchmark();
    OutageBenchmarkResult runOutageBenchmark();

private:
    struct WorkerJob {
        PlatformsEngine *self;
        int slot_idx;
        ClearedTrain train;
        bool was_diverted;
    };

    static void *readerThreadFunc(void *arg);
    static void *allocatorThreadFunc(void *arg);
    static void *platformWorkerThreadFunc(void *arg);
    bool isBankerSafe(int free_healthy, int total_healthy);

    int fifo_in_fd;
    int fifo_out_fd;
    pid_t train_pgid;

    pthread_t reader_tid;
    pthread_t allocator_tid;
    pthread_mutex_t mtx_platforms;
    pthread_cond_t cond_workers_done;
    sem_t sem_free_platforms;
    sem_t sem_pending_trains;

    PlatformSlot platform_slots[4];
    std::deque<ClearedTrain> incoming_trains;
    int rr_cursor;
    int active_workers;
    int completed_trips;
    int diverted_trains;
    bool running;
};

#endif