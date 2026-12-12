#ifndef RAIL_IPC_H
#define RAIL_IPC_H

#define FIFO_M3_TO_M1 "/tmp/b9_m3_m1.fifo"
#define FIFO_M1_TO_M2 "/tmp/b9_m1_m2.fifo"
#define FIFO_M2_TO_M3 "/tmp/b9_m2_m3.fifo"

struct TrainPacket {
    int train_id;
    char route[32];
    int priority;
    int dwell_sec;
    int healthy_mask;
};

struct ClearedTrain {
    int train_id;
    char route[32];
    int priority;
    int dwell_sec;
    int resource_mask;
};

struct PlatformReport {
    int train_id;
    char route[32];
    int platform_id;
    int turnaround_sec;
    int free_platforms;
    int rerouted;
};

#endif
