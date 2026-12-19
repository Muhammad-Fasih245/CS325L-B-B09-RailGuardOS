#include "platforms_tab.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <algorithm>

PlatformsTab::PlatformsTab(PlatformsEngine *eng, QWidget *parent)
    : QWidget(parent),
      engine(eng),
      prevSampleCompleted(0),
      smoothedStopsPerMin(0.0) {
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 14, 20, 14);
    mainLayout->setSpacing(12);

    auto *headerRow = new QHBoxLayout();
    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(2);
    auto *title = new QLabel("Station Platforms & Outage Rerouting");
    title->setObjectName("PageTitle");
    title->setStyleSheet("font-size: 22px; font-weight: 700; color: #111827;");
    auto *subtitle = new QLabel("Module 2 + Extra Feature: Load-balanced semaphores, fault isolation, and automatic train diversion.");
    subtitle->setObjectName("PageSubtitle");
    subtitle->setStyleSheet("font-size: 12px; color: #6B7280;");
    subtitle->setWordWrap(true);
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    headerRow->addLayout(titleBox);
    headerRow->addStretch();

    auto *outageExpBtn = new PillActionButton("⚡", "Run Outage Experiment", PillActionButton::PrimaryGreen);
    auto *benchBtn = new PillActionButton("↗", "Banker's vs FCFS", PillActionButton::OutlineWhite);
    outageExpBtn->setMinimumHeight(38);
    benchBtn->setMinimumHeight(38);
    headerRow->addWidget(outageExpBtn);
    headerRow->addSpacing(8);
    headerRow->addWidget(benchBtn);
    mainLayout->addLayout(headerRow);

    auto *topRow = new QHBoxLayout();
    topRow->setSpacing(12);

    auto *heroCard = new HoverCard(true);
    auto *v1 = new QVBoxLayout(heroCard);
    v1->setContentsMargins(16, 12, 16, 12);
    v1->setSpacing(4);
    auto *hTop1 = new QHBoxLayout();
    auto *t1 = new QLabel("Completed Stops");
    t1->setStyleSheet("color: #D1FAE5; font-size: 12px; font-weight: 600;");
    auto *b1 = new BubbleIconButton("✓", QColor("#FFFFFF"), QColor("#E6F2EC"), QColor("#145331"), 30);
    hTop1->addWidget(t1);
    hTop1->addStretch();
    hTop1->addWidget(b1);
    completedLabel = new QLabel("0");
    completedLabel->setStyleSheet("color: #FFFFFF; font-size: 24px; font-weight: 800;");
    auto *s1 = new QLabel("Balanced across healthy platforms");
    s1->setStyleSheet("color: #A7F3D0; font-size: 11px;");
    v1->addLayout(hTop1);
    v1->addWidget(completedLabel);
    v1->addWidget(s1);
    topRow->addWidget(heroCard, 1);

    auto makeMetricCard = [&](const QString &cardTitle, const QString &sym,
                              QLabel *&valLbl, QLabel *&subLbl,
                              const QString &initial, const QString &sub) {
        auto *card = new HoverCard(false);
        auto *v = new QVBoxLayout(card);
        v->setContentsMargins(16, 12, 16, 12);
        v->setSpacing(4);
        auto *top = new QHBoxLayout();
        auto *t = new QLabel(cardTitle);
        t->setStyleSheet("color: #374151; font-size: 12px; font-weight: 600;");
        auto *b = new BubbleIconButton(sym, QColor("#F4F7F5"), QColor("#E6F2EC"), QColor("#145331"), 30);
        top->addWidget(t);
        top->addStretch();
        top->addWidget(b);
        valLbl = new QLabel(initial);
        valLbl->setStyleSheet("color: #111827; font-size: 22px; font-weight: 800;");
        subLbl = new QLabel(sub);
        subLbl->setStyleSheet("color: #6B7280; font-size: 11px;");
        v->addLayout(top);
        v->addWidget(valLbl);
        v->addWidget(subLbl);
        topRow->addWidget(card, 1);
    };

    QLabel *divSub = nullptr;
    QLabel *pgidSub = nullptr;
    makeMetricCard("Auto-Diverted Trains", "⇄", divertedLabel, divSub, "0", "Rerouted around platform faults");
    makeMetricCard("Live Occupancy", "4", activeSlotsLabel, activeSlotsSubLabel, "0 / 4 Busy", "4 of 4 platforms online");
    makeMetricCard("Process Group", "⚙", pgidLabel, pgidSub, "Standby", "setpgid worker group ID");
    mainLayout->addLayout(topRow);

    auto *bodyRow = new QHBoxLayout();
    bodyRow->setSpacing(14);

    auto *grid = new QGridLayout();
    grid->setSpacing(12);
    for (int i = 0; i < 4; ++i) {
        bayWidgets[i] = new PlatformBayWidget(i);
        grid->addWidget(bayWidgets[i], i / 2, i % 2);
        connect(bayWidgets[i], &PlatformBayWidget::faultToggleRequested, this, [this](int idx) {
            engine->togglePlatformOutage(idx);
        });
    }

    auto *chartCard = new HoverCard(false);
    auto *chartLay = new QVBoxLayout(chartCard);
    chartLay->setContentsMargins(14, 12, 14, 12);
    chartLay->setSpacing(8);

    auto *chartHeader = new QHBoxLayout();
    auto *chartCardTitle = new QLabel("Platform Analytics");
    chartCardTitle->setStyleSheet("font-size: 14px; font-weight: 700; color: #111827;");
    chartHeader->addWidget(chartCardTitle);
    chartHeader->addStretch();

    auto *toggleFrame = new QFrame();
    toggleFrame->setStyleSheet(
        "QFrame { background-color: #F3F6F4; border: 1px solid #E3EAE6; border-radius: 14px; }");
    auto *toggleLay = new QHBoxLayout(toggleFrame);
    toggleLay->setContentsMargins(3, 3, 3, 3);
    toggleLay->setSpacing(2);

    liveToggleBtn = new QPushButton("Live Load");
    outageToggleBtn = new QPushButton("Outage Exp");
    deadlockToggleBtn = new QPushButton("Banker's vs FCFS");
    liveToggleBtn->setCursor(Qt::PointingHandCursor);
    outageToggleBtn->setCursor(Qt::PointingHandCursor);
    deadlockToggleBtn->setCursor(Qt::PointingHandCursor);
    liveToggleBtn->setFixedHeight(24);
    outageToggleBtn->setFixedHeight(24);
    deadlockToggleBtn->setFixedHeight(24);
    toggleLay->addWidget(liveToggleBtn);
    toggleLay->addWidget(outageToggleBtn);
    toggleLay->addWidget(deadlockToggleBtn);
    chartLay->addLayout(chartHeader);
    chartLay->addWidget(toggleFrame, 0, Qt::AlignLeft);

    chartStack = new QStackedWidget();
    liveChart = new LiveChartWidget("Occupancy & Stop Rate", "Time (rolling window)", "Bays / Stops per min");
    liveChart->setEmbedded(true);
    liveChart->setSeriesConfig("Occupied", " bays", 0, "Stops/min", "/min", 1, 0.0);

    chart = new ChartWidget("Outage & Auto-Rerouting", "sec", "Healthy Platform Count", "Mean Wait Time (sec)",
                            nullptr, "Click \"Run Outage Experiment\" or \"Banker's vs FCFS\" above to plot metrics.\nHover over any bar to inspect details.");
    chart->setEmbedded(true);

    chartStack->addWidget(liveChart);
    chartStack->addWidget(chart);
    chartLay->addWidget(chartStack, 1);

    updateToggleStyles(0);

    bodyRow->addLayout(grid, 3);
    bodyRow->addWidget(chartCard, 2);
    mainLayout->addLayout(bodyRow, 1);

    connect(outageExpBtn, &QPushButton::clicked, this, &PlatformsTab::onOutageExperimentClicked);
    connect(benchBtn, &QPushButton::clicked, this, &PlatformsTab::onDeadlockBenchmarkClicked);
    connect(liveToggleBtn, &QPushButton::clicked, this, &PlatformsTab::showLiveLoadMode);
    connect(outageToggleBtn, &QPushButton::clicked, this, &PlatformsTab::showOutageMode);
    connect(deadlockToggleBtn, &QPushButton::clicked, this, &PlatformsTab::showDeadlockMode);

    prevSampleCompleted = engine->getCompletedTrips();
    telemetryTimer.start();

    pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &PlatformsTab::refreshUi);
    pollTimer->start(120);
}

void PlatformsTab::updateToggleStyles(int activeMode) {
    QString activeStyle =
        "QPushButton { background-color: #145331; color: #FFFFFF; border: none;"
        " border-radius: 11px; padding: 0px 9px; font-size: 10px; font-weight: 700; }";
    QString inactiveStyle =
        "QPushButton { background-color: transparent; color: #6B7280; border: none;"
        " border-radius: 11px; padding: 0px 9px; font-size: 10px; font-weight: 600; }"
        "QPushButton:hover { background-color: #E6F2EC; color: #145331; }";
    liveToggleBtn->setStyleSheet(activeMode == 0 ? activeStyle : inactiveStyle);
    outageToggleBtn->setStyleSheet(activeMode == 1 ? activeStyle : inactiveStyle);
    deadlockToggleBtn->setStyleSheet(activeMode == 2 ? activeStyle : inactiveStyle);
}

void PlatformsTab::showLiveLoadMode() {
    chartStack->setCurrentIndex(0);
    updateToggleStyles(0);
}

void PlatformsTab::showOutageMode() {
    onOutageExperimentClicked();
}

void PlatformsTab::showDeadlockMode() {
    onDeadlockBenchmarkClicked();
}

void PlatformsTab::refreshUi() {
    auto snap = engine->getPlatformSnapshot();
    int occupiedCount = 0;
    int healthyCount = 0;
    int totalServed = 0;

    for (const auto &slot : snap) {
        totalServed += slot.served_count;
    }

    for (int i = 0; i < 4 && i < static_cast<int>(snap.size()); ++i) {
        if (!snap[static_cast<size_t>(i)].offline) healthyCount++;
        if (!snap[static_cast<size_t>(i)].offline && snap[static_cast<size_t>(i)].occupied) occupiedCount++;
        bayWidgets[i]->syncSlot(snap[static_cast<size_t>(i)], totalServed);
    }

    int faultedCount = 4 - healthyCount;
    activeSlotsLabel->setText(QString("%1 / 4 Busy").arg(occupiedCount));
    if (faultedCount > 0) {
        activeSlotsSubLabel->setText(QString("%1 of 4 online • %2 faulted").arg(healthyCount).arg(faultedCount));
        activeSlotsSubLabel->setStyleSheet("color: #D97706; font-size: 11px; font-weight: 600;");
    } else {
        activeSlotsSubLabel->setText("4 of 4 platforms online");
        activeSlotsSubLabel->setStyleSheet("color: #6B7280; font-size: 11px;");
    }

    int completed = engine->getCompletedTrips();
    int diverted = engine->getDivertedCount();
    completedLabel->setText(QString::number(completed));
    divertedLabel->setText(QString::number(diverted));
    if (diverted > 0) {
        divertedLabel->setStyleSheet("color: #D97706; font-size: 22px; font-weight: 800;");
    } else {
        divertedLabel->setStyleSheet("color: #111827; font-size: 22px; font-weight: 800;");
    }

    pid_t pgid = engine->getTrainProcessGroup();
    pgidLabel->setText(pgid > 0 ? QString("PGID %1").arg(pgid) : "Standby");

    if (telemetryTimer.elapsed() >= 700) {
        double dt = std::max(0.1, telemetryTimer.restart() / 1000.0);
        int delta = std::max(0, completed - prevSampleCompleted);
        prevSampleCompleted = completed;
        double stopsPerMin = (static_cast<double>(delta) / dt) * 60.0;
        smoothedStopsPerMin = 0.65 * smoothedStopsPerMin + 0.35 * stopsPerMin;
        liveChart->pushSample(static_cast<double>(occupiedCount), smoothedStopsPerMin);
    }
}

void PlatformsTab::onOutageExperimentClicked() {
    chartStack->setCurrentIndex(1);
    updateToggleStyles(1);
    OutageBenchmarkResult res = engine->runOutageBenchmark();
    chart->setChartMeta("Outage & Auto-Rerouting", "sec", "Healthy Platform Count", "Mean Wait Time (sec)");
    chart->setBars({
        {"4 Healthy", res.four_healthy_wait, QColor("#145331"), false, "Full 4-platform capacity — zero queue wait"},
        {"3 Active (1 Fault)", res.three_active_wait, QColor("#529E74"), false, "1 platform offline — auto-rerouted with minimal delay"},
        {"2 Active (2 Faults)", res.two_active_wait, QColor("#9CA3AF"), true, "50% platform outage — higher queueing under peak load"}
    });
}

void PlatformsTab::onDeadlockBenchmarkClicked() {
    chartStack->setCurrentIndex(1);
    updateToggleStyles(2);
    DeadlockBenchmarkResult res = engine->runDeadlockBenchmark();
    chart->setChartMeta("Banker's vs FCFS", "req", "Allocation Policy & Outcome", "Requests (count)");
    chart->setBars({
        {"Banker Safe", static_cast<double>(res.banker_safe_grants), QColor("#145331"), false, "Granted safely while keeping 1 reserve track free"},
        {"Banker Defer", static_cast<double>(res.banker_denied_unsafe), QColor("#9CA3AF"), true, "Held back to prevent entering an unsafe state"},
        {"FCFS Safe", static_cast<double>(res.fcfs_safe), QColor("#529E74"), false, "Granted in arrival order with tracks still free"},
        {"FCFS Unsafe", static_cast<double>(res.fcfs_unsafe), QColor("#DC2626"), false, "Left 0 reserve tracks or blocked — deadlock risk"}
    });
}
