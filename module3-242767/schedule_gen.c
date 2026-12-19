#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/select.h>
#include "../app/rail_ipc.h"

static volatile sig_atomic_t keep_running = 1;

void handle_stop(int sig) {
    (void)sig;
    keep_running = 0;
}

int main(void) {
    struct sigaction sa;
    sa.sa_handler = handle_stop;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    const char *i_env = getenv("TRAIN_INTERVAL_MS");
    int interval_ms = i_env ? atoi(i_env) : 1800;
    if (interval_ms < 300) interval_ms = 300;

    const char *routes[5] = {
        "Khyber Mail",
        "Green Line Exp",
        "Tezgam Express",
        "Karakoram Exp",
        "Freight Cargo 7"
    };

    int train_id = 101;
    int idx = 0;
    while (keep_running) {
        struct TrainPacket pkt;
        pkt.train_id = train_id++;
        const char *chosen = routes[(idx * 3 + (idx / 3)) % 5];
        strncpy(pkt.route, chosen, 31);
        pkt.route[31] = '\0';
        pkt.priority = (strcmp(chosen, "Freight Cargo 7") == 0) ? 2 : 8;
        pkt.dwell_sec = (idx % 3) + 1;
        pkt.healthy_mask = 0x0F;

        if (write(STDOUT_FILENO, &pkt, sizeof(struct TrainPacket)) <= 0) {
            break;
        }
        idx++;

        int elapsed_ms = 0;
        while (elapsed_ms < interval_ms && keep_running) {
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(STDIN_FILENO, &rfds);
            struct timeval tv = {0, 100000};
            int ready = select(STDIN_FILENO + 1, &rfds, NULL, NULL, &tv);
            if (ready > 0 && FD_ISSET(STDIN_FILENO, &rfds)) {
                int new_interval = 0;
                ssize_t r = read(STDIN_FILENO, &new_interval, sizeof(int));
                if (r == sizeof(int) && new_interval >= 300) {
                    interval_ms = new_interval;
                } else if (r <= 0) {
                    keep_running = 0;
                    break;
                }
            }
            elapsed_ms += 100;
        }
    }
    return 0;
}