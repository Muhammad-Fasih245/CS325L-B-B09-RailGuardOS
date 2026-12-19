#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QStackedWidget>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QSocketNotifier>
#include <QTimer>
#include <csignal>
#include <unistd.h>

#include "theme.h"
#include "rail_ipc.h"
#include "bubble_widgets.h"
#include "signalling_engine.h"
#include "signalling_tab.h"
#include "platforms_engine.h"
#include "platforms_tab.h"
#include "timetable_engine.h"
#include "timetable_tab.h"

static int sigint_pipe[2];

static void globalSigintHandler(int sig) {
    (void)sig;
    char byte = 1;
    write(sigint_pipe[1], &byte, 1);
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setStyleSheet(getAppStyleSheet());

    signal(SIGPIPE, SIG_IGN);

    pipe(sigint_pipe);
    struct sigaction sa;
    sa.sa_handler = globalSigintHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, nullptr);

    SignallingEngine signallingEngine;
    PlatformsEngine platformsEngine;
    TimetableEngine timetableEngine;

    signallingEngine.start();
    platformsEngine.start();
    timetableEngine.start();

    QMainWindow window;
    window.setWindowTitle("RailGuard-OS — Railway Network Controller (CS-325L Project B9)");
    window.resize(1340, 820);

    auto *rootWidget = new QWidget();
    rootWidget->setObjectName("AppCanvas");
    auto *rootLayout = new QHBoxLayout(rootWidget);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto *sidebar = new QWidget();
    sidebar->setObjectName("Sidebar");
    sidebar->setFixedWidth(250);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(16, 14, 16, 14);
    sideLayout->setSpacing(8);

    auto *brandRow = new QHBoxLayout();
    auto *logoBubble = new BubbleIconButton("RG", QColor("#145331"), QColor("#1E6F43"), QColor("#FFFFFF"), 36);
    auto *brandTitle = new QLabel("RailGuard");
    brandTitle->setStyleSheet("font-size: 19px; font-weight: 800; color: #111827;");
    brandRow->addWidget(logoBubble);
    brandRow->addSpacing(8);
    brandRow->addWidget(brandTitle);
    brandRow->addStretch();
    sideLayout->addLayout(brandRow);
    sideLayout->addSpacing(6);

    auto *menuLabel = new QLabel("MODULES");
    menuLabel->setObjectName("SectionHeader");
    sideLayout->addWidget(menuLabel);

    auto *navSigBtn = new PillActionButton("1", "Signalling", PillActionButton::PrimaryGreen);
    auto *navPlatBtn = new PillActionButton("2", "Station Platforms", PillActionButton::OutlineWhite);
    auto *navTimeBtn = new PillActionButton("3", "Timetable Planner", PillActionButton::OutlineWhite);

    sideLayout->addWidget(navSigBtn);
    sideLayout->addWidget(navPlatBtn);
    sideLayout->addWidget(navTimeBtn);

    sideLayout->addSpacing(6);
    auto *genLabel = new QLabel("QUICK OS ACTIONS");
    genLabel->setObjectName("SectionHeader");
    sideLayout->addWidget(genLabel);

    auto *sideVipBtn = new PillActionButton("+", "Dispatch Express", PillActionButton::OutlineWhite);
    auto *sideHaltBtn = new PillActionButton("!", "Toggle Red Halt", PillActionButton::OutlineWhite);
    sideLayout->addWidget(sideVipBtn);
    sideLayout->addWidget(sideHaltBtn);

    sideLayout->addStretch();

    // Bottom Forest-Green Card: Platform Outage & Auto-Rerouting Extra Feature
    auto *outageCard = new HoverCard(true);
    auto *oCardLay = new QVBoxLayout(outageCard);
    oCardLay->setContentsMargins(14, 12, 14, 12);
    oCardLay->setSpacing(6);
    auto *oCardTitle = new QLabel("Platform Outage &\nAuto-Rerouting");
    oCardTitle->setStyleSheet("color: #FFFFFF; font-size: 15px; font-weight: 700;");
    auto *oCardSub = new QLabel("4 / 4 Platforms Healthy");
    oCardSub->setStyleSheet("color: #A7F3D0; font-size: 11px;");
    auto *toggleFaultBtn = new PillActionButton("⇄", "Toggle P2 Fault", PillActionButton::OutlineWhite);
    oCardLay->addWidget(oCardTitle);
    oCardLay->addWidget(oCardSub);
    oCardLay->addSpacing(4);
    oCardLay->addWidget(toggleFaultBtn);
    sideLayout->addWidget(outageCard);

    rootLayout->addWidget(sidebar);

    auto *rightArea = new QWidget();
    auto *rightLayout = new QVBoxLayout(rightArea);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);

    auto *topBar = new QWidget();
    topBar->setObjectName("TopBar");
    topBar->setFixedHeight(74);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(24, 12, 24, 12);
    topLayout->setSpacing(12);

    auto *searchInput = new QLineEdit();
    searchInput->setObjectName("SearchPill");
    searchInput->setPlaceholderText("🔍  Filter trains, routes, or platform records...");
    searchInput->setFixedWidth(340);
    topLayout->addWidget(searchInput);

    topLayout->addStretch();

    auto *healthBadge = new QLabel("● 4 / 4 PLATFORMS ONLINE");
    healthBadge->setStyleSheet(
        "background-color: #E6F2EC; color: #145331; border-radius: 14px;"
        "padding: 7px 14px; font-weight: 800; font-size: 11px;");

    auto *emergencyBubble = new BubbleIconButton("!", QColor("#FFFFFF"), QColor("#FEE2E2"), QColor("#DC2626"), 38);
    emergencyBubble->setToolTip("Toggle Emergency All-Red Signal (SIGUSR1)");

    auto *faultBubble = new BubbleIconButton("⇄", QColor("#FFFFFF"), QColor("#FEF3C7"), QColor("#D97706"), 38);
    faultBubble->setToolTip("Simulate / Restore Platform 2 Track Outage");

    auto *groupBadge = new BubbleIconButton("B9", QColor("#FDE8E8"), QColor("#FBD5D5"), QColor("#9B1C1C"), 38);

    auto *teamInfoBox = new QVBoxLayout();
    teamInfoBox->setSpacing(1);
    auto *teamTitle = new QLabel("Group B9 • CS-325L");
    teamTitle->setStyleSheet("font-weight: 700; font-size: 12px; color: #111827;");
    auto *teamSub = new QLabel("3 Modules • POSIX + Qt6");
    teamSub->setStyleSheet("font-size: 11px; color: #6B7280;");
    teamInfoBox->addWidget(teamTitle);
    teamInfoBox->addWidget(teamSub);

    topLayout->addWidget(healthBadge);
    topLayout->addSpacing(4);
    topLayout->addWidget(emergencyBubble);
    topLayout->addWidget(faultBubble);
    topLayout->addSpacing(4);
    topLayout->addWidget(groupBadge);
    topLayout->addLayout(teamInfoBox);

    rightLayout->addWidget(topBar);

    auto wrapScrollable = [](QWidget *page) {
        page->setObjectName("AppCanvas");
        auto *scroll = new QScrollArea();
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scroll->setStyleSheet("QScrollArea { background-color: #F3F6F4; border: none; }");
        scroll->setWidget(page);
        return scroll;
    };

    auto *stack = new QStackedWidget();
    auto *tab1 = new SignallingTab(&signallingEngine);
    auto *tab2 = new PlatformsTab(&platformsEngine);
    auto *tab3 = new TimetableTab(&timetableEngine);
    stack->addWidget(wrapScrollable(tab1));
    stack->addWidget(wrapScrollable(tab2));
    stack->addWidget(wrapScrollable(tab3));
    rightLayout->addWidget(stack, 1);

    rootLayout->addWidget(rightArea, 1);
    window.setCentralWidget(rootWidget);

    auto selectPage = [&](int idx) {
        stack->setCurrentIndex(idx);
        navSigBtn->setVariant(idx == 0 ? PillActionButton::PrimaryGreen : PillActionButton::OutlineWhite);
        navPlatBtn->setVariant(idx == 1 ? PillActionButton::PrimaryGreen : PillActionButton::OutlineWhite);
        navTimeBtn->setVariant(idx == 2 ? PillActionButton::PrimaryGreen : PillActionButton::OutlineWhite);
    };

    QObject::connect(navSigBtn, &QPushButton::clicked, [&]() { selectPage(0); });
    QObject::connect(navPlatBtn, &QPushButton::clicked, [&]() { selectPage(1); });
    QObject::connect(navTimeBtn, &QPushButton::clicked, [&]() { selectPage(2); });

    QObject::connect(searchInput, &QLineEdit::textChanged, [&](const QString &txt) {
        tab1->filterRows(txt);
        tab3->filterRows(txt);
    });

    QObject::connect(sideVipBtn, &QPushButton::clicked, [&]() {
        static int vipId = 950;
        selectPage(0);
        signallingEngine.enqueueManualTrain(++vipId, "Express Train", 10, 1);
    });
    QObject::connect(sideHaltBtn, &QPushButton::clicked, [&]() {
        signallingEngine.toggleEmergencyHalt();
    });
    QObject::connect(emergencyBubble, &QPushButton::clicked, [&]() {
        signallingEngine.toggleEmergencyHalt();
    });
    QObject::connect(toggleFaultBtn, &QPushButton::clicked, [&]() {
        platformsEngine.togglePlatformOutage(1);
        selectPage(1);
    });
    QObject::connect(faultBubble, &QPushButton::clicked, [&]() {
        platformsEngine.togglePlatformOutage(1);
    });

    auto *globalSyncTimer = new QTimer(&window);
    QObject::connect(globalSyncTimer, &QTimer::timeout, [&]() {
        static bool prevHalted = false;
        bool halted = signallingEngine.isEmergencyHalt();
        if (halted != prevHalted) {
            prevHalted = halted;
            if (halted) {
                sideHaltBtn->setVariant(PillActionButton::DangerRed);
                sideHaltBtn->setIconText("✓");
                sideHaltBtn->setLabelText("Resume Signals");
                emergencyBubble->setSymbol("✓");
                emergencyBubble->setColors(QColor("#DC2626"), QColor("#B91C1C"), QColor("#FFFFFF"));
            } else {
                sideHaltBtn->setVariant(PillActionButton::OutlineWhite);
                sideHaltBtn->setIconText("!");
                sideHaltBtn->setLabelText("Toggle Red Halt");
                emergencyBubble->setSymbol("!");
                emergencyBubble->setColors(QColor("#FFFFFF"), QColor("#FEE2E2"), QColor("#DC2626"));
            }
        }

        int healthy = platformsEngine.getHealthyPlatformCount();
        signallingEngine.setHealthyPlatformCount(healthy);
        auto platSnap = platformsEngine.getPlatformSnapshot();
        int offlineMask = 0;
        for (const auto &slot : platSnap) {
            if (slot.offline && slot.platform_id >= 1 && slot.platform_id <= 4) {
                offlineMask |= (1 << (slot.platform_id - 1));
            }
        }
        tab1->setPlatformOfflineMask(offlineMask);
        if (healthy < 4) {
            healthBadge->setText(QString("● %1 / 4 HEALTHY • AUTO-REROUTING").arg(healthy));
            healthBadge->setStyleSheet(
                "background-color: #FEF3C7; color: #B45309; border-radius: 14px;"
                "padding: 7px 14px; font-weight: 800; font-size: 11px;");
            oCardSub->setText(QString("%1 / 4 Online • Rerouting Active").arg(healthy));
        } else {
            healthBadge->setText("● 4 / 4 PLATFORMS ONLINE");
            healthBadge->setStyleSheet(
                "background-color: #E6F2EC; color: #145331; border-radius: 14px;"
                "padding: 7px 14px; font-weight: 800; font-size: 11px;");
            oCardSub->setText("4 / 4 Platforms Healthy");
        }
    });
    globalSyncTimer->start(120);

    auto *sigNotifier = new QSocketNotifier(sigint_pipe[0], QSocketNotifier::Read);
    QObject::connect(sigNotifier, &QSocketNotifier::activated, [&]() {
        app.quit();
    });

    QObject::connect(&app, &QApplication::aboutToQuit, [&]() {
        timetableEngine.stop();
        platformsEngine.stop();
        signallingEngine.stop();
        close(sigint_pipe[0]);
        close(sigint_pipe[1]);
    });

    window.show();
    return app.exec();
}
