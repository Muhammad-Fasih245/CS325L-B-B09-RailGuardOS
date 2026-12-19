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
            font-size: 24px;
            font-weight: 700;
            color: #111827;
        }
        QLabel#PageSubtitle {
            font-size: 12px;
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
            gridline-color: transparent;
            border: 1px solid #E3EAE6;
            border-radius: 14px;
            padding: 4px;
            outline: none;
            selection-background-color: #E6F2EC;
            selection-color: #145331;
        }
        QTableWidget::item {
            padding: 4px 10px;
            border: none;
            border-bottom: 1px solid #F1F5F3;
            font-size: 12px;
        }
        QTableWidget::item:hover {
            background-color: #F2F8F5;
        }
        QTableWidget::item:selected {
            background-color: #E6F2EC;
            color: #145331;
        }
        QTableCornerButton::section,
        QTableView::corner,
        QAbstractScrollArea::corner {
            background: transparent;
            border: none;
        }
        QHeaderView {
            background: transparent;
            border: none;
        }
        QHeaderView::section {
            background-color: #F8FAF9;
            color: #4B5563;
            padding: 7px 10px;
            border: none;
            border-bottom: 1.5px solid #E3EAE6;
            font-weight: 700;
            font-size: 11px;
        }
        QScrollArea {
            border: none;
            background: transparent;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 7px;
            margin: 4px 1px 4px 1px;
            border: none;
        }
        QScrollBar::handle:vertical {
            background: #CBD5D0;
            border-radius: 3px;
            min-height: 28px;
        }
        QScrollBar::handle:vertical:hover {
            background: #145331;
        }
        QScrollBar::add-line:vertical,
        QScrollBar::sub-line:vertical,
        QScrollBar::add-page:vertical,
        QScrollBar::sub-page:vertical {
            height: 0px;
            background: transparent;
            border: none;
        }
        QScrollBar:horizontal {
            background: transparent;
            height: 7px;
            margin: 1px 4px 1px 4px;
            border: none;
        }
        QScrollBar::handle:horizontal {
            background: #CBD5D0;
            border-radius: 3px;
            min-width: 28px;
        }
        QScrollBar::handle:horizontal:hover {
            background: #145331;
        }
        QScrollBar::add-line:horizontal,
        QScrollBar::sub-line:horizontal,
        QScrollBar::add-page:horizontal,
        QScrollBar::sub-page:horizontal {
            width: 0px;
            background: transparent;
            border: none;
        }
    )";
}

#endif
