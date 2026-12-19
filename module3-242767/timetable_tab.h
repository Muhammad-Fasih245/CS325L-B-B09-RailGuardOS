#ifndef TIMETABLE_TAB_H
#define TIMETABLE_TAB_H

#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTimer>
#include <QElapsedTimer>
#include "timetable_engine.h"
#include "chart_widget.h"
#include "dispatch_queue_widget.h"
#include "bubble_widgets.h"

class TimetableTab : public QWidget {
    Q_OBJECT
public:
    explicit TimetableTab(TimetableEngine *engine, QWidget *parent = nullptr);
    void filterRows(const QString &query);

private slots:
    void refreshUi();
    void onBenchmarkClicked();
    void onIntervalSliderChanged(int tenthSeconds);
    void showLiveChartMode();
    void showBenchmarkChartMode();

private:
    void updateToggleStyles(bool liveActive);

    TimetableEngine *engine;
    QLabel *expressLabel;
    QLabel *freightLabel;
    QLabel *alarmLabel;
    QLabel *intervalValueLabel;
    QSlider *intervalSlider;
    DispatchPulseTrack *pulseTrack;
    DispatchQueueWidget *queueWidget;
    QTableWidget *departureTable;

    QPushButton *liveToggleBtn;
    QPushButton *benchToggleBtn;
    QStackedWidget *chartStack;
    LiveChartWidget *liveChart;
    ChartWidget *chart;

    QTimer *pollTimer;
    QElapsedTimer telemetryTimer;
    int prevSampleTotal;
    double smoothedTripsPerMin;
    double tatSum;
    int tatCount;
    bool benchmarkLoaded;
    QString activeFilter;
};

#endif
