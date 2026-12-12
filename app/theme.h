#ifndef THEME_H
#define THEME_H

#include <QString>

inline QString getAppStyleSheet() {
    return R"(
        QMainWindow {
            background-color: #F3F6F4;
            color: #111827;
            font-family: 'Segoe UI', 'Ubuntu', sans-serif;
            font-size: 13px;
        }
        QWidget#AppCanvas {
            background-color: #F3F6F4;
        }
        QWidget#Sidebar {
            background-color: #F8FAF9;
            border-right: 1px solid #E3EAE6;
        }
        QWidget#TopBar {
            background-color: #F8FAF9;
            border-bottom: 1px solid #E3EAE6;
        }
        QLabel {
            color: #111827;
            background: transparent;
        }
        QLabel#PageTitle {
            font-size: 26px;
            font-weight: 700;
            color: #111827;
        }
        QLabel#PageSubtitle {
            font-size: 13px;
            color: #6B7280;
        }
        QLabel#SectionHeader {
            font-size: 11px;
            font-weight: 700;
            color: #9CA3AF;
            letter-spacing: 1px;
        }
        QLineEdit#SearchPill {
            background-color: #FFFFFF;
            color: #111827;
            border: 1px solid #E2E8E5;
            border-radius: 20px;
            padding: 8px 18px;
            font-size: 13px;
        }
        QLineEdit#SearchPill:focus {
            border: 1.5px solid #165B33;
        }
        QComboBox#WeatherPill {
            background-color: #FFFFFF;
            color: #111827;
            border: 1.5px solid #DCE5E0;
            border-radius: 18px;
            padding: 7px 16px;
            font-weight: 700;
            min-width: 215px;
        }
        QComboBox#WeatherPill:hover {
            border: 1.5px solid #145331;
            background-color: #F2F8F5;
        }
        QComboBox#WeatherPill::drop-down {
            border: none;
            width: 28px;
        }
        QComboBox#WeatherPill QAbstractItemView {
            background-color: #FFFFFF;
            color: #111827;
            border: 1.5px solid #145331;
            border-radius: 12px;
            padding: 6px;
            outline: none;
            selection-background-color: #E6F2EC;
            selection-color: #145331;
        }
        QComboBox#WeatherPill QAbstractItemView::item {
            background-color: #FFFFFF;
            color: #111827;
            min-height: 34px;
            padding: 6px 14px;
            border-radius: 8px;
        }
        QComboBox#WeatherPill QAbstractItemView::item:hover,
        QComboBox#WeatherPill QAbstractItemView::item:selected {
            background-color: #E6F2EC;
            color: #145331;
            font-weight: 700;
        }
        QTableWidget {
            background-color: #FFFFFF;
            alternate-background-color: #F9FBFA;
            color: #1F2937;
            gridline-color: #EDF2EF;
            border: 1px solid #E3EAE6;
            border-radius: 16px;
            padding: 6px;
            selection-background-color: #E6F2EC;
            selection-color: #145331;
        }
        QTableWidget::item {
            padding: 8px 12px;
            border-bottom: 1px solid #F1F5F3;
        }
        QHeaderView::section {
            background-color: #F8FAF9;
            color: #4B5563;
            padding: 10px 12px;
            border: none;
            border-bottom: 1.5px solid #E3EAE6;
            font-weight: 700;
            font-size: 12px;
        }
        QScrollArea {
            border: none;
            background: transparent;
        }
        QScrollBar:vertical {
            background: #F3F6F4;
            width: 8px;
            border-radius: 4px;
        }
        QScrollBar::handle:vertical {
            background: #CBD5D0;
            border-radius: 4px;
            min-height: 24px;
        }
        QScrollBar::handle:vertical:hover {
            background: #165B33;
        }
    )";
}

#endif