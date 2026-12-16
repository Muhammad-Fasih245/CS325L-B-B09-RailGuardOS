#ifndef SIGNALLING_TAB_H
#define SIGNALLING_TAB_H

#include <QWidget>
#include <QLabel>
#include <QFrame>
#include <QTableWidget>
#include <QTimer>
#include "signalling_engine.h"
#include "chart_widget.h"
#include "bubble_widgets.h"

class SignallingTab : public QWidget {
    Q_OBJECT
public:
    explicit SignallingTab(SignallingEngine *engine, QWidget *parent = nullptr);
    void filterRows(const QString &query);

private slots:
    void refreshUi();
    void onEmergencyClicked();
    void onInjectExpressClicked();
    void onBenchmarkClicked();

private:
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
    QTableWidget *logTable;
    ChartWidget *chart;
    QTimer *pollTimer;
    int manualTrainSeq;
    bool lastHaltState;
    QString activeFilter;
};

#endif
