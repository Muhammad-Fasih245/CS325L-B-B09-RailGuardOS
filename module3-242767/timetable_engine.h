#ifndef TIMETABLE_ENGINE_H
#define TIMETABLE_ENGINE_H

#include <QString>
#include <QtGlobal>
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
    QString queue_class;
    int queue_level;
    bool rerouted;
};

struct SchedCompareResult {
    double fcfs_avg_wait;
    double prio_avg_wait;
    double fcfs_turnaround;
    double prio_turnaround;
};

struct QueueEvent {
    quint64 seq;
    int queue_level;
    QString route;
};

class TimetableEngine {
public:
    TimetableEngine();
    ~TimetableEngine();

    void start();
    void stop();
    void setTrainIntervalMs(int interval_ms);

    int getTrainIntervalMs() const;
    int getQ1Count();
    int getQ2Count();
    int getQ3Count();
    int getAlarmTicks() const;
    std::vector<QString> getQueueLaneSnapshot(int level);
    QueueEvent getLastQueueEvent();
    std::vector<DepartureRecord> fetchDepartures();
    SchedCompareResult runTimetableBenchmark();

private:
    static void *genPipeReaderFunc(void *arg);
    static void *reportReaderFunc(void *arg);
    static void *snapshotThreadFunc(void *arg);
    void stopScheduleGeneratorLocked();
    void spawnScheduleGeneratorLocked();
    int classifyQueueLevel(const QString &route, QString &labelOut) const;

    pid_t gen_pid;
    int pipe_from_gen[2];
    int pipe_to_gen[2];
    int fifo_out_fd;
    int fifo_in_fd;
    bool gen_reader_active;

    pthread_t gen_reader_tid;
    pthread_t report_reader_tid;
    pthread_t snapshot_tid;
    pthread_mutex_t mtx_mlq;
    pthread_mutex_t mtx_gen;
    sem_t sem_alarm;

    std::deque<QString> q1_recent;
    std::deque<QString> q2_recent;
    std::deque<QString> q3_recent;
    std::deque<DepartureRecord> departure_logs;
    QueueEvent last_event;
    quint64 event_seq;
    int q1_count;
    int q2_count;
    int q3_count;
    int last_snapshot_total;
    int train_interval_ms;
    bool running;
};

#endif
