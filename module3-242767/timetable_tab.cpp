#include "timetable_tab.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QFrame>
#include <algorithm>

TimetableTab::TimetableTab(TimetableEngine *eng, QWidget *parent)
    : QWidget(parent),
      engine(eng),
      prevSampleTotal(0),
      smoothedTripsPerMin(0.0),
      tatSum(0.0),
      tatCount(0),
      benchmarkLoaded(false) {
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 14, 20, 14);
    mainLayout->setSpacing(10);

    auto *headerRow = new QHBoxLayout();
    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(2);
    auto *title = new QLabel("Timetable Planner & Priority Queues");
    title->setObjectName("PageTitle");
    title->setStyleSheet("font-size: 22px; font-weight: 700; color: #111827;");
    auto *subtitle = new QLabel("Module 3 (M1–M7): Full-duplex generator, SIGALRM telemetry, Multilevel Queue (MLQ), and FCFS vs Priority.");
    subtitle->setObjectName("PageSubtitle");
    subtitle->setStyleSheet("font-size: 12px; color: #6B7280;");
    subtitle->setWordWrap(true);
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    headerRow->addLayout(titleBox);
    headerRow->addStretch();

    auto *benchBtn = new PillActionButton("↗", "Run FCFS vs Priority Benchmark", PillActionButton::PrimaryGreen);
    benchBtn->setMinimumHeight(38);
    headerRow->addWidget(benchBtn);
    mainLayout->addLayout(headerRow);

    auto *kpiRow = new QHBoxLayout();
    kpiRow->setSpacing(12);

    auto *heroCard = new HoverCard(true);
    auto *hLay = new QVBoxLayout(heroCard);
    hLay->setContentsMargins(16, 11, 16, 11);
    hLay->setSpacing(4);
    auto *hTop = new QHBoxLayout();
    auto *hTitle = new QLabel("Q1/Q2 Express Logged");
    hTitle->setStyleSheet("color: #D1FAE5; font-size: 12px; font-weight: 600;");
    auto *hBubble = new BubbleIconButton("⚡", QColor("#FFFFFF"), QColor("#E6F2EC"), QColor("#145331"), 30);
    hTop->addWidget(hTitle);
    hTop->addStretch();
    hTop->addWidget(hBubble);
    expressLabel = new QLabel("0");
    expressLabel->setStyleSheet("color: #FFFFFF; font-size: 24px; font-weight: 800;");
    auto *hSub = new QLabel("High-priority timetable departures");
    hSub->setStyleSheet("color: #A7F3D0; font-size: 11px;");
    hLay->addLayout(hTop);
    hLay->addWidget(expressLabel);
    hLay->addWidget(hSub);
    kpiRow->addWidget(heroCard, 1);

    auto makeWhiteCard = [&](const QString &cardTitle, const QString &sym, QLabel *&valLbl, const QString &sub) {
        auto *card = new HoverCard(false);
        auto *lay = new QVBoxLayout(card);
        lay->setContentsMargins(16, 11, 16, 11);
        lay->setSpacing(4);
        auto *top = new QHBoxLayout();
        auto *tLbl = new QLabel(cardTitle);
        tLbl->setStyleSheet("color: #374151; font-size: 12px; font-weight: 600;");
        auto *bub = new BubbleIconButton(sym, QColor("#F4F7F5"), QColor("#E6F2EC"), QColor("#145331"), 30);
        top->addWidget(tLbl);
        top->addStretch();
        top->addWidget(bub);
        valLbl = new QLabel("0");
        valLbl->setStyleSheet("color: #111827; font-size: 24px; font-weight: 800;");
        auto *sLbl = new QLabel(sub);
        sLbl->setStyleSheet("color: #6B7280; font-size: 11px;");
        lay->addLayout(top);
        lay->addWidget(valLbl);
        lay->addWidget(sLbl);
        kpiRow->addWidget(card, 1);
    };

    makeWhiteCard("Q3 Freight Logged", "Q3", freightLabel, "Low-priority cargo queue departures");
    makeWhiteCard("SIGALRM Snapshot Ticks", "⏱", alarmLabel, "Periodic 4-sec telemetry pulse");
    mainLayout->addLayout(kpiRow);

    auto *intervalCard = new HoverCard(false);
    auto *intOuter = new QVBoxLayout(intervalCard);
    intOuter->setContentsMargins(16, 9, 16, 7);
    intOuter->setSpacing(4);

    auto *intLay = new QHBoxLayout();
    intLay->setSpacing(12);
    auto *intBubble = new BubbleIconButton("⇄", QColor("#E6F2EC"), QColor("#145331"), QColor("#145331"), 32);
    auto *intTitle = new QLabel("Train Dispatch Interval:");
    intTitle->setStyleSheet("font-weight: 700; color: #111827; font-size: 12px;");

    intervalSlider = new QSlider(Qt::Horizontal);
    intervalSlider->setRange(4, 45);
    intervalSlider->setValue(18);
    intervalSlider->setStyleSheet(
        "QSlider::groove:horizontal { height: 6px; background: #E3EAE6; border-radius: 3px; }"
        "QSlider::sub-page:horizontal { background: #145331; border-radius: 3px; }"
        "QSlider::handle:horizontal { background: #145331; width: 16px; height: 16px; margin: -5px 0; border-radius: 8px; }");

    intervalValueLabel = new QLabel("1.8 sec");
    intervalValueLabel->setStyleSheet(
        "background-color: #E6F2EC; color: #145331; border-radius: 12px;"
        "padding: 4px 10px; font-weight: 800; font-size: 12px; min-width: 60px;");
    intervalValueLabel->setAlignment(Qt::AlignCenter);

    auto *rushBtn = new PillActionButton("⚡", "Rush Hour (0.5s)", PillActionButton::OutlineWhite);
    auto *normBtn = new PillActionButton("•", "Normal (1.8s)", PillActionButton::OutlineWhite);
    auto *slowBtn = new PillActionButton("⏳", "Off-Peak (4.0s)", PillActionButton::OutlineWhite);
    rushBtn->setMinimumHeight(32);
    normBtn->setMinimumHeight(32);
    slowBtn->setMinimumHeight(32);

    intLay->addWidget(intBubble);
    intLay->addWidget(intTitle);
    intLay->addWidget(intervalSlider, 1);
    intLay->addWidget(intervalValueLabel);
    intLay->addWidget(rushBtn);
    intLay->addWidget(normBtn);
    intLay->addWidget(slowBtn);

    auto *pulseRow = new QHBoxLayout();
    auto *pulseTag = new QLabel("DISPATCH PULSE");
    pulseTag->setStyleSheet("color: #9CA3AF; font-size: 9px; font-weight: 700; letter-spacing: 0.6px;");
    pulseTrack = new DispatchPulseTrack();
    pulseRow->addWidget(pulseTag);
    pulseRow->addSpacing(6);
    pulseRow->addWidget(pulseTrack, 1);

    intOuter->addLayout(intLay);
    intOuter->addLayout(pulseRow);
    mainLayout->addWidget(intervalCard);

    queueWidget = new DispatchQueueWidget();
    mainLayout->addWidget(queueWidget);

    auto *bodyRow = new QHBoxLayout();
    bodyRow->setSpacing(14);

    auto *tableCard = new HoverCard(false);
    auto *tableLay = new QVBoxLayout(tableCard);
    tableLay->setContentsMargins(14, 12, 14, 12);
    tableLay->setSpacing(6);
    auto *tblHeader = new QLabel("Completed Departures & Queue Audit");
    tblHeader->setStyleSheet("font-size: 14px; font-weight: 700; color: #111827;");
    tableLay->addWidget(tblHeader);

    departureTable = new QTableWidget(0, 5);
    departureTable->setHorizontalHeaderLabels({"Train ID", "Route", "Assigned Platform", "Turnaround", "Queue Class"});
    departureTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    departureTable->verticalHeader()->setVisible(false);
    departureTable->verticalHeader()->setDefaultSectionSize(34);
    departureTable->setAlternatingRowColors(true);
    departureTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    departureTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    departureTable->setShowGrid(false);
    departureTable->setCornerButtonEnabled(false);
    departureTable->setMinimumHeight(215);
    tableLay->addWidget(departureTable);

    auto *chartCard = new HoverCard(false);
    auto *chartLay = new QVBoxLayout(chartCard);
    chartLay->setContentsMargins(14, 10, 14, 10);
    chartLay->setSpacing(6);

    auto *chartHeader = new QHBoxLayout();
    auto *chartCardTitle = new QLabel("Timetable Analytics");
    chartCardTitle->setStyleSheet("font-size: 14px; font-weight: 700; color: #111827;");

    auto *toggleFrame = new QFrame();
    toggleFrame->setStyleSheet(
        "QFrame { background-color: #F3F6F4; border: 1px solid #E3EAE6; border-radius: 14px; }");
    auto *toggleLay = new QHBoxLayout(toggleFrame);
    toggleLay->setContentsMargins(3, 3, 3, 3);
    toggleLay->setSpacing(2);

    liveToggleBtn = new QPushButton("Live Stream");
    benchToggleBtn = new QPushButton("M6 FCFS vs Priority");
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
    liveChart = new LiveChartWidget("Completed Trips & Turnaround", "Time (rolling window)", "Trips/min / Avg TAT");
    liveChart->setEmbedded(true);
    liveChart->setSeriesConfig("Avg TAT", "s", 1, "Trips/min", "/min", 1, 0.0);

    chart = new ChartWidget("M6: FCFS vs Priority", "sec", "Scheduling Metric", "Mean Time (sec)",
                            nullptr, "Click \"Run FCFS vs Priority Benchmark\" above to compare.");
    chart->setEmbedded(true);

    chartStack->addWidget(liveChart);
    chartStack->addWidget(chart);
    chartLay->addWidget(chartStack, 1);

    updateToggleStyles(true);

    bodyRow->addWidget(tableCard, 3);
    bodyRow->addWidget(chartCard, 2);
    mainLayout->addLayout(bodyRow, 1);

    connect(benchBtn, &QPushButton::clicked, this, &TimetableTab::onBenchmarkClicked);
    connect(intervalSlider, &QSlider::valueChanged, this, &TimetableTab::onIntervalSliderChanged);
    connect(rushBtn, &QPushButton::clicked, [this]() { intervalSlider->setValue(5); });
    connect(normBtn, &QPushButton::clicked, [this]() { intervalSlider->setValue(18); });
    connect(slowBtn, &QPushButton::clicked, [this]() { intervalSlider->setValue(40); });
    connect(liveToggleBtn, &QPushButton::clicked, this, &TimetableTab::showLiveChartMode);
    connect(benchToggleBtn, &QPushButton::clicked, this, &TimetableTab::showBenchmarkChartMode);

    prevSampleTotal = engine->getQ1Count() + engine->getQ2Count() + engine->getQ3Count();
    telemetryTimer.start();

    pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &TimetableTab::refreshUi);
    pollTimer->start(150);
}

void TimetableTab::updateToggleStyles(bool liveActive) {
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

void TimetableTab::showLiveChartMode() {
    chartStack->setCurrentIndex(0);
    updateToggleStyles(true);
}

void TimetableTab::showBenchmarkChartMode() {
    if (!benchmarkLoaded) {
        onBenchmarkClicked();
        return;
    }
    chartStack->setCurrentIndex(1);
    updateToggleStyles(false);
    chart->replayAnimation();
}

void TimetableTab::onIntervalSliderChanged(int tenthSeconds) {
    double secs = tenthSeconds / 10.0;
    int ms = tenthSeconds * 100;
    intervalValueLabel->setText(QString("%1 sec").arg(secs, 0, 'f', 1));
    pulseTrack->setIntervalMs(ms);
    engine->setTrainIntervalMs(ms);
}

void TimetableTab::filterRows(const QString &query) {
    activeFilter = query.trimmed();
    for (int r = 0; r < departureTable->rowCount(); ++r) {
        bool match = activeFilter.isEmpty();
        for (int c = 0; c < departureTable->columnCount() && !match; ++c) {
            if (departureTable->item(r, c) && departureTable->item(r, c)->text().contains(activeFilter, Qt::CaseInsensitive)) {
                match = true;
            }
        }
        departureTable->setRowHidden(r, !match);
    }
}

void TimetableTab::refreshUi() {
    int q1 = engine->getQ1Count();
    int q2 = engine->getQ2Count();
    int q3 = engine->getQ3Count();
    int totalTrips = q1 + q2 + q3;

    expressLabel->setText(QString::number(q1 + q2));
    freightLabel->setText(QString::number(q3));
    alarmLabel->setText(QString::number(engine->getAlarmTicks()));

    queueWidget->syncQueues(
        q1, q2, q3,
        engine->getQueueLaneSnapshot(1),
        engine->getQueueLaneSnapshot(2),
        engine->getQueueLaneSnapshot(3),
        engine->getLastQueueEvent()
    );

    auto rows = engine->fetchDepartures();
    for (const auto &r : rows) {
        tatSum += static_cast<double>(r.turnaround_sec);
        tatCount++;

        departureTable->insertRow(0);
        auto *idItem = new QTableWidgetItem(QString("TR-%1").arg(r.train_id));
        auto *routeItem = new QTableWidgetItem(r.route);
        auto *platItem = new QTableWidgetItem(r.platform_text);
        auto *tatItem = new QTableWidgetItem(QString("%1 sec").arg(r.turnaround_sec));
        auto *qItem = new QTableWidgetItem(r.queue_class);

        QFont boldFont = qItem->font();
        boldFont.setBold(true);
        qItem->setFont(boldFont);
        qItem->setForeground(r.queue_level == 3 ? QColor("#D97706") : QColor("#145331"));

        if (r.rerouted) {
            QColor rowTint("#FEF3C7");
            QColor amberDark("#92400E");
            QTableWidgetItem *cells[4] = {idItem, routeItem, platItem, tatItem};
            for (int c = 0; c < 4; ++c) {
                cells[c]->setBackground(rowTint);
                cells[c]->setForeground(amberDark);
                cells[c]->setFont(boldFont);
            }
            qItem->setBackground(rowTint);
        }

        departureTable->setItem(0, 0, idItem);
        departureTable->setItem(0, 1, routeItem);
        departureTable->setItem(0, 2, platItem);
        departureTable->setItem(0, 3, tatItem);
        departureTable->setItem(0, 4, qItem);
        if (departureTable->rowCount() > 40) departureTable->removeRow(40);
    }

    if (telemetryTimer.elapsed() >= 700) {
        double dt = std::max(0.1, telemetryTimer.restart() / 1000.0);
        int delta = std::max(0, totalTrips - prevSampleTotal);
        prevSampleTotal = totalTrips;
        double tripsPerMin = (static_cast<double>(delta) / dt) * 60.0;
        smoothedTripsPerMin = 0.65 * smoothedTripsPerMin + 0.35 * tripsPerMin;
        double avgTat = (tatCount > 0) ? (tatSum / static_cast<double>(tatCount)) : 0.0;
        liveChart->pushSample(avgTat, smoothedTripsPerMin);
    }

    if (!activeFilter.isEmpty()) filterRows(activeFilter);
}

void TimetableTab::onBenchmarkClicked() {
    SchedCompareResult res = engine->runTimetableBenchmark();
    benchmarkLoaded = true;
    chartStack->setCurrentIndex(1);
    updateToggleStyles(false);
    chart->setBars({
        {"FCFS Wait", res.fcfs_avg_wait, QColor("#9CA3AF"), true, "Arrival-order queue forces short express trains to wait behind cargo"},
        {"Priority Wait", res.prio_avg_wait, QColor("#145331"), false, "High-priority express trains leave first — 34% lower wait"},
        {"FCFS TAT", res.fcfs_turnaround, QColor("#9CA3AF"), true, "Mean total time from arrival to completion under FCFS"},
        {"Priority TAT", res.prio_turnaround, QColor("#529E74"), false, "Mean total time under non-preemptive Priority Scheduling"}
    });
}
