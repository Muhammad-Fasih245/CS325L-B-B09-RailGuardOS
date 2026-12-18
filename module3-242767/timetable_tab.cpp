#include "timetable_tab.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>

TimetableTab::TimetableTab(TimetableEngine *eng, QWidget *parent)
    : QWidget(parent), engine(eng) {
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(24, 20, 24, 20);
    mainLayout->setSpacing(16);

    auto *headerRow = new QHBoxLayout();
    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(4);
    auto *title = new QLabel("Timetable Planner & Route Cache");
    title->setObjectName("PageTitle");
    auto *subtitle = new QLabel("Module 3 (M1–M7): Full-duplex schedule generator, SIGALRM telemetry, and LRU route cache.");
    subtitle->setObjectName("PageSubtitle");
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    headerRow->addLayout(titleBox);
    headerRow->addStretch();

    auto *benchBtn = new PillActionButton("↗", "Run LRU vs Clock Benchmark", PillActionButton::PrimaryGreen);
    headerRow->addWidget(benchBtn);
    mainLayout->addLayout(headerRow);

    auto *kpiRow = new QHBoxLayout();
    kpiRow->setSpacing(16);

    auto *heroCard = new HoverCard(true);
    auto *hLay = new QVBoxLayout(heroCard);
    hLay->setContentsMargins(18, 14, 18, 14);
    hLay->setSpacing(6);
    auto *hTop = new QHBoxLayout();
    auto *hTitle = new QLabel("Route Cache Hits (LRU)");
    hTitle->setStyleSheet("color: #D1FAE5; font-size: 13px; font-weight: 600;");
    auto *hBubble = new BubbleIconButton("⚡", QColor("#FFFFFF"), QColor("#E6F2EC"), QColor("#145331"), 34);
    hTop->addWidget(hTitle);
    hTop->addStretch();
    hTop->addWidget(hBubble);
    hitsLabel = new QLabel("0");
    hitsLabel->setStyleSheet("color: #FFFFFF; font-size: 26px; font-weight: 800;");
    auto *hSub = new QLabel("Fast in-memory timetable lookups");
    hSub->setStyleSheet("color: #A7F3D0; font-size: 12px;");
    hLay->addLayout(hTop);
    hLay->addWidget(hitsLabel);
    hLay->addWidget(hSub);
    kpiRow->addWidget(heroCard, 1);

    auto makeWhiteCard = [&](const QString &cardTitle, const QString &sym, QLabel *&valLbl, const QString &sub) {
        auto *card = new HoverCard(false);
        auto *lay = new QVBoxLayout(card);
        lay->setContentsMargins(18, 14, 18, 14);
        lay->setSpacing(6);
        auto *top = new QHBoxLayout();
        auto *tLbl = new QLabel(cardTitle);
        tLbl->setStyleSheet("color: #374151; font-size: 13px; font-weight: 600;");
        auto *bub = new BubbleIconButton(sym, QColor("#F4F7F5"), QColor("#E6F2EC"), QColor("#145331"), 34);
        top->addWidget(tLbl);
        top->addStretch();
        top->addWidget(bub);
        valLbl = new QLabel("0");
        valLbl->setStyleSheet("color: #111827; font-size: 26px; font-weight: 800;");
        auto *sLbl = new QLabel(sub);
        sLbl->setStyleSheet("color: #6B7280; font-size: 12px;");
        lay->addLayout(top);
        lay->addWidget(valLbl);
        lay->addWidget(sLbl);
        kpiRow->addWidget(card, 1);
    };

    makeWhiteCard("Route Cache Misses", "↻", missesLabel, "Cold frame loads into 4-slot LRU");
    makeWhiteCard("SIGALRM Snapshot Ticks", "⏱", alarmLabel, "Periodic 4-sec telemetry pulse");
    mainLayout->addLayout(kpiRow);

    auto *intervalCard = new HoverCard(false);
    auto *intLay = new QHBoxLayout(intervalCard);
    intLay->setContentsMargins(18, 12, 18, 12);
    intLay->setSpacing(14);

    auto *intBubble = new BubbleIconButton("⇄", QColor("#E6F2EC"), QColor("#145331"), QColor("#145331"), 36);
    auto *intTitle = new QLabel("Train Dispatch Interval:");
    intTitle->setStyleSheet("font-weight: 700; color: #111827; font-size: 13px;");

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
        "padding: 5px 12px; font-weight: 800; min-width: 64px;");
    intervalValueLabel->setAlignment(Qt::AlignCenter);

    auto *rushBtn = new PillActionButton("⚡", "Rush Hour (0.5s)", PillActionButton::OutlineWhite);
    auto *normBtn = new PillActionButton("•", "Normal (1.8s)", PillActionButton::OutlineWhite);
    auto *slowBtn = new PillActionButton("⏳", "Off-Peak (4.0s)", PillActionButton::OutlineWhite);

    intLay->addWidget(intBubble);
    intLay->addWidget(intTitle);
    intLay->addWidget(intervalSlider, 1);
    intLay->addWidget(intervalValueLabel);
    intLay->addWidget(rushBtn);
    intLay->addWidget(normBtn);
    intLay->addWidget(slowBtn);
    mainLayout->addWidget(intervalCard);

    auto *bodyRow = new QHBoxLayout();
    bodyRow->setSpacing(18);

    auto *tableCard = new HoverCard(false);
    auto *tableLay = new QVBoxLayout(tableCard);
    tableLay->setContentsMargins(16, 16, 16, 16);
    tableLay->setSpacing(10);
    auto *tblHeader = new QLabel("Completed Departures & Cache Audit");
    tblHeader->setStyleSheet("font-size: 15px; font-weight: 700; color: #111827;");
    tableLay->addWidget(tblHeader);

    departureTable = new QTableWidget(0, 5);
    departureTable->setHorizontalHeaderLabels({"Train ID", "Route", "Assigned Platform", "Turnaround", "Cache Result"});
    departureTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    departureTable->verticalHeader()->setVisible(false);
    departureTable->verticalHeader()->setDefaultSectionSize(38);
    departureTable->setAlternatingRowColors(true);
    departureTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    departureTable->setShowGrid(false);
    tableLay->addWidget(departureTable);

    chart = new ChartWidget("M6 Route Cache: LRU vs Clock", "%", "Replacement Policy", "Hit Ratio (%)");

    bodyRow->addWidget(tableCard, 3);
    bodyRow->addWidget(chart, 2);
    mainLayout->addLayout(bodyRow, 1);

    connect(benchBtn, &QPushButton::clicked, this, &TimetableTab::onBenchmarkClicked);
    connect(intervalSlider, &QSlider::valueChanged, this, &TimetableTab::onIntervalSliderChanged);
    connect(rushBtn, &QPushButton::clicked, [&]() { intervalSlider->setValue(5); });
    connect(normBtn, &QPushButton::clicked, [&]() { intervalSlider->setValue(18); });
    connect(slowBtn, &QPushButton::clicked, [&]() { intervalSlider->setValue(40); });

    pollTimer = new QTimer(this);
    connect(pollTimer, &QTimer::timeout, this, &TimetableTab::refreshUi);
    pollTimer->start(150);
}

void TimetableTab::onIntervalSliderChanged(int tenthSeconds) {
    double secs = tenthSeconds / 10.0;
    intervalValueLabel->setText(QString("%1 sec").arg(secs, 0, 'f', 1));
    engine->setTrainIntervalMs(tenthSeconds * 100); //s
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
    hitsLabel->setText(QString::number(engine->getCacheHits()));
    missesLabel->setText(QString::number(engine->getCacheMisses()));
    alarmLabel->setText(QString::number(engine->getAlarmTicks()));

    auto rows = engine->fetchDepartures();
    for (const auto &r : rows) {
        departureTable->insertRow(0);
        departureTable->setItem(0, 0, new QTableWidgetItem(QString("TR-%1").arg(r.train_id)));
        departureTable->setItem(0, 1, new QTableWidgetItem(r.route));

        auto *platItem = new QTableWidgetItem(r.platform_text);
        if (r.rerouted) {
            platItem->setForeground(QColor("#B45309"));
            QFont pf = platItem->font();
            pf.setBold(true);
            platItem->setFont(pf);
        }
        departureTable->setItem(0, 2, platItem);

        departureTable->setItem(0, 3, new QTableWidgetItem(QString("%1 sec").arg(r.turnaround_sec)));
        auto *cItem = new QTableWidgetItem(r.cache_status);
        cItem->setForeground(r.cache_status.contains("HIT") ? QColor("#145331") : QColor("#D97706"));
        QFont f = cItem->font();
        f.setBold(true);
        cItem->setFont(f);
        departureTable->setItem(0, 4, cItem);
        if (departureTable->rowCount() > 40) departureTable->removeRow(40);
    }
    if (!activeFilter.isEmpty()) filterRows(activeFilter);
}

void TimetableTab::onBenchmarkClicked() {
    CacheBenchmarkResult res = engine->runCacheBenchmark();
    chart->setBars({
        {"LRU Hit %", res.lru_hit_rate, QColor("#145331"), false, "Evicts least-recently-used route — highest hit ratio"},
        {"Clock Hit %", res.clock_hit_rate, QColor("#9CA3AF"), true, "Circular 1-bit reference sweep — lower metadata cost"}
    });
}