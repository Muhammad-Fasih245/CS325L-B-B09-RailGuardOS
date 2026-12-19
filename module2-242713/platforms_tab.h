#ifndef PLATFORMS_TAB_H
#define PLATFORMS_TAB_H

#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QElapsedTimer>
#include "platforms_engine.h"
#include "chart_widget.h"
#include "platform_bay_widget.h"
#include "bubble_widgets.h"

class PlatformsTab : public QWidget {
    Q_OBJECT
public:
    explicit PlatformsTab(PlatformsEngine *engine, QWidget *parent = nullptr);

private slots:
    void refreshUi();
    void onDeadlockBenchmarkClicked();
    void onOutageExperimentClicked();
    void showLiveLoadMode();
    void showOutageMode();
    void showDeadlockMode();

private:
    void updateToggleStyles(int activeMode);

    PlatformsEngine *engine;
    PlatformBayWidget *bayWidgets[4];

    QLabel *completedLabel;
    QLabel *divertedLabel;
    QLabel *activeSlotsLabel;
    QLabel *activeSlotsSubLabel;
    QLabel *pgidLabel;

    QPushButton *liveToggleBtn;
    QPushButton *outageToggleBtn;
    QPushButton *deadlockToggleBtn;
    QStackedWidget *chartStack;
    LiveChartWidget *liveChart;
    ChartWidget *chart;

    QTimer *pollTimer;
    QElapsedTimer telemetryTimer;
    int prevSampleCompleted;
    double smoothedStopsPerMin;
};

#endif
