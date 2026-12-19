#include "signalling_tab.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QFont>
#include <QColor>
#include <algorithm>
#include <cmath>

SignallingTab::SignallingTab(SignallingEngine *eng, QWidget *parent)
    : QWidget(parent),
      engine(eng),
      manualTrainSeq(900),
      lastHaltState(false),
      platformOfflineMask(-1),
      lastQueueTarget(0),
      displayedQueueVal(0.0),
      queueFlashAlpha(0.0),
      prevSampleCleared(0),
      smoothedThroughput(0.0),
      benchmarkLoaded(false) {
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 14, 20, 14);
    mainLayout->setSpacing(11);

    auto *headerRow = new QHBoxLayout();
    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(2);
    auto *title = new QLabel("Track Signalling Control");
    title->setObjectName("PageTitle");
    title->setStyleSheet("font-size: 22px; font-weight: 700; color: #111827;");
    auto *subtitle = new QLabel("Module 1 (M1–M7): SJF priority queue, SIGUSR1 emergency halt, and block clearance.");
    subtitle->setObjectName("PageSubtitle");
    subtitle->setStyleSheet("font-size: 12px; color: #6B7280;");
    subtitle->setWordWrap(true);
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    headerRow->addLayout(titleBox);
    headerRow->addStretch();

    auto *injectBtn = new PillActionButton("+", "Inject Express Train", PillActionButton::PrimaryGreen);
    emergencyBtn = new PillActionButton("!", "Emergency All-Red (SIGUSR1)", PillActionButton::DangerRed);
    auto *benchBtn = new PillActionButton("↗", "Run SJF vs RR Benchmark", PillActionButton::OutlineWhite);
    injectBtn->setMinimumHeight(38);
    emergencyBtn->setMinimumHeight(38);
    benchBtn->setMinimumHeight(38);

    headerRow->addWidget(injectBtn);
    headerRow->addSpacing(6);
    headerRow->addWidget(emergencyBtn);
    headerRow->addSpacing(6);
    headerRow->addWidget(benchBtn);
    mainLayout->addLayout(headerRow);

    emergencyBanner = new QFrame();
    emergencyBanner->setStyleSheet(
        "QFrame { background-color: #FEF2F2; border: 1.5px solid #DC2626; border-radius: 14px; }"
        "QLabel { color: #991B1B; font-weight: 700; font-size: 12px; border: none; }");
    auto *bannerLay = new QHBoxLayout(emergencyBanner);
    bannerLay->setContentsMargins(14, 7, 14, 7);
    auto *bannerIcon = new BubbleIconButton("!", QColor("#DC2626"), QColor("#B91C1C"), QColor("#FFFFFF"), 28);
    auto *bannerText = new QLabel(
        "EMERGENCY ALL-RED HALT ACTIVE (SIGUSR1) — Track signals locked RED. Incoming trains held in queue.");
    auto *resumePill = new PillActionButton("✓", "Resume Now", PillActionButton::PrimaryGreen);
    resumePill->setMinimumHeight(30);
    bannerLay->addWidget(bannerIcon);
    bannerLay->addSpacing(8);
    bannerLay->addWidget(bannerText);
    bannerLay->addStretch();
    bannerLay->addWidget(resumePill);
    emergencyBanner->setVisible(false);
    mainLayout->addWidget(emergencyBanner);

    auto *kpiRow = new QHBoxLayout();
    kpiRow->setSpacing(12);

    signalHeroCard = new HoverCard(true);
    auto *heroLay = new QVBoxLayout(signalHeroCard);
    heroLay->setContentsMargins(16, 11, 14, 11);
    heroLay->setSpacing(3);
    auto *heroTop = new QHBoxLayout();
    signalTitleLabel = new QLabel("Master Track Signal");
    signalTitleLabel->setStyleSheet("color: #D1FAE5; font-size: 12px; font-weight: 600;");
    signalBubble = new BubbleIconButton("✓", QColor("#FFFFFF"), QColor("#E6F2EC"), QColor("#145331"), 30);
    heroTop->addWidget(signalTitleLabel);
    heroTop->addStretch();
    heroTop->addWidget(signalBubble);

    signalLampLabel = new QLabel("GREEN • OPEN");
    signalLampLabel->setStyleSheet("color: #FFFFFF; font-size: 18px; font-weight: 800;");
    signalSubLabel = new QLabel("Track block clear • SJF active");
    signalSubLabel->setStyleSheet("color: #A7F3D0; font-size: 11px;");
    heroLay->addLayout(heroTop);
    heroLay->addWidget(signalLampLabel);
    heroLay->addWidget(signalSubLabel);
    kpiRow->addWidget(signalHeroCard, 1);

    auto makeWhiteCard = [&](const QString &cardTitle, const QString &iconSym,
                             QLabel *&valLbl, QLabel *&subLbl, const QString &subText) {
        auto *card = new HoverCard(false);
        auto *lay = new QVBoxLayout(card);
        lay->setContentsMargins(15, 11, 15, 11);
        lay->setSpacing(3);

        auto *top = new QHBoxLayout();
        auto *tLbl = new QLabel(cardTitle);
        tLbl->setStyleSheet("color: #374151; font-size: 12px; font-weight: 600;");
        auto *bubble = new BubbleIconButton(iconSym, QColor("#F4F7F5"), QColor("#E6F2EC"), QColor("#145331"), 30);
        top->addWidget(tLbl);
        top->addStretch();
        top->addWidget(bubble);

        valLbl = new QLabel("0");
        valLbl->setStyleSheet(
            "color: #111827; font-size: 23px; font-weight: 800; padding: 0px 4px; border-radius: 7px;");
        subLbl = new QLabel(subText);
        subLbl->setStyleSheet("color: #6B7280; font-size: 11px;");

        lay->addLayout(top);
        lay->addWidget(valLbl);
        lay->addWidget(subLbl);
        kpiRow->addWidget(card, 1);
    };

    QLabel *qSub = nullptr, *cSub = nullptr;
    makeWhiteCard("Trains Waiting in Queue", "Q", queueCountLabel, qSub, "Protected by Mutex + Semaphore");
    makeWhiteCard("Total Cleared Trains", "✓", clearedCountLabel, cSub, "Dispatched via FIFO to Platforms");
    makeWhiteCard("Destination Platforms", "P", healthyPlatsLabel, healthyPlatsSubLabel, "All 4 platforms online");
    mainLayout->addLayout(kpiRow);

    trackCanvas = new TrackCanvas();
    mainLayout->addWidget(trackCanvas);

    auto *contentRow = new QHBoxLayout();
    contentRow->setSpacing(14);

    auto *tableCard = new HoverCard(false);
    auto *tableLay = new QVBoxLayout(tableCard);
    tableLay->setContentsMargins(14, 12, 14, 12);
    tableLay->setSpacing(6);
    auto *tblHeader = new QLabel("Live Signal Clearance Feed");
    tblHeader->setStyleSheet("font-size: 14px; font-weight: 700; color: #111827;");
    tableLay->addWidget(tblHeader);

    logTable = new QTableWidget(0, 5);
    logTable->setHorizontalHeaderLabels({"Train ID", "Route Name", "Priority", "Signal Status", "Scheduler"});
    logTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    logTable->verticalHeader()->setVisible(false);
    logTable->verticalHeader()->setDefaultSectionSize(34);
    logTable->setAlternatingRowColors(true);
    logTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    logTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    logTable->setShowGrid(false);
    logTable->setCornerButtonEnabled(false);
    logTable->setMinimumHeight(210);
    logTable->setStyleSheet(
        "QTableWidget { border: 1px solid #E3EAE6; border-radius: 12px; padding: 3px; background: #FFFFFF; }"
        "QTableWidget::item { padding: 3px 8px; border-bottom: 1px solid #F1F5F3; font-size: 12px; }"
        "QTableCornerButton::section, QTableView::corner, QAbstractScrollArea::corner { background: transparent; border: none; }"
        "QHeaderView::section { padding: 6px 8px; font-size: 11px; }");
    tableLay->addWidget(logTable);

    auto *chartCard = new HoverCard(false);
    auto *chartLay = new QVBoxLayout(chartCard);
    chartLay->setContentsMargins(14, 10, 14, 10);
    chartLay->setSpacing(6);

    auto *chartHeader = new QHBoxLayout();
    auto *chartCardTitle = new QLabel("Signal Telemetry");
    chartCardTitle->setStyleSheet("font-size: 14px; font-weight: 700; color: #111827;");

    auto *toggleFrame = new QFrame();
    toggleFrame->setStyleSheet(
        "QFrame { background-color: #F3F6F4; border: 1px solid #E3EAE6; border-radius: 14px; }");
    auto *toggleLay = new QHBoxLayout(toggleFrame);
    toggleLay->setContentsMargins(3, 3, 3, 3);
    toggleLay->setSpacing(2);

    liveToggleBtn = new QPushButton("Live Stream");
    benchToggleBtn = new QPushButton("M6 SJF vs RR");
    liveToggleBtn->setCursor(Qt::PointingHandCursor);
    benchToggleBtn->setCursor(Qt::PointingHandCursor);
    liveToggleBtn->setFixedHeight(24);
    benchToggleBtn->setFixedHeight(24);
    toggleLay->addWidget(liveToggleBtn);
    toggleLay->addWidget(benchToggleBtn);

    chartHeader->addWidget(chartCardTitle);
    chartHeader->addStretch();
    chartHeader->addWidget(toggleFrame);
    chartLay->addLayout(chartHeader);

    chartStack = new QStackedWidget();
    liveChart = new LiveChartWidget("Queue Depth & Throughput", "Time (rolling window)", "Live Count / Rate");
    liveChart->setEmbedded(true);
    chart = new ChartWidget("M6: SJF vs Round Robin", "sec", "Scheduling Metric", "Mean Time (sec)",
                            nullptr, "Click \"Run SJF vs RR Benchmark\" above to plot comparison metrics.\nHover over any bar to inspect details.");
    chart->setEmbedded(true);
    chartStack->addWidget(liveChart);
    chartStack->addWidget(chart);
    chartLay->addWidget(chartStack, 1);

    updateToggleStyles(true);

    contentRow->addWidget(tableCard, 3);
    contentRow->addWidget(chartCard, 2);
    mainLayout->addLayout(contentRow, 1);

    connect(emergencyBtn, &QPushButton::clicked, this, &SignallingTab::onEmergencyClicked);
    connect(resumePill, &QPushButton::clicked, this, &SignallingTab::onEmergencyClicked);
    connect(signalBubble, &QPushButton::clicked, this, &SignallingTab::onEmergencyClicked);
    connect(injectBtn, &QPushButton::clicked, this, &SignallingTab::onInjectExpressClicked);
    connect(benchBtn, &QPushButton::clicked, this, &SignallingTab::onBenchmarkClicked);
    connect(liveToggleBtn, &QPushButton::clicked, this, &SignallingTab::showLiveChartMode);
    connect(benchToggleBtn, &QPushButton::clicked, this, &SignallingTab::showBenchmarkChartMode);

    kpiAnimTimer = new QTimer(this);
    kpiAnimTimer->setInterval(30);
    connect(kpiAnimTimer, &QTimer::timeout, this, &SignallingTab::stepKpiAnimation);

    prevSampleCleared = engine->getClearedCount();
    telemetryClock.start();

    pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &SignallingTab::refreshUi);
    pollTimer->start(120);
}

void SignallingTab::setPlatformOfflineMask(int mask) {
    platformOfflineMask = mask;
}

void SignallingTab::updateToggleStyles(bool liveActive) {
    QString activeStyle =
        "QPushButton { background-color: #145331; color: #FFFFFF; border: none;"
        " border-radius: 11px; padding: 0px 10px; font-size: 11px; font-weight: 700; }";
    QString inactiveStyle =
        "QPushButton { background-color: transparent; color: #6B7280; border: none;"
        " border-radius: 11px; padding: 0px 10px; font-size: 11px; font-weight: 600; }"
        "QPushButton:hover { background-color: #E6F2EC; color: #145331; }";
    liveToggleBtn->setStyleSheet(liveActive ? activeStyle : inactiveStyle);
    benchToggleBtn->setStyleSheet(liveActive ? inactiveStyle : activeStyle);
}

void SignallingTab::showLiveChartMode() {
    chartStack->setCurrentIndex(0);
    updateToggleStyles(true);
}

void SignallingTab::showBenchmarkChartMode() {
    if (!benchmarkLoaded) {
        onBenchmarkClicked();
        return;
    }
    chartStack->setCurrentIndex(1);
    updateToggleStyles(false);
    chart->replayAnimation();
}

void SignallingTab::filterRows(const QString &query) {
    activeFilter = query.trimmed();
    for (int r = 0; r < logTable->rowCount(); ++r) {
        bool match = activeFilter.isEmpty();
        for (int c = 0; c < logTable->columnCount() && !match; ++c) {
            if (logTable->item(r, c) && logTable->item(r, c)->text().contains(activeFilter, Qt::CaseInsensitive)) {
                match = true;
            }
        }
        logTable->setRowHidden(r, !match);
    }
}

void SignallingTab::stepKpiAnimation() {
    bool active = false;

    double diff = static_cast<double>(lastQueueTarget) - displayedQueueVal;
    if (std::abs(diff) > 0.08) {
        displayedQueueVal += diff * 0.28;
        active = true;
    } else {
        displayedQueueVal = static_cast<double>(lastQueueTarget);
    }
    queueCountLabel->setText(QString::number(static_cast<int>(std::round(displayedQueueVal))));

    if (queueFlashAlpha > 0.01) {
        queueFlashAlpha = std::max(0.0, queueFlashAlpha - 0.055);
        int fgR = static_cast<int>(17 + (217 - 17) * queueFlashAlpha);
        int fgG = static_cast<int>(24 + (119 - 24) * queueFlashAlpha);
        int fgB = static_cast<int>(39 + (6 - 39) * queueFlashAlpha);
        int bgA = static_cast<int>(210 * queueFlashAlpha);
        queueCountLabel->setStyleSheet(
            QString("color: rgb(%1,%2,%3); background-color: rgba(254,243,199,%4);"
                    " font-size: 23px; font-weight: 800; padding: 0px 6px; border-radius: 7px;")
                .arg(fgR).arg(fgG).arg(fgB).arg(bgA));
        active = true;
    } else {
        queueFlashAlpha = 0.0;
        queueCountLabel->setStyleSheet(
            "color: #111827; background: transparent;"
            " font-size: 23px; font-weight: 800; padding: 0px 4px; border-radius: 7px;");
    }

    if (!active) {
        kpiAnimTimer->stop();
    }
}

void SignallingTab::refreshUi() {
    bool halted = engine->isEmergencyHalt();
    if (halted != lastHaltState) {
        lastHaltState = halted;
        emergencyBanner->setVisible(halted);
        signalHeroCard->setAlertMode(halted);

        logTable->insertRow(0);
        logTable->setItem(0, 0, new QTableWidgetItem("SIGNAL"));
        logTable->setItem(0, 1, new QTableWidgetItem("All Junction Blocks"));
        logTable->setItem(0, 2, new QTableWidgetItem("SIGUSR1"));
        auto *statusCell = new QTableWidgetItem(halted ? "● ALL-RED HALT" : "● SIGNALS OPEN");
        statusCell->setForeground(halted ? QColor("#DC2626") : QColor("#145331"));
        QFont f = statusCell->font();
        f.setBold(true);
        statusCell->setFont(f);
        logTable->setItem(0, 3, statusCell);
        logTable->setItem(0, 4, new QTableWidgetItem(halted ? "Manual Override" : "SJF Resumed"));

        if (halted) {
            signalTitleLabel->setStyleSheet("color: #FECACA; font-size: 12px; font-weight: 700;");
            signalLampLabel->setText("RED • ALL-RED HALT");
            signalSubLabel->setText("SIGUSR1 Active • Trains held in queue");
            signalSubLabel->setStyleSheet("color: #FEE2E2; font-size: 11px;");
            signalBubble->setSymbol("!");
            signalBubble->setColors(QColor("#FFFFFF"), QColor("#FEE2E2"), QColor("#DC2626"));
            emergencyBtn->setVariant(PillActionButton::PrimaryGreen);
            emergencyBtn->setIconText("✓");
            emergencyBtn->setLabelText("Resume Green Signals (SIGUSR1)");
        } else {
            signalTitleLabel->setStyleSheet("color: #D1FAE5; font-size: 12px; font-weight: 600;");
            signalLampLabel->setText("GREEN • OPEN");
            signalSubLabel->setText("Track block clear • SJF active");
            signalSubLabel->setStyleSheet("color: #A7F3D0; font-size: 11px;");
            signalBubble->setSymbol("✓");
            signalBubble->setColors(QColor("#FFFFFF"), QColor("#E6F2EC"), QColor("#145331"));
            emergencyBtn->setVariant(PillActionButton::DangerRed);
            emergencyBtn->setIconText("!");
            emergencyBtn->setLabelText("Emergency All-Red (SIGUSR1)");
        }
    }

    int qNow = engine->getQueueSize();
    int clearedNow = engine->getClearedCount();
    int healthy = engine->getHealthyPlatformCount();

    if (qNow > lastQueueTarget) {
        queueFlashAlpha = 1.0;
        kpiAnimTimer->start();
    } else if (qNow != lastQueueTarget) {
        kpiAnimTimer->start();
    }
    lastQueueTarget = qNow;
    clearedCountLabel->setText(QString::number(clearedNow));

    healthyPlatsLabel->setText(QString("%1 / 4 Online").arg(healthy));
    if (healthy < 4) {
        healthyPlatsLabel->setStyleSheet("color: #D97706; font-size: 22px; font-weight: 800;");
        healthyPlatsSubLabel->setText(QString("%1 platform fault • Auto-rerouting").arg(4 - healthy));
    } else {
        healthyPlatsLabel->setStyleSheet("color: #145331; font-size: 22px; font-weight: 800;");
        healthyPlatsSubLabel->setText("Full 4-platform capacity active");
    }

    std::vector<TrainPacket> qSnap = engine->getQueueSnapshot();
    trackCanvas->syncState(halted, qNow, healthy, qSnap, platformOfflineMask);

    if (telemetryClock.elapsed() >= 600) {
        double dt = std::max(0.1, telemetryClock.restart() / 1000.0);
        int deltaCleared = std::max(0, clearedNow - prevSampleCleared);
        prevSampleCleared = clearedNow;
        double instantRate = static_cast<double>(deltaCleared) / dt;
        smoothedThroughput = 0.62 * smoothedThroughput + 0.38 * instantRate;
        liveChart->pushSample(static_cast<double>(qNow), smoothedThroughput);
    }

    auto entries = engine->fetchRecentLogs();
    for (const auto &e : entries) {
        trackCanvas->onTrainCleared(e.train_id, e.route, e.priority, e.is_express);

        logTable->insertRow(0);
        auto *idItem = new QTableWidgetItem(QString("TR-%1").arg(e.train_id));
        auto *routeItem = new QTableWidgetItem(e.route);
        auto *prioItem = new QTableWidgetItem(QString("P%1").arg(e.priority));
        auto *sigItem = new QTableWidgetItem("● " + e.signal_state);
        auto *algoItem = new QTableWidgetItem(e.algo_used);

        QFont f = sigItem->font();
        f.setBold(true);
        sigItem->setFont(f);
        sigItem->setForeground(QColor("#165B33"));

        if (e.is_express) {
            QColor rowTint("#E6F2EC");
            QColor darkGreen("#145331");
            QTableWidgetItem *cells[5] = {idItem, routeItem, prioItem, sigItem, algoItem};
            for (int c = 0; c < 5; ++c) {
                cells[c]->setBackground(rowTint);
                cells[c]->setForeground(darkGreen);
                cells[c]->setFont(f);
            }
        }

        logTable->setItem(0, 0, idItem);
        logTable->setItem(0, 1, routeItem);
        logTable->setItem(0, 2, prioItem);
        logTable->setItem(0, 3, sigItem);
        logTable->setItem(0, 4, algoItem);

        if (logTable->rowCount() > 40) logTable->removeRow(40);
    }
    if (!activeFilter.isEmpty()) filterRows(activeFilter);
}

void SignallingTab::onEmergencyClicked() {
    engine->toggleEmergencyHalt();
}

void SignallingTab::onInjectExpressClicked() {
    engine->enqueueManualTrain(++manualTrainSeq, "Express Train", 10, 1);
}

void SignallingTab::onBenchmarkClicked() {
    SchedBenchmarkResult res = engine->runSchedulingBenchmark();
    benchmarkLoaded = true;
    chartStack->setCurrentIndex(1);
    updateToggleStyles(false);
    chart->setBars({
        {"SJF Wait", res.sjf_avg_wait, QColor("#145331"), false, "Shortest dwell cleared first — 43% faster than RR"},
        {"RR Wait", res.rr_avg_wait, QColor("#9CA3AF"), true, "2.0s time-quantum rotation delays short express trains"},
        {"SJF TAT", res.sjf_turnaround, QColor("#529E74"), false, "Total arrival-to-clearance time under SJF"},
        {"RR TAT", res.rr_turnaround, QColor("#9CA3AF"), true, "Total arrival-to-clearance time under Round Robin"}
    });
}
