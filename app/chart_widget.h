#ifndef CHART_WIDGET_H
#define CHART_WIDGET_H

#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QTimer>
#include <QString>
#include <vector>
#include <algorithm>
#include <cmath>

struct ChartBar {
    QString label;
    double value;
    QColor color;
    bool striped = false;
    QString detail = "";
};

class ChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit ChartWidget(const QString &title,
                         const QString &unit,
                         const QString &xAxis = "Algorithm / Policy",
                         const QString &yAxis = "Measured Value",
                         QWidget *parent = nullptr)
        : QWidget(parent),
          chartTitle(title),
          unitLabel(unit),
          xAxisTitle(xAxis),
          yAxisTitle(yAxis),
          hoveredIndex(-1),
          cardHovered(false),
          cardHoverAlpha(0.0) {
        setMinimumHeight(235);
        setMouseTracking(true);

        animTimer = new QTimer(this);
        animTimer->setInterval(16);
        connect(animTimer, &QTimer::timeout, this, &ChartWidget::stepAnimations);
    }

    void setAxisLabels(const QString &xAxis, const QString &yAxis) {
        xAxisTitle = xAxis;
        yAxisTitle = yAxis;
        update();
    }

    void setBars(const std::vector<ChartBar> &newBars) {
        bars = newBars;
        barHoverAlpha.assign(bars.size(), 0.0);
        barRects.assign(bars.size(), QRectF());
        hoveredIndex = -1;
        animTimer->start();
        update();
    }

protected:
    void enterEvent(QEnterEvent *event) override {
        cardHovered = true;
        animTimer->start();
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override {
        cardHovered = false;
        hoveredIndex = -1;
        setCursor(Qt::ArrowCursor);
        animTimer->start();
        QWidget::leaveEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        int found = -1;
        QPointF pos = event->position();
        for (size_t i = 0; i < barRects.size(); ++i) {
            QRectF hitZone = barRects[i].adjusted(-10, -28, 10, 24);
            if (hitZone.contains(pos)) {
                found = static_cast<int>(i);
                break;
            }
        }
        if (found != hoveredIndex) {
            hoveredIndex = found;
            setCursor(hoveredIndex >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
            animTimer->start();
        }
        QWidget::mouseMoveEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        // Card container with subtle hover border elevation
        QRectF cardRect(1.5, 1.5, width() - 3.0, height() - 3.0);
        QColor borderCol(
            static_cast<int>(227 + (20 - 227) * cardHoverAlpha * 0.45),
            static_cast<int>(234 + (83 - 234) * cardHoverAlpha * 0.45),
            static_cast<int>(230 + (49 - 230) * cardHoverAlpha * 0.45)
        );
        painter.setPen(QPen(borderCol, 1.4));
        painter.setBrush(QColor("#FFFFFF"));
        painter.drawRoundedRect(cardRect, 18, 18);

        // Header Title
        painter.setPen(QColor("#111827"));
        QFont titleFont = painter.font();
        titleFont.setBold(true);
        titleFont.setPointSize(11);
        painter.setFont(titleFont);
        painter.drawText(20, 30, chartTitle);

        // Legend Pills (Top Right)
        drawLegend(painter);

        if (bars.empty()) {
            painter.setPen(QColor("#6B7280"));
            QFont subFont = painter.font();
            subFont.setBold(false);
            subFont.setPointSize(10);
            painter.setFont(subFont);
            painter.drawText(rect().adjusted(24, 30, -24, -10), Qt::AlignCenter | Qt::TextWordWrap,
                             "Click the Benchmark button above to plot live OS comparison metrics.\nHover over any bar to inspect details.");
            return;
        }

        double maxVal = 1.0;
        for (const auto &b : bars) {
            if (b.value > maxVal) maxVal = b.value;
        }

        int leftMargin = 46;
        int rightMargin = 24;
        int topMargin = 66;
        int bottomMargin = 54;
        int plotW = std::max(60, width() - leftMargin - rightMargin);
        int plotH = std::max(60, height() - topMargin - bottomMargin);

        // Soft horizontal reference grid lines
        painter.setPen(QPen(QColor("#F1F5F3"), 1.0, Qt::DashLine));
        for (int g = 0; g <= 2; ++g) {
            int gy = topMargin + (plotH * g) / 2;
            painter.drawLine(leftMargin, gy, leftMargin + plotW, gy);
        }

        // Rotated Y-Axis Label
        painter.save();
        painter.translate(16, topMargin + plotH / 2);
        painter.rotate(-90);
        painter.setPen(QColor("#6B7280"));
        QFont axisFont = painter.font();
        axisFont.setBold(true);
        axisFont.setPointSize(8);
        painter.setFont(axisFont);
        painter.drawText(QRect(-65, -10, 130, 20), Qt::AlignCenter, yAxisTitle);
        painter.restore();

        // Bottom X-Axis Label
        painter.setPen(QColor("#6B7280"));
        painter.setFont(axisFont);
        painter.drawText(QRect(leftMargin, height() - 22, plotW, 18), Qt::AlignCenter,
                         "X-Axis: " + xAxisTitle);

        int count = static_cast<int>(bars.size());
        int slotW = plotW / std::max(1, count);
        int baseBarW = std::min(56, std::max(32, slotW - 34));

        for (int i = 0; i < count; ++i) {
            double hAlpha = (i < static_cast<int>(barHoverAlpha.size())) ? barHoverAlpha[i] : 0.0;
            int barW = baseBarW + static_cast<int>(std::round(6.0 * hAlpha));
            int rawH = static_cast<int>((bars[i].value / maxVal) * (plotH - 10));
            int barH = std::max(26, rawH) + static_cast<int>(std::round(4.0 * hAlpha));

            int x = leftMargin + i * slotW + (slotW - barW) / 2;
            int y = topMargin + plotH - barH;
            QRectF capsule(x, y, barW, barH);
            if (i < static_cast<int>(barRects.size())) {
                barRects[i] = capsule;
            }
            qreal radius = barW / 2.0;

            // Soft outer glow halo on hover
            if (hAlpha > 0.02) {
                QRectF halo = capsule.adjusted(-5 * hAlpha, -5 * hAlpha, 5 * hAlpha, 4 * hAlpha);
                QColor haloColor = bars[i].striped ? QColor(107, 114, 128, static_cast<int>(45 * hAlpha))
                                                  : QColor(20, 83, 49, static_cast<int>(55 * hAlpha));
                painter.setPen(Qt::NoPen);
                painter.setBrush(haloColor);
                painter.drawRoundedRect(halo, halo.width() / 2.0, halo.width() / 2.0);
            }

            // Capsule Bar Fill
            if (bars[i].striped) {
                painter.setPen(QPen(hAlpha > 0.1 ? QColor("#6B7280") : QColor("#D1D5DB"), 1.2));
                painter.setBrush(QColor("#F3F6F4"));
                painter.drawRoundedRect(capsule, radius, radius);

                QBrush hatch(hAlpha > 0.1 ? QColor("#6B7280") : QColor("#9CA3AF"), Qt::BDiagPattern);
                painter.setBrush(hatch);
                painter.drawRoundedRect(capsule, radius, radius);
            } else {
                QColor fillCol = bars[i].color;
                if (hAlpha > 0.02) {
                    fillCol = fillCol.lighter(100 + static_cast<int>(14 * hAlpha));
                }
                painter.setPen(Qt::NoPen);
                painter.setBrush(fillCol);
                painter.drawRoundedRect(capsule, radius, radius);
            }

            // Floating Value Pill above each bar
            int pillW = 54;
            QRectF pill(x + barW / 2 - pillW / 2, y - 24, pillW, 19);
            painter.setPen(QPen(hAlpha > 0.3 ? QColor("#145331") : QColor("#DCE5E0"), 1.1));
            painter.setBrush(hAlpha > 0.3 ? QColor("#145331") : QColor("#FFFFFF"));
            painter.drawRoundedRect(pill, 9.5, 9.5);

            painter.setPen(hAlpha > 0.3 ? QColor("#FFFFFF") : QColor("#145331"));
            QFont valFont = painter.font();
            valFont.setBold(true);
            valFont.setPointSize(8);
            painter.setFont(valFont);
            painter.drawText(pill, Qt::AlignCenter,
                             QString::number(bars[i].value, 'f', 1) + " " + unitLabel);

            // Bar Category Label
            painter.setPen(hAlpha > 0.3 ? QColor("#145331") : QColor("#374151"));
            QFont lblFont = painter.font();
            lblFont.setBold(true);
            lblFont.setPointSize(9);
            painter.setFont(lblFont);
            painter.drawText(x - 26, topMargin + plotH + 6, barW + 52, 20, Qt::AlignCenter,
                             bars[i].label);
        }

        // Interactive Hover Callout Card when hovering a bar
        if (hoveredIndex >= 0 && hoveredIndex < count) {
            drawHoverCallout(painter, hoveredIndex);
        }
    }

private:
    void drawLegend(QPainter &painter) {
        QFont f = painter.font();
        f.setBold(true);
        f.setPointSize(8);
        painter.setFont(f);

        // Primary dot
        int rx = width() - 175;
        int ry = 18;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#145331"));
        painter.drawEllipse(rx, ry + 3, 9, 9);
        painter.setPen(QColor("#374151"));
        painter.drawText(rx + 13, ry, 65, 16, Qt::AlignVCenter | Qt::AlignLeft, "Primary");

        // Baseline dot
        int bx = width() - 95;
        painter.setPen(QPen(QColor("#9CA3AF"), 1.0));
        painter.setBrush(QBrush(QColor("#9CA3AF"), Qt::BDiagPattern));
        painter.drawEllipse(bx, ry + 3, 9, 9);
        painter.setPen(QColor("#6B7280"));
        painter.drawText(bx + 13, ry, 75, 16, Qt::AlignVCenter | Qt::AlignLeft, "Baseline");
    }

    void drawHoverCallout(QPainter &painter, int idx) {
        const ChartBar &b = bars[idx];
        QString header = QString("%1: %2 %3").arg(b.label).arg(b.value, 0, 'f', 1).arg(unitLabel);
        QString desc = b.detail.isEmpty()
                           ? (b.striped ? "Baseline reference policy" : "Primary optimized OS policy")
                           : b.detail;

        int boxW = std::min(width() - 40, 270);
        int boxH = 44;
        int bx = static_cast<int>(barRects[idx].center().x()) - boxW / 2;
        bx = std::max(18, std::min(width() - boxW - 18, bx));
        int by = 38;

        QRectF callout(bx, by, boxW, boxH);
        painter.setPen(QPen(QColor("#145331"), 1.3));
        painter.setBrush(QColor(248, 250, 249, 245));
        painter.drawRoundedRect(callout, 10, 10);

        painter.setPen(QColor("#145331"));
        QFont hf = painter.font();
        hf.setBold(true);
        hf.setPointSize(8);
        painter.setFont(hf);
        painter.drawText(callout.adjusted(10, 4, -10, -22), Qt::AlignLeft | Qt::AlignVCenter, header);

        painter.setPen(QColor("#374151"));
        QFont df = painter.font();
        df.setBold(false);
        df.setPointSize(8);
        painter.setFont(df);
        painter.drawText(callout.adjusted(10, 21, -10, -4), Qt::AlignLeft | Qt::AlignVCenter, desc);
    }

    void stepAnimations() {
        bool active = false;
        double cardTarget = cardHovered ? 1.0 : 0.0;
        if (std::abs(cardHoverAlpha - cardTarget) > 0.01) {
            cardHoverAlpha += (cardTarget - cardHoverAlpha) * 0.22;
            active = true;
        } else {
            cardHoverAlpha = cardTarget;
        }

        for (size_t i = 0; i < barHoverAlpha.size(); ++i) {
            double target = (static_cast<int>(i) == hoveredIndex) ? 1.0 : 0.0;
            if (std::abs(barHoverAlpha[i] - target) > 0.01) {
                barHoverAlpha[i] += (target - barHoverAlpha[i]) * 0.25;
                active = true;
            } else {
                barHoverAlpha[i] = target;
            }
        }

        update();
        if (!active) {
            animTimer->stop();
        }
    }

    QString chartTitle;
    QString unitLabel;
    QString xAxisTitle;
    QString yAxisTitle;
    std::vector<ChartBar> bars;
    std::vector<double> barHoverAlpha;
    std::vector<QRectF> barRects;
    int hoveredIndex;
    bool cardHovered;
    double cardHoverAlpha;
    QTimer *animTimer;
};

#endif
