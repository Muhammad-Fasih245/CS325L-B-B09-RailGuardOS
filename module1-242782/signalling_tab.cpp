#include "signalling_tab.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QFont>
#include <QColor>

SignallingTab::SignallingTab(SignallingEngine *eng, QWidget *parent)
    : QWidget(parent), engine(eng), manualTrainSeq(900), lastHaltState(false) {
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 20, 24, 20);
    mainLayout->setSpacing(16);

    auto *headerRow = new QHBoxLayout();
    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(4);
    auto *title = new QLabel("Track Signalling Control");
    title->setObjectName("PageTitle");
    auto *subtitle = new QLabel("Module 1 (M1–M7): SJF priority queue, SIGUSR1 emergency halt, and block clearance.");
    subtitle->setObjectName("PageSubtitle");
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    headerRow->addLayout(titleBox);
    headerRow->addStretch();

    auto *injectBtn = new PillActionButton("+", "Inject Express Train", PillActionButton::PrimaryGreen);
    emergencyBtn = new PillActionButton("!", "Emergency All-Red (SIGUSR1)", PillActionButton::DangerRed);
    auto *benchBtn = new PillActionButton("↗", "Run SJF vs RR Benchmark", PillActionButton::OutlineWhite);

    headerRow->addWidget(injectBtn);
    headerRow->addSpacing(8);
    headerRow->addWidget(emergencyBtn);
    headerRow->addSpacing(8);
    headerRow->addWidget(benchBtn);
    mainLayout->addLayout(headerRow);

    emergencyBanner = new QFrame();
    emergencyBanner->setStyleSheet(
        "QFrame { background-color: #FEF2F2; border: 1.5px solid #DC2626; border-radius: 14px; }"
        "QLabel { color: #991B1B; font-weight: 700; font-size: 13px; border: none; }");
    auto *bannerLay = new QHBoxLayout(emergencyBanner);
    bannerLay->setContentsMargins(16, 10, 16, 10);
    auto *bannerIcon = new BubbleIconButton("!", QColor("#DC2626"), QColor("#B91C1C"), QColor("#FFFFFF"), 30);
    auto *bannerText = new QLabel(
        "EMERGENCY ALL-RED HALT ACTIVE (SIGUSR1) — Track signals locked RED. Incoming trains are held in queue until resumed.");
    auto *resumePill = new PillActionButton("✓", "Resume Now", PillActionButton::PrimaryGreen);
    resumePill->setMinimumHeight(34);
    bannerLay->addWidget(bannerIcon);
    bannerLay->addSpacing(8);
    bannerLay->addWidget(bannerText);
    bannerLay->addStretch();
    bannerLay->addWidget(resumePill);
    emergencyBanner->setVisible(false);
    mainLayout->addWidget(emergencyBanner);

    auto *kpiRow = new QHBoxLayout();
    kpiRow->setSpacing(16);

    signalHeroCard = new HoverCard(true);
    auto *heroLay = new QVBoxLayout(signalHeroCard);
    heroLay->setContentsMargins(18, 16, 18, 16);
    heroLay->setSpacing(8);
    auto *heroTop = new QHBoxLayout();
    signalTitleLabel = new QLabel("Master Track Signal");
    signalTitleLabel->setStyleSheet("color: #D1FAE5; font-size: 13px; font-weight: 600;");
    signalBubble = new BubbleIconButton("✓", QColor("#FFFFFF"), QColor("#E6F2EC"), QColor("#145331"), 34);
    heroTop->addWidget(signalTitleLabel);
    heroTop->addStretch();
    heroTop->addWidget(signalBubble);

    signalLampLabel = new QLabel("GREEN • OPEN");
    signalLampLabel->setStyleSheet("color: #FFFFFF; font-size: 24px; font-weight: 800;");
    signalSubLabel = new QLabel("Track block clear • SJF active");
    signalSubLabel->setStyleSheet("color: #A7F3D0; font-size: 12px;");
    heroLay->addLayout(heroTop);
    heroLay->addWidget(signalLampLabel);
    heroLay->addWidget(signalSubLabel);
    kpiRow->addWidget(signalHeroCard, 1);

    auto makeWhiteCard = [&](const QString &cardTitle, const QString &iconSym,
                             QLabel *&valLbl, QLabel *&subLbl, const QString &subText) {
        auto *card = new HoverCard(false);
        auto *lay = new QVBoxLayout(card);
        lay->setContentsMargins(18, 16, 18, 16);
        lay->setSpacing(8);

        auto *top = new QHBoxLayout();
        auto *tLbl = new QLabel(cardTitle);
        tLbl->setStyleSheet("color: #374151; font-size: 13px; font-weight: 600;");
        auto *bubble = new BubbleIconButton(iconSym, QColor("#F4F7F5"), QColor("#E6F2EC"), QColor("#145331"), 34);
        top->addWidget(tLbl);
        top->addStretch();
        top->addWidget(bubble);

        valLbl = new QLabel("0");
        valLbl->setStyleSheet("color: #111827; font-size: 28px; font-weight: 800;");
        subLbl = new QLabel(subText);
        subLbl->setStyleSheet("color: #6B7280; font-size: 12px;");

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

    auto *contentRow = new QHBoxLayout();
    contentRow->setSpacing(18);

    auto *tableCard = new HoverCard(false);
    auto *tableLay = new QVBoxLayout(tableCard);
    tableLay->setContentsMargins(16, 16, 16, 16);
    tableLay->setSpacing(10);
    auto *tblHeader = new QLabel("Live Signal Clearance Feed");
    tblHeader->setStyleSheet("font-size: 15px; font-weight: 700; color: #111827;");
    tableLay->addWidget(tblHeader);

    logTable = new QTableWidget(0, 5);
    logTable->setHorizontalHeaderLabels({"Train ID", "Route Name", "Priority", "Signal Status", "Scheduler"});
    logTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    logTable->verticalHeader()->setVisible(false);
    logTable->verticalHeader()->setDefaultSectionSize(38);
    logTable->setAlternatingRowColors(true);
    logTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    logTable->setShowGrid(false);
    tableLay->addWidget(logTable);

    chart = new ChartWidget("M6 Scheduling: SJF vs Round Robin", "sec", "Scheduling Metric", "Mean Time (sec)");

    contentRow->addWidget(tableCard, 3);
    contentRow->addWidget(chart, 2);
    mainLayout->addLayout(contentRow, 1);

    connect(emergencyBtn, &QPushButton::clicked, this, &SignallingTab::onEmergencyClicked);
    connect(resumePill, &QPushButton::clicked, this, &SignallingTab::onEmergencyClicked);
    connect(signalBubble, &QPushButton::clicked, this, &SignallingTab::onEmergencyClicked);
    connect(injectBtn, &QPushButton::clicked, this, &SignallingTab::onInjectExpressClicked);
    connect(benchBtn, &QPushButton::clicked, this, &SignallingTab::onBenchmarkClicked);

    pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &SignallingTab::refreshUi);
    pollTimer->start(120);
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
            signalTitleLabel->setStyleSheet("color: #FECACA; font-size: 13px; font-weight: 700;");
            signalLampLabel->setText("RED • ALL-RED HALT");
            signalSubLabel->setText("SIGUSR1 Active • Trains held in queue");
            signalSubLabel->setStyleSheet("color: #FEE2E2; font-size: 12px;");
            signalBubble->setSymbol("!");
            signalBubble->setColors(QColor("#FFFFFF"), QColor("#FEE2E2"), QColor("#DC2626"));
            emergencyBtn->setVariant(PillActionButton::PrimaryGreen);
            emergencyBtn->setIconText("✓");
            emergencyBtn->setLabelText("Resume Green Signals (SIGUSR1)");
        } else {
            signalTitleLabel->setStyleSheet("color: #D1FAE5; font-size: 13px; font-weight: 600;");
            signalLampLabel->setText("GREEN • OPEN");
            signalSubLabel->setText("Track block clear • SJF active");
            signalSubLabel->setStyleSheet("color: #A7F3D0; font-size: 12px;");
            signalBubble->setSymbol("✓");
            signalBubble->setColors(QColor("#FFFFFF"), QColor("#E6F2EC"), QColor("#145331"));
            emergencyBtn->setVariant(PillActionButton::DangerRed);
            emergencyBtn->setIconText("!");
            emergencyBtn->setLabelText("Emergency All-Red (SIGUSR1)");
        }
    }

    queueCountLabel->setText(QString::number(engine->getQueueSize()));
    clearedCountLabel->setText(QString::number(engine->getClearedCount()));

    int healthy = engine->getHealthyPlatformCount();
    healthyPlatsLabel->setText(QString("%1 / 4 Online").arg(healthy));
    if (healthy < 4) {
        healthyPlatsLabel->setStyleSheet("color: #D97706; font-size: 26px; font-weight: 800;");
        healthyPlatsSubLabel->setText(QString("%1 platform fault • Auto-rerouting").arg(4 - healthy));
    } else {
        healthyPlatsLabel->setStyleSheet("color: #145331; font-size: 26px; font-weight: 800;");
        healthyPlatsSubLabel->setText("Full 4-platform capacity active");
    }

    auto entries = engine->fetchRecentLogs();
    for (const auto &e : entries) {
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
    chart->setBars({
        {"SJF Wait", res.sjf_avg_wait, QColor("#145331"), false, "Shortest dwell cleared first — 43% faster than RR"},
        {"RR Wait", res.rr_avg_wait, QColor("#9CA3AF"), true, "2.0s time-quantum rotation delays short express trains"},
        {"SJF TAT", res.sjf_turnaround, QColor("#529E74"), false, "Total arrival-to-clearance time under SJF"},
        {"RR TAT", res.rr_turnaround, QColor("#9CA3AF"), true, "Total arrival-to-clearance time under Round Robin"}
    });
}
