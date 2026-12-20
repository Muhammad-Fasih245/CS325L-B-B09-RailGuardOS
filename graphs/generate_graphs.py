import matplotlib.pyplot as plt
import numpy as np

plt.rcParams.update({
    "figure.facecolor": "#FFFFFF",
    "axes.facecolor": "#F8FAF9",
    "axes.edgecolor": "#CBD5D0",
    "axes.grid": True,
    "grid.color": "#E3EAE6",
    "grid.linestyle": "--",
    "grid.linewidth": 0.8,
    "font.size": 10,
})

FOREST = "#145331"
SAGE = "#529E74"
RED = "#DC2626"
GREY = "#9CA3AF"


def fmt_sec(vals):
    return [f"{v:.3f}".rstrip("0").rstrip(".") + " s" for v in vals]


def sjf_vs_rr():
    bursts = [4, 2, 7, 1, 5, 3, 6, 2]
    n = len(bursts)

    wt = 0
    sjf_wt, sjf_tat = [], []
    for b in sorted(bursts):
        sjf_wt.append(wt)
        wt += b
        sjf_tat.append(wt)

    q = 2
    rem = list(bursts)
    ct = [0] * n
    t = 0
    while any(r > 0 for r in rem):
        for i in range(n):
            if rem[i] > 0:
                run = min(q, rem[i])
                t += run
                rem[i] -= run
                if rem[i] == 0:
                    ct[i] = t
    rr_tat = ct
    rr_wt = [ct[i] - bursts[i] for i in range(n)]

    metrics = ["Mean Waiting Time", "Mean Turnaround Time"]
    sjf_vals = [sum(sjf_wt) / n, sum(sjf_tat) / n]
    rr_vals = [sum(rr_wt) / n, sum(rr_tat) / n]

    x = np.arange(len(metrics))
    w = 0.34
    fig, ax = plt.subplots(figsize=(7.5, 4.6), dpi=300)
    b1 = ax.bar(x - w / 2, sjf_vals, w, label="SJF (Non-Preemptive)", color=FOREST)
    b2 = ax.bar(x + w / 2, rr_vals, w, label="Round Robin (q = 2 s)", color=GREY, hatch="//", edgecolor="#6B7280")

    ax.bar_label(b1, labels=fmt_sec(sjf_vals), padding=4, fontweight="bold", color="#111827")
    ax.bar_label(b2, labels=fmt_sec(rr_vals), padding=4, fontweight="bold", color="#374151")
    ax.set_xticks(x)
    ax.set_xticklabels(metrics)
    ax.set_ylabel("Mean Time (seconds)")
    ax.set_xlabel("Scheduling Metric (8 trains arriving at t = 0)")
    ax.set_title("Module 1 (Signalling): SJF vs Round Robin", fontweight="bold", pad=12)
    ax.set_ylim(0, max(rr_vals) * 1.25)
    ax.set_axisbelow(True)
    ax.legend(frameon=True, facecolor="#FFFFFF", edgecolor="#E3EAE6")
    fig.tight_layout()
    fig.savefig("graphs/m1_sjf_vs_rr.png")
    plt.close(fig)


def banker_vs_fcfs():
    reqs = [1, 2, 1, 2, 1, 3, 1, 1, 2, 1]
    total = 4

    av = total
    banker_safe = 0
    banker_defer = 0
    for i, r in enumerate(reqs):
        if av - r >= 1:
            av -= r
            banker_safe += 1
        else:
            banker_defer += 1
        if i % 2 == 1:
            av = min(total, av + 2)

    av = total
    fcfs_safe = 0
    fcfs_unsafe = 0
    for i, r in enumerate(reqs):
        if r <= av and av - r > 0:
            av -= r
            fcfs_safe += 1
        else:
            if r <= av:
                av -= r
            fcfs_unsafe += 1
        if i % 2 == 1:
            av = min(total, av + 2)

    labels = ["Banker Safe", "Banker Defer", "FCFS Safe", "FCFS Unsafe"]
    vals = [banker_safe, banker_defer, fcfs_safe, fcfs_unsafe]
    colors = [FOREST, GREY, SAGE, RED]
    hatches = ["", "//", "", ""]

    fig, ax = plt.subplots(figsize=(7.5, 4.6), dpi=300)
    bars = ax.bar(labels, vals, width=0.55, color=colors, edgecolor="#4B5563", linewidth=0.6)
    for bar, h in zip(bars, hatches):
        bar.set_hatch(h)

    ax.bar_label(bars, fmt="%d", padding=4, fontweight="bold", color="#111827")
    ax.set_ylabel("Requests (count out of 10)")
    ax.set_xlabel("Allocation Policy & Outcome (4 total platforms)")
    ax.set_title("Module 2 (Station Platforms): Banker's vs FCFS (No Avoidance)", fontweight="bold", pad=12)
    ax.set_ylim(0, 10.5)
    ax.set_axisbelow(True)
    fig.tight_layout()
    fig.savefig("graphs/m2_banker_vs_fcfs.png")
    plt.close(fig)


def priority_vs_fcfs():
    bursts = [6, 2, 4, 1, 5, 3, 4, 2]
    prios = [2, 8, 5, 10, 2, 8, 5, 8]
    n = len(bursts)

    wt = 0
    fcfs_wt, fcfs_tat = [], []
    for b in bursts:
        fcfs_wt.append(wt)
        wt += b
        fcfs_tat.append(wt)

    order = sorted(range(n), key=lambda i: (-prios[i], i))
    wt = 0
    prio_wt, prio_tat = [], []
    for i in order:
        prio_wt.append(wt)
        wt += bursts[i]
        prio_tat.append(wt)

    metrics = ["Mean Waiting Time", "Mean Turnaround Time"]
    fcfs_vals = [sum(fcfs_wt) / n, sum(fcfs_tat) / n]
    prio_vals = [sum(prio_wt) / n, sum(prio_tat) / n]

    x = np.arange(len(metrics))
    w = 0.34
    fig, ax = plt.subplots(figsize=(7.5, 4.6), dpi=300)
    b1 = ax.bar(x - w / 2, fcfs_vals, w, label="FCFS", color=GREY, hatch="//", edgecolor="#6B7280")
    b2 = ax.bar(x + w / 2, prio_vals, w, label="Priority (Non-Preemptive)", color=FOREST)

    ax.bar_label(b1, labels=fmt_sec(fcfs_vals), padding=4, fontweight="bold", color="#374151")
    ax.bar_label(b2, labels=fmt_sec(prio_vals), padding=4, fontweight="bold", color="#111827")
    ax.set_xticks(x)
    ax.set_xticklabels(metrics)
    ax.set_ylabel("Mean Time (seconds)")
    ax.set_xlabel("Scheduling Metric (8 trains arriving at t = 0)")
    ax.set_title("Module 3 (Timetable Planner): Priority vs FCFS", fontweight="bold", pad=12)
    ax.set_ylim(0, max(fcfs_vals) * 1.25)
    ax.set_axisbelow(True)
    ax.legend(frameon=True, facecolor="#FFFFFF", edgecolor="#E3EAE6")
    fig.tight_layout()
    fig.savefig("graphs/m3_priority_vs_fcfs.png")
    plt.close(fig)


if __name__ == "__main__":
    sjf_vs_rr()
    banker_vs_fcfs()
    priority_vs_fcfs()
    print("Generated 3 graphs inside graphs/")
