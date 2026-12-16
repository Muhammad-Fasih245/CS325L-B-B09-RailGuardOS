#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>

static volatile sig_atomic_t keep_running = 1;

void handle_term(int sig) {
    (void)sig;
    keep_running = 0;
}

int main(void) {
    struct sigaction sa;
    sa.sa_handler = handle_term;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    int train_id = 0;
    while (keep_running && read(STDIN_FILENO, &train_id, sizeof(int)) > 0) {
        int green_ok = 1;
        write(STDOUT_FILENO, &green_ok, sizeof(int));
    }
    return 0;
}