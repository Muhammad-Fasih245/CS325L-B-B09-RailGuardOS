#ifndef TIMETABLE_ENGINE_H
#define TIMETABLE_ENGINE_H

#include <QString>
#include <vector>
#include <deque>
#include <pthread.h>
#include <semaphore.h>
#include <sys/types.h>
#include "rail_ipc.h"

struct DepartureRecord {
    int train_id;
    QString route;
    QString platform_text;
    int turnaround_sec;
    QString cache_status;
    bool rerouted;
};

struct CacheBenchmarkResult {
    double lru_hit_rate;
    double clock_hit_rate;
};

class TimetableEngine {
public:
    TimetableEngine();
    ~TimetableEngine();

    void start();
    void stop();
    void setTrainIntervalMs(int interval_ms);

    int getTrainIntervalMs() const;
    int getCacheHits();
    int getCacheMisses();
    int getAlarmTicks() const;
    std::vector<DepartureRecord> fetchDepartures();
    CacheBenchmarkResult runCacheBenchmark();

private:
    static void *genPipeReaderFunc(void *arg);
    static void *reportReaderFunc(void *arg);
    static void *evictorThreadFunc(void *arg);
    void stopScheduleGeneratorLocked();
    void spawnScheduleGeneratorLocked();
    bool lookupRouteCache(const QString &route);

    pid_t gen_pid;
    int pipe_from_gen[2];
    int pipe_to_gen[2];
    int fifo_out_fd;
    int fifo_in_fd;
    bool gen_reader_active;

    pthread_t gen_reader_tid;
    pthread_t report_reader_tid;
    pthread_t evictor_tid;
    pthread_mutex_t mtx_cache;
    pthread_mutex_t mtx_gen;
    sem_t sem_alarm;

    std::deque<QString> lru_frames;
    std::deque<DepartureRecord> departure_logs;
    int cache_hits;
    int cache_misses;
    int train_interval_ms;
    bool running;
};