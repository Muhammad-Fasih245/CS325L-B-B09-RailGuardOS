#ifndef SIGNALLING_TAB_H
#define SIGNALLING_TAB_H

#include <QWidget>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTimer>
#include <QElapsedTimer>
#include "signalling_engine.h"
#include "chart_widget.h"
#include "track_canvas.h"
#include "bubble_widgets.h"

class SignallingTab : public QWidget {
    Q_OBJECT
public:
    explicit SignallingTab(SignallingEngine *engine, QWidget *parent = nullptr);
    void filterRows(const QString &query);
    void setPlatformOfflineMask(int mask);

private slots:
    void refreshUi();
    void stepKpiAnimation();
    void onEmergencyClicked();
    void onInjectExpressClicked();
    void onBenchmarkClicked();
    void showLiveChartMode();
    void showBenchmarkChartMode();

private:
    void updateToggleStyles(bool liveActive);

    SignallingEngine *engine;
    QFrame *emergencyBanner;
    HoverCard *signalHeroCard;
    BubbleIconButton *signalBubble;
    QLabel *signalTitleLabel;
    QLabel *signalLampLabel;
    QLabel *signalSubLabel;

    QLabel *queueCountLabel;
    QLabel *clearedCountLabel;
    QLabel *healthyPlatsLabel;
    QLabel *healthyPlatsSubLabel;
    PillActionButton *emergencyBtn;

    TrackCanvas *trackCanvas;
    QTableWidget *logTable;

    QPushButton *liveToggleBtn;
    QPushButton *benchToggleBtn;
    QStackedWidget *chartStack;
    LiveChartWidget *liveChart;
    ChartWidget *chart;

    QTimer *pollTimer;
    QTimer *kpiAnimTimer;
    QElapsedTimer telemetryClock;

    int manualTrainSeq;
    bool lastHaltState;
    int platformOfflineMask;
    int lastQueueTarget;
    double displayedQueueVal;
    double queueFlashAlpha;
    int prevSampleCleared;
    double smoothedThroughput;
    bool benchmarkLoaded;
    QString activeFilter;
};

#endif
