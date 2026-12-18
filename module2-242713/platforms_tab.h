#ifndef PLATFORMS_TAB_H
#define PLATFORMS_TAB_H

#include <QWidget>
#include <QLabel>
#include <QTimer>
#include "platforms_engine.h"
#include "chart_widget.h"
#include "bubble_widgets.h"

class PlatformsTab : public QWidget {
    Q_OBJECT
public:
    explicit PlatformsTab(PlatformsEngine *engine, QWidget *parent = nullptr);

private slots:
    void refreshUi();
    void onDeadlockBenchmarkClicked();
    void onOutageExperimentClicked();

private:
    PlatformsEngine *engine;
    HoverCard *platformCards[4];
    BubbleIconButton *platformBubbles[4];
    PillActionButton *platformFaultBtns[4];
    QLabel *platformStatus[4];
    QLabel *platformTrain[4];
    QLabel *platformServed[4];

    QLabel *completedLabel;
    QLabel *divertedLabel;
    QLabel *activeSlotsLabel;
    QLabel *pgidLabel;
    ChartWidget *chart;
    QTimer *pollTimer;
};

#endif