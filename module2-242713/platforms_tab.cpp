#include "platforms_tab.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>

PlatformsTab::PlatformsTab(PlatformsEngine *eng, QWidget *parent)
    : QWidget(parent), engine(eng) {
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 20, 24, 20);
    mainLayout->setSpacing(16);

    // Header Row
    auto *headerRow = new QHBoxLayout();
    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(4);
    auto *title = new QLabel("Station Platforms & Outage Rerouting");
    title->setObjectName("PageTitle");
    auto *subtitle = new QLabel("Module 2 + Extra Feature: Load-balanced semaphores, fault isolation, and automatic train diversion.");
    subtitle->setObjectName("PageSubtitle");
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    headerRow->addLayout(titleBox);
    headerRow->addStretch();

    auto *outageExpBtn = new PillActionButton("⚡", "Run Outage Experiment", PillActionButton::PrimaryGreen);
    auto *benchBtn = new PillActionButton("↗", "Banker's vs Wait-Die", PillActionButton::OutlineWhite);
    headerRow->addWidget(outageExpBtn);
    headerRow->addSpacing(8);
    headerRow->addWidget(benchBtn);
    mainLayout->addLayout(headerRow);

    // Top Summary KPI Row (4 Cards)
    auto *topRow = new QHBoxLayout();
    topRow->setSpacing(14);

    auto *heroCard = new HoverCard(true);
    auto *v1 = new QVBoxLayout(heroCard);
    v1->setContentsMargins(16, 14, 16, 14);
    v1->setSpacing(6);
    auto *hTop1 = new QHBoxLayout();
    auto *t1 = new QLabel("Completed Stops");
    t1->setStyleSheet("color: #D1FAE5; font-size: 13px; font-weight: 600;");
    auto *b1 = new BubbleIconButton("✓", QColor("#FFFFFF"), QColor("#E6F2EC"), QColor("#145331"), 32);
    hTop1->addWidget(t1);
    hTop1->addStretch();
    hTop1->addWidget(b1);
    completedLabel = new QLabel("0");
    completedLabel->setStyleSheet("color: #FFFFFF; font-size: 26px; font-weight: 800;");
    auto *s1 = new QLabel("Balanced across healthy platforms");
    s1->setStyleSheet("color: #A7F3D0; font-size: 11px;");
    v1->addLayout(hTop1);
    v1->addWidget(completedLabel);
    v1->addWidget(s1);

    auto makeMetricCard = [&](const QString &cardTitle, const QString &sym,
                              QLabel *&valLbl, const QString &initial, const QString &sub) {
        auto *card = new HoverCard(false);
        auto *v = new QVBoxLayout(card);
        v->setContentsMargins(16, 14, 16, 14);
        v->setSpacing(6);
        auto *top = new QHBoxLayout();
        auto *t = new QLabel(cardTitle);
        t->setStyleSheet("color: #374151; font-size: 13px; font-weight: 600;");
        auto *b = new BubbleIconButton(sym, QColor("#F4F7F5"), QColor("#E6F2EC"), QColor("#145331"), 32);
        top->addWidget(t);
        top->addStretch();
        top->addWidget(b);
        valLbl = new QLabel(initial);
        valLbl->setStyleSheet("color: #111827; font-size: 24px; font-weight: 800;");
        auto *s = new QLabel(sub);
        s->setStyleSheet("color: #6B7280; font-size: 11px;");
        v->addLayout(top);
        v->addWidget(valLbl);
        v->addWidget(s);
        topRow->addWidget(card, 1);
    };

    topRow->addWidget(heroCard, 1);
    makeMetricCard("Auto-Diverted Trains", "⇄", divertedLabel, "0", "Rerouted around platform faults");
    makeMetricCard("Live Occupancy", "4", activeSlotsLabel, "0 / 4 Healthy", "Active trains vs online capacity");
    makeMetricCard("Process Group", "⚙", pgidLabel, "Standby", "setpgid worker group ID");
    mainLayout->addLayout(topRow);

    // Bottom Split: 2x2 Interactive Platform Grid + Capsule Chart
    auto *bodyRow = new QHBoxLayout();
    bodyRow->setSpacing(18);

    auto *grid = new QGridLayout();
    grid->setSpacing(14);
    for (int i = 0; i < 4; ++i) {
        platformCards[i] = new HoverCard(false);
        auto *box = new QVBoxLayout(platformCards[i]);
        box->setContentsMargins(16, 14, 16, 14);
        box->setSpacing(6);

        auto *pTop = new QHBoxLayout();
        auto *pTitle = new QLabel(QString("PLATFORM %1").arg(i + 1));
        pTitle->setStyleSheet("font-weight: 700; color: #6B7280; font-size: 12px;");
        platformBubbles[i] = new BubbleIconButton(QString::number(i + 1), QColor("#E6F2EC"), QColor("#145331"), QColor("#145331"), 30);
        pTop->addWidget(pTitle);
        pTop->addStretch();
        pTop->addWidget(platformBubbles[i]);

        platformStatus[i] = new QLabel("FREE");
        platformStatus[i]->setStyleSheet("color: #165B33; font-size: 19px; font-weight: 800;");

        platformTrain[i] = new QLabel("Ready for incoming train");
        platformTrain[i]->setStyleSheet("color: #4B5563; font-size: 12px;");

        auto *bottomBar = new QHBoxLayout();
        platformServed[i] = new QLabel("Served: 0");
        platformServed[i]->setStyleSheet("color: #145331; font-size: 11px; font-weight: 700;");

        platformFaultBtns[i] = new PillActionButton("!", "Simulate Fault", PillActionButton::OutlineWhite);
        platformFaultBtns[i]->setMinimumHeight(32);

        bottomBar->addWidget(platformServed[i]);
        bottomBar->addStretch();
        bottomBar->addWidget(platformFaultBtns[i]);

        box->addLayout(pTop);
        box->addWidget(platformStatus[i]);
        box->addWidget(platformTrain[i]);
        box->addLayout(bottomBar);
        grid->addWidget(platformCards[i], i / 2, i % 2);

        connect(platformFaultBtns[i], &QPushButton::clicked, [this, i]() {
            engine->togglePlatformOutage(i);
        });
    }

    chart = new ChartWidget("Outage & Auto-Rerouting Experiment", "sec", "Healthy Platform Count", "Mean Wait Time (sec)");

    bodyRow->addLayout(grid, 3);
    bodyRow->addWidget(chart, 2);
    mainLayout->addLayout(bodyRow, 1);

    connect(outageExpBtn, &QPushButton::clicked, this, &PlatformsTab::onOutageExperimentClicked);
    connect(benchBtn, &QPushButton::clicked, this, &PlatformsTab::onDeadlockBenchmarkClicked);

    pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &PlatformsTab::refreshUi);
    pollTimer->start(120);
}

void PlatformsTab::refreshUi() {
    auto snap = engine->getPlatformSnapshot();
    int occupiedCount = 0;
    int healthyCount = 0;

    for (int i = 0; i < 4; ++i) {
        if (!snap[i].offline) healthyCount++;

        if (snap[i].offline) {
            platformCards[i]->setAlertMode(true);
            platformStatus[i]->setText("OFFLINE • FAULT");
            platformStatus[i]->setStyleSheet("color: #FFFFFF; font-size: 19px; font-weight: 800;");
            platformBubbles[i]->setSymbol("✕");
            platformBubbles[i]->setColors(QColor("#FFFFFF"), QColor("#FEE2E2"), QColor("#DC2626"));
            platformTrain[i]->setText("Track maintenance • Trains auto-diverted");
            platformTrain[i]->setStyleSheet("color: #FECACA; font-size: 12px;");
            platformServed[i]->setStyleSheet("color: #FEE2E2; font-size: 11px; font-weight: 700;");
            platformFaultBtns[i]->setVariant(PillActionButton::PrimaryGreen);
            platformFaultBtns[i]->setIconText("✓");
            platformFaultBtns[i]->setLabelText("Restore Online");
        } else if (snap[i].occupied) {
            occupiedCount++;
            platformCards[i]->setAlertMode(false);
            platformStatus[i]->setText("OCCUPIED");
            platformStatus[i]->setStyleSheet("color: #D97706; font-size: 19px; font-weight: 800;");
            platformBubbles[i]->setSymbol(QString::number(i + 1));
            platformBubbles[i]->setColors(QColor("#FEF3C7"), QColor("#FDE68A"), QColor("#B45309"));
            platformTrain[i]->setText(
                QString("TR-%1 • %2 (PID: %3)")
                    .arg(snap[i].train_id)
                    .arg(snap[i].route)
                    .arg(snap[i].worker_pid));
            platformTrain[i]->setStyleSheet("color: #374151; font-size: 12px; font-weight: 600;");
            platformServed[i]->setStyleSheet("color: #145331; font-size: 11px; font-weight: 700;");
            platformFaultBtns[i]->setVariant(PillActionButton::OutlineWhite);
            platformFaultBtns[i]->setIconText("!");
            platformFaultBtns[i]->setLabelText("Simulate Fault");
        } else {
            platformCards[i]->setAlertMode(false);
            platformStatus[i]->setText("FREE");
            platformStatus[i]->setStyleSheet("color: #165B33; font-size: 19px; font-weight: 800;");
            platformBubbles[i]->setSymbol(QString::number(i + 1));
            platformBubbles[i]->setColors(QColor("#E6F2EC"), QColor("#D1E7DC"), QColor("#145331"));
            platformTrain[i]->setText("Semaphore slot unlocked • Ready");
            platformTrain[i]->setStyleSheet("color: #4B5563; font-size: 12px;");
            platformServed[i]->setStyleSheet("color: #145331; font-size: 11px; font-weight: 700;");
            platformFaultBtns[i]->setVariant(PillActionButton::OutlineWhite);
            platformFaultBtns[i]->setIconText("!");
            platformFaultBtns[i]->setLabelText("Simulate Fault");
        }
        platformServed[i]->setText(QString("Served: %1").arg(snap[i].served_count));
    }

    activeSlotsLabel->setText(QString("%1 / %2 Healthy").arg(occupiedCount).arg(healthyCount));
    completedLabel->setText(QString::number(engine->getCompletedTrips()));
    divertedLabel->setText(QString::number(engine->getDivertedCount()));
    if (engine->getDivertedCount() > 0) {
        divertedLabel->setStyleSheet("color: #D97706; font-size: 24px; font-weight: 800;");
    }

    pid_t pgid = engine->getTrainProcessGroup();
    pgidLabel->setText(pgid > 0 ? QString("PGID %1").arg(pgid) : "Standby");
}

void PlatformsTab::onOutageExperimentClicked() {
    OutageBenchmarkResult res = engine->runOutageBenchmark();
    chart->setAxisLabels("Healthy Platform Count", "Mean Wait Time (sec)");
    chart->setBars({
        {"4 Healthy", res.four_healthy_wait, QColor("#145331"), false, "Full 4-platform capacity — zero queue wait"},
        {"3 Active (1 Fault)", res.three_active_wait, QColor("#529E74"), false, "1 platform offline — auto-rerouted with minimal delay"},
        {"2 Active (2 Faults)", res.two_active_wait, QColor("#9CA3AF"), true, "50% platform outage — higher queueing under peak load"}
    });
}

void PlatformsTab::onDeadlockBenchmarkClicked() {
    DeadlockBenchmarkResult res = engine->runDeadlockBenchmark();
    chart->setAxisLabels("Deadlock Policy & Outcome", "Requests (count)");
    chart->setBars({
        {"Banker Safe", static_cast<double>(res.banker_safe_grants), QColor("#145331"), false, "Granted safely while keeping 1 exit track free"},
        {"Banker Defer", static_cast<double>(res.banker_denied_unsafe), QColor("#9CA3AF"), true, "Held briefly to prevent unsafe deadlock state"},
        {"Wait-Die OK", static_cast<double>(res.waitdie_grants), QColor("#529E74"), false, "Older train preempted younger resource holder"},
        {"Wait-Die Abort", static_cast<double>(res.waitdie_aborts), QColor("#DC2626"), false, "Younger trains aborted & restarted under Wait-Die"}
    });
}