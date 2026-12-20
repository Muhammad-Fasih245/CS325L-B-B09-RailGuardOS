# Extra Feature — Live Platform Outage & Auto-Rerouting (CS-325L Project #B9)

## 1. Title & What This Extra Feature Does

**Live Platform Outage & Auto-Rerouting** extends the base four-platform railway controller with runtime fault injection, dynamic semaphore capacity scaling, Banker's reserve checks under degraded capacity, load-balanced train diversion across healthy platforms, cross-module visual isolation, and a deterministic outage wait-time experiment.

**Why this folder contains only documentation:**
Rather than compiling an isolated standalone demo binary, our extra feature runs live inside the main `railguard` Qt6 application (`CMakeLists.txt` compiles `module1-242782/`, `module2-242713/`, `module3-242767/`, and `app/` together). This note maps directly to the source files, functions, and line ranges where the feature executes.

**What it adds beyond the base requirements:**
- Fault any platform (`P1`–`P4`) live without stopping worker threads or dropping trains (guard rail enforces at least 1 healthy platform online).
- Shrinks/restores the POSIX counting semaphore (`sem_free_platforms`) in real time, including safe handling if a platform goes offline mid-boarding.
- Routes incoming trains around offline bays using Banker's reserve safety check (`free_healthy >= 1`) and lowest-`served_count` load balancing.
- Propagates health count and exact per-platform `offlineMask` across all three modules, the top bar, the sidebar, `TrackCanvas` (Tab 1), `PlatformBayWidget` (Tab 2), and the departure audit table (Tab 3).
- Provides a one-click **`Run Outage Experiment`** comparison chart (`4 Healthy` vs `3 Active (1 Fault)` vs `2 Active (2 Faults)`).

---

## 2. Code Navigation Map

| File Path | Class / Function / Key Variable | Approx. Line Range | Role in Extra Feature |
| :--- | :--- | :--- | :--- |
| `app/rail_ipc.h` | `TrainPacket.healthy_mask`, `ClearedTrain.resource_mask`, `PlatformReport.rerouted` | `8–31` | Shared IPC structs passed over `/tmp/b9_*.fifo` carrying health bitmasks and per-trip rerouted flags. |
| `module2-242713/platforms_engine.h` | `PlatformSlot.offline`, `OutageBenchmarkResult`, `togglePlatformOutage()`, `getDivertedCount()`, `getHealthyPlatformCount()`, `isBankerSafe()`, `sem_free_platforms`, `diverted_trains` | `12–83` | Data structures, public API, mutex/semaphore state, and outage benchmark result type. |
| `module2-242713/platforms_engine.cpp` | `PlatformsEngine::togglePlatformOutage(int idx)` | `102–128` | Fault/restore toggle under `mtx_platforms`; keeps >= 1 platform online; adjusts `sem_free_platforms` via `sem_trywait()` / `sem_post()`. |
| `module2-242713/platforms_engine.cpp` | `getPlatformSnapshot()`, `getDivertedCount()`, `getHealthyPlatformCount()` | `130–160` | Thread-safe read-only getters used by Tab 2 and `main.cpp`. |
| `module2-242713/platforms_engine.cpp` | `PlatformsEngine::isBankerSafe(int free_healthy, int total_healthy)` | `175–178` | Returns `true` only when `total_healthy > 0 && free_healthy >= 1` (reserves at least 1 healthy free track). |
| `module2-242713/platforms_engine.cpp` | `PlatformsEngine::allocatorThreadFunc(void *arg)` | `197–282` | Counts healthy/free slots, checks `isBankerSafe()`, skips offline/occupied bays, selects healthy bay with lowest `served_count`, increments `diverted_trains`, and passes `was_diverted` in `WorkerJob`. |
| `module2-242713/platforms_engine.cpp` | `PlatformsEngine::platformWorkerThreadFunc(void *arg)` | `285–387` | Checks `became_offline` before returning `sem_free_platforms` permit (`371–373`) and writes `rep.rerouted` to `FIFO_M2_TO_M3` (`382–385`). |
| `module2-242713/platforms_engine.cpp` | `PlatformsEngine::runOutageBenchmark()` | `433–449` | Deterministic 16-train wait-time simulation comparing `4`, `3`, and `2` active platforms. |
| `module2-242713/platforms_tab.h` | `bayWidgets[4]`, `divertedLabel`, `activeSlotsLabel`, `activeSlotsSubLabel`, `outageToggleBtn`, `onOutageExperimentClicked()`, `showOutageMode()` | `21–42` | Tab 2 UI handles and slots for fault controls, occupancy KPI, and outage chart view. |
| `module2-242713/platforms_tab.cpp` | `outageExpBtn` (`Run Outage Experiment`), `Auto-Diverted Trains` & `Live Occupancy` cards, `bayWidgets[i]` wiring | `30–34`, `88–103`, `124–162` | Connects per-bay `faultToggleRequested` signal to `engine->togglePlatformOutage(idx)` and wires the `Outage Exp` chart toggle. |
| `module2-242713/platforms_tab.cpp` | `PlatformsTab::refreshUi()` | `199–238` | Updates `X / 4 Busy`, `X of 4 online • Y faulted`, amber `Auto-Diverted Trains` count, and syncs `PlatformBayWidget` cards. |
| `module2-242713/platforms_tab.cpp` | `PlatformsTab::onOutageExperimentClicked()` | `245–254` | Calls `engine->runOutageBenchmark()`, switches segmented toggle to `Outage Exp`, and animates the 3 comparison bars. |
| `app/platform_bay_widget.h` | `syncSlot()`, `faultToggleRequested(int)`, `paintEvent()`, `drawTopHeader()`, `drawSchematicBay()`, `drawMiniSemaphore()`, `drawFaultBarrier()`, `drawCaptionAndLoadBar()` | `49–118`, `130–325`, `507–560` | Renders each bay's `OFFLINE` badge, pulsing red left-accent card border, red mini-semaphore, hatched `TRACK FAULT • AUTO-REROUTING` barrier, load-share bar, and `Simulate Fault` / `Restore Online` button. |
| `app/main.cpp` | `outageCard`, `oCardSub`, `toggleFaultBtn`, `healthBadge`, `faultBubble` | `107–120`, `144–169`, `227–233` | Sidebar **`Toggle P2 Fault`** card (switches to Tab 2), top-bar **`⇄`** quick fault bubble (stays on current tab), and global status badges. |
| `app/main.cpp` | `globalSyncTimer` callback | `256–278` | Every `120 ms`, reads `getHealthyPlatformCount()` and `getPlatformSnapshot()`, updates `signallingEngine`, builds `offlineMask`, calls `tab1->setPlatformOfflineMask(offlineMask)`, and switches badge styling between green and amber. |
| `module1-242782/signalling_engine.h` & `.cpp` | `healthy_platforms`, `setHealthyPlatformCount()`, `getHealthyPlatformCount()`, `healthy_mask`, `resource_mask` | `.h: 36, 42, 65`; `.cpp: 106–108, 119, 145–146, 208, 228` | Tracks live healthy count and encodes `(1 << healthy_platforms) - 1` into outgoing `ClearedTrain.resource_mask` (and manual `TrainPacket.healthy_mask`). |
| `module1-242782/signalling_tab.h` & `.cpp` | `platformOfflineMask`, `setPlatformOfflineMask()`, `healthyPlatsLabel`, `healthyPlatsSubLabel`, `trackCanvas->syncState(...)` | `.h: 22, 46–47, 67`; `.cpp: 126, 229–230, 352–373` | Displays `Destination Platforms` KPI (`X platform fault • Auto-rerouting` in amber when `< 4`) and forwards `offlineMask` to `TrackCanvas`. |
| `app/track_canvas.h` | `syncState()`, `hasOfflineBay()`, `pickHealthyBay()`, `drawHeader()`, `drawTracksAndTurnouts()`, `drawOfflineBarriers()`, `drawPlatformBadges()`, `drawHoverTooltip()` | `56–80`, `235–254`, `378–425`, `489–602`, `689–703`, `1055–1117` | Draws `AUTO-REROUTING` header pill, dashed red turnout curves, hatched `OFFLINE` rail barriers, red `P#` badges, dynamically reassigns approaching trains before `switchStartNorm()`, highlights rerouted curves amber, and shows `REROUTED → P#` in hover tooltips. |
| `module3-242767/timetable_engine.h` & `.cpp` | `DepartureRecord.rerouted`, `platLabel` | `.h: 20`; `.cpp: 267–269, 295` | Receives `rep.rerouted` from `FIFO_M2_TO_M3` and formats assigned platform as `Platform X (Rerouted)`. |
| `module3-242767/timetable_tab.cpp` | `if (r.rerouted)` table highlighting | `314–323` | Tints rerouted departure rows in soft amber (`#FEF3C7`) with bold `#92400E` text in `Completed Departures & Queue Audit`. |
| `app/chart_widget.h` | `ChartWidget::setChartMeta()`, `setBars()` | `59–119` | Animated capsule bar chart displaying the 3-bar `Outage & Auto-Rerouting` experiment with hover callouts and ease-out bar growth. |
| `CMakeLists.txt` | `qt_add_executable(railguard ...)` | `22–43` | Compiles all integrated modules, engines, and custom Qt6 widgets into the single `railguard` binary (`AUTOMOC` enabled). |

---

## 3. How It Works Under the Hood (Step-by-Step Flow)

1. **Fault Trigger (UI):**
   The user clicks **`Simulate Fault`** inside any `PlatformBayWidget` card (emits `faultToggleRequested(index)` → `engine->togglePlatformOutage(idx)`), **`Toggle P2 Fault`** in the bottom-left sidebar card (`platformsEngine.togglePlatformOutage(1)` + switches to Tab 2), or the top-bar **`⇄`** bubble (`platformsEngine.togglePlatformOutage(1)` without changing tabs).

2. **Capacity Guard & Semaphore Adjustment (`PlatformsEngine::togglePlatformOutage`):**
   - Acquires `mtx_platforms`.
   - Counts currently online platforms; if `healthy <= 1`, returns `false` so at least one platform stays operational.
   - Sets `platform_slots[idx].offline = true`.
   - If the bay is currently free (`!platform_slots[idx].occupied`), immediately calls `sem_trywait(&sem_free_platforms)` to drop available semaphore permits by `1`.
   - Releases `mtx_platforms`.

3. **Safe Allocation & Auto-Rerouting (`PlatformsEngine::allocatorThreadFunc`):**
   - Waits on `sem_pending_trains` and `sem_free_platforms`.
   - Under `mtx_platforms`, recomputes `free_healthy` and `total_healthy`.
   - Calls `isBankerSafe(free_healthy, total_healthy)` (`total_healthy > 0 && free_healthy >= 1`). If unsafe, releases the lock and skips dispatch.
   - Starts at `preferred_idx = rr_cursor` and scans all 4 slots, skipping any bay where `offline` or `occupied` is `true`, choosing the healthy free bay with the **lowest `served_count`**.
   - Flags `diverted = (total_healthy < 4) && (chosen_idx != preferred_idx || platform_slots[preferred_idx].offline)` and increments `diverted_trains`.
   - Marks `platform_slots[chosen_idx]` occupied, advances `rr_cursor`, and spawns a detached `platformWorkerThreadFunc` passing `was_diverted` in `WorkerJob`.

4. **Mid-Boarding Fault Safety & IPC Report (`PlatformsEngine::platformWorkerThreadFunc`):**
   - Forks and runs `./train_worker` via `execl()` inside the shared process group (`setpgid()`), waits on the worker pipe + `waitpid()`.
   - Checks `became_offline = platform_slots[chosen_idx].offline` under `mtx_platforms` and increments `served_count` and `completed_trips`.
   - Calls `sem_post(&sem_free_platforms)` **only if `!became_offline`**, preventing a faulted platform from leaking an extra permit back into the semaphore.
   - Writes `struct PlatformReport` with `rep.rerouted = was_diverted ? 1 : 0` to `FIFO_M2_TO_M3` (`/tmp/b9_m2_m3.fifo`).

5. **Cross-Module Propagation & Live Visual Updates (`app/main.cpp` + Tabs 1, 2, 3):**
   - Every `120 ms`, `globalSyncTimer` reads `getHealthyPlatformCount()` and `getPlatformSnapshot()`, calls `signallingEngine.setHealthyPlatformCount(healthy)` (which updates `resource_mask` / `healthy_mask`), builds the 4-bit `offlineMask` (`1 << (slot.platform_id - 1)`), and passes it to `tab1->setPlatformOfflineMask(offlineMask)`.
   - Top bar badge switches from `● 4 / 4 PLATFORMS ONLINE` to `● X / 4 HEALTHY • AUTO-REROUTING`, and the sidebar card subtitle changes to `X / 4 Online • Rerouting Active`.
   - **Tab 1 (`TrackCanvas`):** Renders a hatched red `OFFLINE` barrier on each offline bay, marks its Bezier turnout dashed red, shows the amber `AUTO-REROUTING` header pill, reassigns any approaching train before `switchStartNorm()` via `pickHealthyBay()`, highlights active rerouted curves amber (`#D97706`), and displays `REROUTED → P#` on hover.
   - **Tab 2 (`PlatformBayWidget`):** Turns the faulted card red-accented with a pulsing left stripe, `OFFLINE` badge, red mini-semaphore beacon, hatched `TRACK FAULT • AUTO-REROUTING` barrier, and switches its button to **`Restore Online`**. KPI cards show `X / 4 Busy`, `X of 4 online • Y faulted`, and amber `Auto-Diverted Trains`.
   - **Tab 3 (`TimetableEngine` + `TimetableTab`):** Formats `rep.rerouted != 0` reports as `Platform X (Rerouted)` and highlights those rows in soft amber (`#FEF3C7`) with bold `#92400E` text.

6. **Restoration Back to Normal Capacity:**
   Clicking **`Restore Online`** (or toggling P2 again) sets `platform_slots[idx].offline = false` under `mtx_platforms` and calls `sem_post(&sem_free_platforms)` if the bay is unoccupied. On the next `120 ms` sync tick, `offlineMask` clears, barriers disappear, `healthy_platforms` returns to `4`, and badges revert to green.

---

## 4. Controlled Experiment & Benchmark Details

Implemented deterministically in `PlatformsEngine::runOutageBenchmark()` (`module2-242713/platforms_engine.cpp:433–449`) and plotted by `PlatformsTab::onOutageExperimentClicked()` (`module2-242713/platforms_tab.cpp:245–254`):

- **Independent variable:** Number of active healthy platforms (`activePlats` = `4`, `3`, `2`).
- **Controlled workload:** `16` trains arriving evenly every `1.0 s` (`arrival = t * 1.0`, `t = 0..15`), each requiring a fixed `2.5 s` service dwell time and assigned to the earliest-free platform (`std::min_element(freeAt.begin(), freeAt.end())`).
- **Dependent metric:** Mean queue wait time in seconds (`totalWait / 16.0`).
- **Computed values (deterministic simulation, not random):**
  - **`4 Healthy`:** `0.0 sec` average wait (full 4-platform capacity).
  - **`3 Active (1 Fault)`:** `0.0 sec` average wait (`3 × 1.0 s = 3.0 s ≥ 2.5 s`, so a healthy platform is always free upon arrival).
  - **`2 Active (2 Faults)`:** `1.75 sec` average wait, displayed as **`1.8 sec`** (rounded to 1 decimal place on `ChartWidget`; total wait `28.0 / 16.0`).

*Note on live vs. simulated data:* `runOutageBenchmark()` uses the deterministic 16-train simulation above for reproducible comparison, whereas `Auto-Diverted Trains`, `Live Occupancy`, `Completed Stops`, `Served: N`, load-share bars, `Live Load` chart points, `TrackCanvas` rerouting, and Tab 3 `(Rerouted)` rows are all driven dynamically at runtime by the real POSIX worker threads and FIFOs.

---

## 5. Demo Walkthrough

1. Start `./railguard` from inside `build/`. Confirm the top bar shows **`● 4 / 4 PLATFORMS ONLINE`**.
2. Click **`Station Platforms`** in the left sidebar (Tab 2). All 4 `PlatformBayWidget` bays cycle between `FREE` and `BOARDING`, with `Live Occupancy` reading `X / 4 Busy` and `4 of 4 platforms online`.
3. Click **`Simulate Fault`** on **Platform 2** (or **`Toggle P2 Fault`** in the bottom-left sidebar card).
   - **Result:** Platform 2 shows a pulsing red border, `OFFLINE` badge, red mini-semaphore, and hatched `TRACK FAULT • AUTO-REROUTING` barrier, and its button switches to **`Restore Online`**. The top bar turns amber (`● 3 / 4 HEALTHY • AUTO-REROUTING`), `Live Occupancy` updates to `3 of 4 online • 1 faulted`, and `Auto-Diverted Trains` increments in amber.
4. Click **`Signalling`** (Tab 1) and hover over a train moving through the junction.
   - **Result:** Bay `P2` displays a hatched `OFFLINE` barrier and dashed red turnout curve. Active trains bypass `P2` along amber-highlighted curves, hover tooltips display **`REROUTED → P#`**, and `Destination Platforms` shows `3 / 4 Online` with `1 platform fault • Auto-rerouting`.
5. Click **`Timetable Planner`** (Tab 3).
   - **Result:** Newly completed diverted trips appear in **`Completed Departures & Queue Audit`** tinted amber with **`Platform X (Rerouted)`**.
6. Return to **`Station Platforms`** (Tab 2) and click **`Run Outage Experiment`** (top-right button) or select **`Outage Exp`** in the `Platform Analytics` toggle.
   - **Result:** Animated capsule bars show `4 Healthy (0.0 sec)`, `3 Active (1 Fault) (0.0 sec)`, and `2 Active (2 Faults) (1.8 sec)`, with hover tooltips summarizing each configuration.
7. Click **`Restore Online`** on Platform 2 (or **`Toggle P2 Fault`** again).
   - **Result:** Platform 2 returns to `FREE` / `BOARDING`, the top bar returns to **`● 4 / 4 PLATFORMS ONLINE`**, and Tab 1 clears the `P2` barrier automatically.
