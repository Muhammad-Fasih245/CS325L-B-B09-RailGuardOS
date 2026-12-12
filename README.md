# RailGuard-OS — Railway Network Controller (CS-325L Project #B9)

**RailGuard-OS** is a multi-process POSIX and Qt6 railway network control system developed for **Operating Systems Lab (CS-325L, Section V-B)** at Air University.

## System Architecture

* **Shared Control Window (`app/`):** Qt6 dashboard integrating all three modules, live search filtering, platform health indicators, and clean `SIGINT` shutdown.
* **Module 1 — Signalling (`module1-242782/`):** Priority-preemptive Shortest Job First (SJF) signal controller using POSIX mutexes, semaphores, `SIGUSR1` emergency All-Red halt, `execv()` (`signal_switch`), and unnamed pipes.
* **Module 2 — Station Platforms (`module2-242713/`):** Four-platform semaphore allocator (`sem_t = 4`) with Banker's Algorithm deadlock avoidance, `fork()`/`execl()` (`train_worker`), and `setpgid()` process-group control.
* **Module 3 — Timetable Planner (`module3-242767/`):** Full-duplex pipe schedule generator (`execve()` `./schedule_gen`) with adjustable dispatch intervals, `SIGALRM` periodic telemetry ticks, and a 4-slot LRU route cache.
* **Extra Feature (`extra-feature/`):** **Live Platform Outage & Auto-Rerouting Mode** — dynamically isolates faulty platforms, recalculates Banker's safe capacity, and diverts incoming trains across healthy platforms.
