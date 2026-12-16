#ifndef TIMETABLE_TAB_H
#define TIMETABLE_TAB_H

#include <QWidget>
#include <QLabel>
#include <QSlider>
#include <QTableWidget>
#include <QTimer>
#include "timetable_engine.h"
#include "chart_widget.h"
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

private:
    TimetableEngine *engine;
    QLabel *hitsLabel;
    QLabel *missesLabel;
    QLabel *alarmLabel;
    QLabel *intervalValueLabel;
    QSlider *intervalSlider;
    QTableWidget *departureTable;
    ChartWidget *chart;
    QTimer *pollTimer;
    QString activeFilter;
};

#endif