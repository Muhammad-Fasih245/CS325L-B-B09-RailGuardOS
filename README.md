# RailGuard-OS — Railway Network Controller (CS-325L Project #B9)

We built **RailGuard-OS** as our semester project for **Operating Systems Lab (CS-325L, Section V-B)** at **Air University**. The goal of our project is to show core OS concepts — CPU scheduling, inter-process communication, synchronization, deadlock avoidance, signals, and custom `xv6-riscv` system calls — working together inside a live railway control dashboard.

- **Course:** Operating Systems Lab (`CS-325L`, Section `V-B`), Air University
- **Project:** `#B9` — RailGuard-OS
- **Tech Stack:** C++17, Qt6 Widgets (`QPainter` live visuals), POSIX IPC / threads / signals (`fork`, `pipe`, `mkfifo`, `pthread`, `sem_t`, `SIGUSR1`, `SIGALRM`, `setpgid`, `execv` / `execl` / `execve`), and `xv6-riscv` in QEMU

---

## Team Members & Module Ownership

| Member | Reg ID | Module & Folder | Algorithms / Features | xv6 Syscall & Test |
| :--- | :--- | :--- | :--- | :--- |
| M. Fasih | 242782 | Module 1 — Signalling (`module1-242782/`) | SJF vs Round Robin + Express (`P10`) priority preemption, `SIGUSR1` emergency All-Red halt, `signal_switch` (`execv`), unnamed pipes | `setprio` / `getprio` (22, 23), `test_prio` |
| Member 2 | 242713 | Module 2 — Station Platforms (`module2-242713/`) | Counting semaphore (`sem_t = 4`), Banker's Algorithm vs FCFS (no avoidance), `train_worker` (`fork`/`execl`), `setpgid()`, plus Extra Feature (`Platform Outage & Auto-Rerouting`) | `trackcap` (24), `test_trackcap` |
| Abdul rehman | 242767 | Module 3 — Timetable Planner (`module3-242767/`) | Full-duplex pipe `schedule_gen` (`execve`), `SIGALRM` 4-sec telemetry pulse, 3-level Multilevel Queue (MLQ), Non-preemptive Priority Scheduling vs FCFS | `getrailstats` (25), `test_railstats` |

---

## Repository Structure

```text
CS325L-B-B09-RailGuardOS/
├── app/                      # Shared Qt6 window, IPC structs/FIFOs, theme, charts, and animated widgets
│   ├── main.cpp              # QMainWindow shell, sidebar, top bar, global sync timer, clean SIGINT exit
│   ├── rail_ipc.h            # Shared FIFO paths and TrainPacket / ClearedTrain / PlatformReport structs
│   ├── theme.h               # Application-wide QSS stylesheet (Fernly palette, tables, scrollbars)
│   ├── bubble_widgets.h      # BubbleIconButton, PillActionButton, and HoverCard components
│   ├── chart_widget.h        # RollingRateTracker, animated ChartWidget, and dual-axis LiveChartWidget
│   ├── track_canvas.h        # Live animated railway interlocking schematic (Tab 1)
│   ├── platform_bay_widget.h # Animated 2x2 platform bay cards with sliding doors & fault barriers (Tab 2)
│   └── dispatch_queue_widget.h # 3-column Multilevel Queue (MLQ) visualizer & DispatchPulseTrack (Tab 3)
├── module1-242782/           # Module 1: signalling_engine.{h,cpp}, signalling_tab.{h,cpp}, signal_switch.c
├── module2-242713/           # Module 2: platforms_engine.{h,cpp}, platforms_tab.{h,cpp}, train_worker.c
├── module3-242767/           # Module 3: timetable_engine.{h,cpp}, timetable_tab.{h,cpp}, schedule_gen.c
├── extra-feature/            # Extra Feature documentation/artifacts (Platform Outage & Auto-Rerouting)
├── graphs/                   # Exported comparison graphs and plots for lab submission
├── patches/                  # xv6 kernel patches (member1, member2, member3, combined)
├── report/                   # Lab report documents and screenshots
├── xv6/                      # xv6-riscv kernel & user programs (see xv6/README.md for syscall details)
├── CMakeLists.txt            # Builds signal_switch, train_worker, schedule_gen, and railguard (AUTOMOC)
├── .gitignore                # Ignores build/ and compiled artifacts generated locally
└── README.md                 # Project overview, build instructions, demo guide, and troubleshooting
```

> **Note:** `build/` is git-ignored and generated locally by CMake. Folders such as `extra-feature/`, `graphs/`, `patches/`, and `report/` contain submission deliverables managed alongside the code repository.

---

## System Architecture & IPC Flow

```text
+---------------------------------------------------------------------------------+
|                         Qt6 Widgets Dashboard (./railguard)                     |
|  Tab 1: Signalling       |  Tab 2: Station Platforms  |  Tab 3: Timetable       |
|  - TrackCanvas           |  - 2x2 PlatformBayWidget   |  - DispatchQueueWidget  |
|  - Live/M6 SJF vs RR     |  - Live/Outage/Banker's    |  - DispatchPulseTrack   |
|  - Clearance Feed        |  - Fault Isolation Grid    |  - Live/FCFS vs Prio    |
+------------+-------------+-------------+--------------+------------+------------+
             |                           |                           |
             v                           v                           v
+-------------------------+ +-------------------------+ +-------------------------+
| SignallingEngine (M1)   | | PlatformsEngine (M2)    | | TimetableEngine (M3)    |
| mtx_queue + sem_items   | | mtx_platforms + cond    | | mtx_mlq + mtx_gen       |
| SIGUSR1 All-Red halt    | | sem_free_platforms = 4  | | SIGALRM 4s pulse        |
| Unnamed pipes <->       | | Banker's safety check   | | Full-duplex pipes <->   |
|   ./signal_switch       | | setpgid() ./train_worker| |   ./schedule_gen        |
+-----+-------------+-----+ +-----+-------------+-----+ +-----+-------------+-----+
      ^             |             ^             |             |             ^
      |             v             |             v             |             |
      |   /tmp/b9_m1_m2.fifo      |   /tmp/b9_m2_m3.fifo      |             |
      |    (ClearedTrain)         |   (PlatformReport)        |             |
      +---------------------------+---------------------------+             |
                            /tmp/b9_m3_m1.fifo (TrainPacket)                |
      +---------------------------------------------------------------------+

[Separate Kernel Environment]
  xv6-riscv in QEMU  -->  SYS_setprio (22), SYS_getprio (23), SYS_trackcap (24),
                          SYS_getrailstats (25)  |  test_prio, test_trackcap, test_railstats
```

**Named Pipe (FIFO) Contracts (`app/rail_ipc.h`):**

| Macro | Path | Struct Passed | Direction |
| :--- | :--- | :--- | :--- |
| `FIFO_M3_TO_M1` | `/tmp/b9_m3_m1.fifo` | `struct TrainPacket` (`train_id`, `route[32]`, `priority`, `dwell_sec`, `healthy_mask`) | Module 3 → Module 1 |
| `FIFO_M1_TO_M2` | `/tmp/b9_m1_m2.fifo` | `struct ClearedTrain` (`train_id`, `route[32]`, `priority`, `dwell_sec`, `resource_mask`) | Module 1 → Module 2 |
| `FIFO_M2_TO_M3` | `/tmp/b9_m2_m3.fifo` | `struct PlatformReport` (`train_id`, `route[32]`, `platform_id`, `turnaround_sec`, `free_platforms`, `rerouted`) | Module 2 → Module 3 |

---

## Modules, Algorithms & Extra Feature Summary

- **Module 1 — Signalling (`module1-242782/`):**
  - Core OS concepts: POSIX mutex (`mtx_queue`), counting semaphore (`sem_items`), `SIGUSR1` emergency All-Red halt, `fork()` + `execv()` (`./signal_switch`), unnamed pipes, and FIFO I/O.
  - UI visualizer: `TrackCanvas` renders a staging queue, animated semaphore lamp (`GO` / `HALT`), Bezier turnout switches, 4 platform bays, and distinct articulated VIP Express (`P10`), Passenger (`P8`), and Freight (`P2`) trains with headlights, rotating wheels, and hover tooltips.
  - Scheduling & benchmark (`M6 SJF vs RR`): Express trains (`priority >= 10`) preempt standard trains; non-express trains use Shortest Job First (SJF) by dwell time. On bursts `{4, 2, 7, 1, 5, 3, 6, 2}` (`RR quantum = 2`):
    - **SJF:** avg WT `8.6 s` (`8.625`), avg TAT `12.4 s` (`12.375`)
    - **Round Robin (`q = 2`):** avg WT `15.1 s` (`15.125`), avg TAT `18.9 s` (`18.875`) — SJF cuts average wait by **~43%**.

- **Module 2 — Station Platforms (`module2-242713/`):**
  - Core OS concepts: counting semaphore (`sem_free_platforms = 4`), mutex + condition variable synchronization, `fork()` + `execl()` (`./train_worker`), `setpgid()` worker process group management, and Banker's Algorithm safety checks (`isBankerSafe()` keeps at least 1 healthy reserve track free).
  - UI visualizer: 2×2 `PlatformBayWidget` grid showing live train arrival, docking with sliding doors and boarding progress bar, departure, diagonal-hatched fault barriers, and per-bay served load share bars, alongside dual-axis `Live Load` telemetry.
  - Deadlock benchmark (`Banker's vs FCFS`): On 10-request trace `{1, 2, 1, 2, 1, 3, 1, 1, 2, 1}` across 4 platforms (releasing `+2` capped at `4` after every odd index):
    - **Banker's Algorithm (`available - req >= 1`):** `8` safe grants, `2` deferred to stay safe.
    - **FCFS (no avoidance):** `7` safe grants, `3` unsafe (0 reserve left or blocked).

- **Module 3 — Timetable Planner (`module3-242767/`):**
  - Core OS concepts: full-duplex unnamed pipes with `fork()` + `execve()` (`./schedule_gen`, live interval updates without restart), `SIGALRM` 4-second periodic telemetry pulse (`snapshotThreadFunc`), and a 3-level Multilevel Queue (MLQ).
  - UI visualizer: `DispatchPulseTrack` under the dispatch interval slider, spacious 3-column `DispatchQueueWidget` (`Q1 • VIP EXPRESS (P10)`, `Q2 • EXPRESS (P8)`, `Q3 • FREIGHT (P2)`) with recent arrival pills and share bars, `Completed Departures & Queue Audit` table, and dual-axis `Live Stream` (`Trips/min` + `Avg TAT`).
  - Scheduling benchmark (`M6 FCFS vs Priority`): On 8 trains arriving at `t = 0` (`bursts = {6, 2, 4, 1, 5, 3, 4, 2}`, `priorities = {2, 8, 5, 10, 2, 8, 5, 8}`, higher number = higher priority, non-preemptive):
    - **FCFS:** avg WT `12.9 s` (`12.875`), avg TAT `16.3 s` (`16.25`)
    - **Priority Scheduling:** avg WT `8.5 s`, avg TAT `11.9 s` (`11.875`) — **~34% lower average wait**.

- **Extra Feature — Live Platform Outage & Auto-Rerouting (`extra-feature/`, integrated across Modules 1–3):**
  - Supports live fault injection and recovery per platform (`Simulate Fault` / `Restore Online` and sidebar `Toggle P2 Fault`).
  - Dynamically scales healthy platform semaphore capacity (`4 → 3 → 2`), recalculates Banker's safe capacity, visually isolates faulted bays on both Tab 1 (`TrackCanvas`) and Tab 2 (`PlatformBayWidget`), and diverts incoming trains across remaining healthy bays (highlighted amber as `(Rerouted)` in Tab 3's departure audit).
  - Outage benchmark (`Run Outage Experiment`): On 16 trains arriving every `1.0 s` with `2.5 s` dwell: `4 Healthy` → `0.0 s` avg wait, `3 Active (1 Fault)` → `0.0 s` avg wait, `2 Active (2 Faults)` → `1.8 s` (`1.75 s`) avg wait.

---

## Prerequisites (Ubuntu Linux)

Install required build tools, Qt6 development libraries (for the desktop GUI), and RISC-V / QEMU tools (for `xv6-riscv`):

```bash
sudo apt update
sudo apt install -y build-essential cmake qt6-base-dev gcc-riscv64-linux-gnu qemu-system-misc
```

- **Qt6 GUI only:** `build-essential`, `cmake`, `qt6-base-dev`
- **xv6-riscv in QEMU only:** `build-essential`, `gcc-riscv64-linux-gnu`, `qemu-system-misc`

Verify installations:

```bash
cmake --version
qmake6 --version || dpkg -s qt6-base-dev | grep Version
riscv64-linux-gnu-gcc --version
qemu-system-riscv64 --version
```

**What You Should See:** Each command prints a version string without `command not found` or `is not installed` errors.

---

## Step-by-Step Build, Run & Demo Guide — Main Qt6 App

1. **Clone the repository and enter the project root:**
   ```bash
   git clone <REPO_URL>
   cd CS325L-B-B09-RailGuardOS
   ```

2. **Configure and build inside `build/`:**
   ```bash
   mkdir -p build
   cd build
   cmake .. && make
   ```
   **What You Should See:** CMake finishes with `Build files have been written`, and `make` compiles `signal_switch`, `train_worker`, `schedule_gen`, and `railguard` up to `[100%] Built target railguard` with zero errors.

3. **Launch the application from inside `build/`** (required so relative `./signal_switch`, `./train_worker`, and `./schedule_gen` paths resolve):
   ```bash
   ./railguard
   ```
   **What You Should See:** The `RailGuard-OS` window opens showing the sidebar, top bar with live search and `● 4 / 4 PLATFORMS ONLINE` badge, and live trains moving across Tab 1 (`Signalling`).

4. **Interactive Demo Walkthrough:**
   - **Tab 1 — Signalling:**
     - Watch real trains stage behind the semaphore, curve through Bezier turnouts into healthy bays (`P1`–`P4`), and update the `Live Signal Clearance Feed`.
     - Click **`Inject Express Train`** (or sidebar **`Dispatch Express`**) to enqueue a `P10` VIP express train that visibly overtakes standard trains and highlights green in the feed.
     - Click **`Emergency All-Red (SIGUSR1)`** (or sidebar **`Toggle Red Halt`**) to lock the semaphore red; watch moving trains decelerate with brake puffs and queue up while the `Master Track Signal` card pulses red. Click again to resume green.
     - Toggle **`Live Stream | M6 SJF vs RR`** (or click **`Run SJF vs RR Benchmark`**) to switch between live dual-axis telemetry (`Cleared /min` & `Queue Depth`) and animated benchmark bars (`SJF Wait 8.6 s` vs `RR Wait 15.1 s`).
   - **Tab 2 — Station Platforms:**
     - Observe the 2×2 `PlatformBayWidget` grid as trains roll in, open sliding doors while `BOARDING`, fill the boarding bar, and roll out cleanly.
     - Click **`Simulate Fault`** on any bay (or sidebar **`Toggle P2 Fault`**) to trigger a red maintenance barrier and auto-rerouting (`● 3 / 4 HEALTHY • AUTO-REROUTING`); click **`Restore Online`** to recover.
     - Toggle **`Live Load | Outage Exp | Banker's vs FCFS`** (or click **`Run Outage Experiment`** / **`Banker's vs FCFS`**) to inspect live occupancy vs stop rate, outage wait times, and Banker's (`8 / 2`) vs FCFS (`7 / 3`) results.
   - **Tab 3 — Timetable Planner:**
     - Drag the **`Train Dispatch Interval`** slider or click **`Rush Hour (0.5s)`**, **`Normal (1.8s)`**, or **`Off-Peak (4.0s)`** to adjust `./schedule_gen` live via full-duplex pipe; watch the `DispatchPulseTrack` speed change immediately.
     - Watch the 3-column `DispatchQueueWidget` populate **`Q1 • VIP EXPRESS (P10)`** (after injecting an express train), **`Q2 • EXPRESS (P8)`**, and **`Q3 • FREIGHT (P2)`**, while `Completed Departures & Queue Audit` logs every trip (with rerouted platforms highlighted in amber).
     - Click **`Run FCFS vs Priority Benchmark`** (or toggle **`Live Stream | M6 FCFS vs Priority`**) to compare FCFS (`12.9 s` WT / `16.3 s` TAT) vs Priority (`8.5 s` WT / `11.9 s` TAT).
   - **Global Controls:** Use the top search pill (`Filter trains, routes, or platform records...`) to filter Tab 1 and Tab 3 tables live.

5. **Clean shutdown:**
   - Close the window or press `Ctrl + C` in the terminal. `SIGINT` triggers a clean Qt exit, child workers (`signal_switch`, `train_worker`, `schedule_gen`) are stopped and reaped with `waitpid()`, and `/tmp/b9_*.fifo` named pipes are unlinked automatically.

---

## Step-by-Step Build, Run & Test Guide — `xv6-riscv` Kernel in QEMU

1. **Build and boot `xv6-riscv`:**
   ```bash
   cd xv6
   make clean && make qemu
   ```
   For strict single-core priority ordering when testing `test_prio`, boot with one CPU:
   ```bash
   make clean && make CPUS=1 qemu
   ```
   **What You Should See:** The kernel boots and drops to the xv6 shell prompt `$`.

2. **Run the three RailGuard-OS syscall tests at the `$` prompt:**
   - `test_prio` — verifies `setprio()` / `getprio()` and priority scheduling in `scheduler()` (run under `CPUS=1` to see higher-priority children finish ahead of lower-priority children cleanly).
   - `test_trackcap` — verifies `trackcap(cmd, val)` capacity queries, Banker's acquire keeping `>= 1` free reserve track, rejection (`-1`) of unsafe requests, and release/outage transitions.
   - `test_railstats` — verifies `getrailstats()` returns a valid `struct railstats` snapshot (process counts by state, scheduler dispatch counter, and uptime ticks).

3. **Exit QEMU cleanly:**
   - Press **`Ctrl + A`**, release both keys, then press **`X`**.

For syscall numbers, `trackcap` command codes, modified kernel files, and the 5-argument `copyout()` signature, see [xv6/README.md](xv6/README.md).

---

## Working with Kernel Patches (`patches/`)

The `patches/` directory stores per-member and combined kernel diffs against the untouched `xv6` baseline commit:

| Patch File | Contents |
| :--- | :--- |
| `patches/member1.patch` | Member 1 (`242782`) changes: `SYS_setprio`, `SYS_getprio`, scheduler priority, `test_prio` |
| `patches/member2.patch` | Member 2 (`242713`) changes: `SYS_trackcap`, Banker's reserve lock, `test_trackcap` |
| `patches/member3.patch` | Member 3 (`242767`) changes: `SYS_getrailstats`, `struct railstats`, `test_railstats` |
| `patches/combined.patch` | Full diff from the `xv6: original source` baseline across `xv6/` |

**Generate patches from the baseline commit** (replace `<START>` with the commit hash of `xv6: original source`):

```bash
git log --oneline --grep="xv6: original source"

git format-patch <START>..HEAD --author="242782" --stdout -- xv6/ > patches/member1.patch
git format-patch <START>..HEAD --author="242713" --stdout -- xv6/ > patches/member2.patch
git format-patch <START>..HEAD --author="242767" --stdout -- xv6/ > patches/member3.patch
git diff <START>..HEAD -- xv6/ > patches/combined.patch
```

**Verify `patches/combined.patch` applies cleanly to an untouched baseline export:**

```bash
rm -rf /tmp/xv6-test && mkdir -p /tmp/xv6-test
git archive <START> xv6 | tar -x -C /tmp/xv6-test
cd /tmp/xv6-test
git apply /path/to/CS325L-B-B09-RailGuardOS/patches/combined.patch
cd xv6 && make clean && make qemu
```

**What You Should See:** `git apply` prints zero errors or reject warnings, and `make qemu` boots cleanly with `test_prio`, `test_trackcap`, and `test_railstats` available.

---

## Troubleshooting

| Issue | Likely Cause | Fix |
| :--- | :--- | :--- |
| `Could not find a package configuration file provided by "Qt6"` | `qt6-base-dev` not installed | Run `sudo apt update && sudo apt install -y qt6-base-dev cmake build-essential`, then re-run `cmake .. && make` inside a clean `build/` folder. |
| `./signal_switch`, `./train_worker`, or `./schedule_gen` fails to launch | Running `./railguard` from repo root instead of `build/` | Run `cd build && ./railguard` so relative worker executable paths resolve. |
| Stale IPC behavior or frozen queues after force-killing the app | Leftover `/tmp/b9_*.fifo` pipes | Remove stale FIFOs with `rm -f /tmp/b9_m3_m1.fifo /tmp/b9_m1_m2.fifo /tmp/b9_m2_m3.fifo` and relaunch `./railguard`. |
| `xv6/Makefile` missing from Git status or patches | Bare `Makefile` entry in root `.gitignore` ignores subdirectories too | Change bare `Makefile` to root-anchored `/Makefile` in `.gitignore` so `xv6/Makefile` is tracked properly. |
| `exec test_prio failed` or command not found in xv6 shell | Missing `UPROGS` entry or stale `fs.img` | Confirm `$U/_test_prio`, `$U/_test_trackcap`, and `$U/_test_railstats` are in `UPROGS` inside `xv6/Makefile`, then run `make clean && make qemu`. |
| Cannot exit QEMU terminal | Standard `Ctrl + C` goes to the guest shell | Press **`Ctrl + A`**, release both keys, then press **`X`**. |
