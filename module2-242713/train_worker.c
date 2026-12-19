#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>

static volatile sig_atomic_t emergency_stop = 0;

void handle_stop(int sig) {
    (void)sig;
    emergency_stop = 1;
}

int main(int argc, char *argv[]) {
    struct sigaction sa;
    sa.sa_handler = handle_stop;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    int train_id = (argc > 1) ? atoi(argv[1]) : 100;
    int dwell_sec = (argc > 2) ? atoi(argv[2]) : 1;

    int total_steps = dwell_sec * 6;
    for (int i = 0; i < total_steps && !emergency_stop; ++i) {
        usleep(100000);
    }

    int done_id = train_id;
    write(STDOUT_FILENO, &done_id, sizeof(int));
    return 0;
}
