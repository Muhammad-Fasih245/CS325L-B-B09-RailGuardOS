#ifndef CHART_WIDGET_H
#define CHART_WIDGET_H

#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QEnterEvent>
#include <QTimer>
#include <QElapsedTimer>
#include <QString>
#include <QColor>
#include <vector>
#include <deque>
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
                         QWidget *parent = nullptr,
                         const QString &emptyHint = "Click the benchmark button above to plot comparison metrics.\nHover over any bar to inspect details.")
        : QWidget(parent),
          chartTitle(title),
          unitLabel(unit),
          xAxisTitle(xAxis),
          yAxisTitle(yAxis),
          emptyText(emptyHint),
          hoveredIndex(-1),
          cardHovered(false),
          cardHoverAlpha(0.0),
          growElapsed(1.0),
          shimmerPhase(0.0),
          embedded(false) {
        setMinimumHeight(212);
        setMouseTracking(true);

        frameClock.start();
        animTimer = new QTimer(this);
        animTimer->setInterval(16);
        connect(animTimer, &QTimer::timeout, this, &ChartWidget::stepAnimations);
    }

    void setEmbedded(bool isEmbedded) {
        embedded = isEmbedded;
        update();
    }

    void setEmptyHint(const QString &hint) {
        emptyText = hint;
        update();
    }

    void setAxisLabels(const QString &xAxis, const QString &yAxis) {
        xAxisTitle = xAxis;
        yAxisTitle = yAxis;
        update();
    }

    void setChartMeta(const QString &title, const QString &unit, const QString &xAxis, const QString &yAxis) {
        chartTitle = title;
        unitLabel = unit;
        xAxisTitle = xAxis;
        yAxisTitle = yAxis;
        update();
    }

    void setBars(const std::vector<ChartBar> &newBars) {
        bars = newBars;
        barHoverAlpha.assign(bars.size(), 0.0);
        barRects.assign(bars.size(), QRectF());
        hoveredIndex = -1;
        replayAnimation();
    }

    void replayAnimation() {
        growElapsed = 0.0;
        frameClock.restart();
        if (!bars.empty()) {
            animTimer->start();
        }
        update();
    }

protected:
    void enterEvent(QEnterEvent *event) override {
        cardHovered = true;
        frameClock.restart();
        animTimer->start();
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override {
        cardHovered = false;
        hoveredIndex = -1;
        setCursor(Qt::ArrowCursor);
        frameClock.restart();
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
            frameClock.restart();
            animTimer->start();
        }
        QWidget::mouseMoveEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        if (!embedded) {
            QRectF cardRect(1.5, 1.5, width() - 3.0, height() - 3.0);
            QColor borderCol(
                static_cast<int>(227 + (20 - 227) * cardHoverAlpha * 0.45),
                static_cast<int>(234 + (83 - 234) * cardHoverAlpha * 0.45),
                static_cast<int>(230 + (49 - 230) * cardHoverAlpha * 0.45)
            );
            painter.setPen(QPen(borderCol, 1.2));
            painter.setBrush(QColor("#FFFFFF"));
            painter.drawRoundedRect(cardRect, 18, 18);
        }

        int headerY = embedded ? 18 : 30;
        painter.setPen(QColor("#111827"));
        QFont titleFont = painter.font();
        titleFont.setBold(true);
        titleFont.setPointSize(embedded ? 9 : 11);
        painter.setFont(titleFont);
        painter.drawText(embedded ? 4 : 20, headerY, chartTitle);

        drawLegend(painter, embedded ? 6 : 18);

        if (bars.empty()) {
            painter.setPen(QColor("#6B7280"));
            QFont subFont = painter.font();
            subFont.setBold(false);
            subFont.setPointSize(9);
            painter.setFont(subFont);
            painter.drawText(rect().adjusted(22, 28, -22, -10),
                             Qt::AlignCenter | Qt::TextWordWrap,
                             emptyText);
            return;
        }

        double maxVal = 1.0;
        for (const auto &b : bars) {
            if (b.value > maxVal) maxVal = b.value;
        }

        int leftMargin = embedded ? 34 : 46;
        int rightMargin = embedded ? 10 : 24;
        int topMargin = embedded ? 52 : 66;
        int bottomMargin = embedded ? 46 : 54;
        int plotW = std::max(60, width() - leftMargin - rightMargin);
        int plotH = std::max(54, height() - topMargin - bottomMargin);

        painter.setPen(QPen(QColor("#E9EFEC"), 1.0, Qt::DashLine));
        for (int g = 0; g <= 2; ++g) {
            int gy = topMargin + (plotH * g) / 2;
            painter.drawLine(leftMargin, gy, leftMargin + plotW, gy);
        }

        painter.save();
        painter.translate(embedded ? 11 : 16, topMargin + plotH / 2);
        painter.rotate(-90);
        painter.setPen(QColor("#6B7280"));
        QFont axisFont = painter.font();
        axisFont.setBold(true);
        axisFont.setPointSize(8);
        painter.setFont(axisFont);
        painter.drawText(QRect(-65, -10, 130, 20), Qt::AlignCenter, yAxisTitle);
        painter.restore();

        painter.setPen(QColor("#6B7280"));
        painter.setFont(axisFont);
        painter.drawText(QRect(leftMargin, height() - 18, plotW, 16), Qt::AlignCenter,
                         "X-Axis: " + xAxisTitle);

        int count = static_cast<int>(bars.size());
        int slotW = plotW / std::max(1, count);
        int baseBarW = std::min(54, std::max(28, slotW - 30));
        double breathe = 0.5 + 0.5 * std::sin(shimmerPhase);

        for (int i = 0; i < count; ++i) {
            double hAlpha = (i < static_cast<int>(barHoverAlpha.size())) ? barHoverAlpha[i] : 0.0;
            double delay = static_cast<double>(i) * 0.06;
            double p = std::clamp((growElapsed - delay) / 0.52, 0.0, 1.0);
            double ease = 1.0 - std::pow(1.0 - p, 3.0);

            int barW = baseBarW + static_cast<int>(std::round(5.0 * hAlpha));
            int targetH = std::max(22, static_cast<int>((bars[i].value / maxVal) * (plotH - 14)));
            int barH = static_cast<int>(std::round(targetH * ease)) + static_cast<int>(std::round(3.0 * hAlpha));
            barH = std::max(6, barH);
            int liftY = static_cast<int>(std::round(4.0 * hAlpha));

            int x = leftMargin + i * slotW + (slotW - barW) / 2;
            int y = topMargin + plotH - barH - liftY;
            QRectF capsule(x, y, barW, barH);
            if (i < static_cast<int>(barRects.size())) {
                barRects[i] = capsule;
            }
            qreal radius = std::min(barW / 2.0, barH / 2.0);

            if (hAlpha > 0.02) {
                double pad = (4.5 + 2.2 * breathe) * hAlpha;
                QRectF halo = capsule.adjusted(-pad, -pad, pad, pad * 0.7);
                QColor haloColor = bars[i].striped
                                       ? QColor(107, 114, 128, static_cast<int>((36 + 22 * breathe) * hAlpha))
                                       : QColor(20, 83, 49, static_cast<int>((42 + 28 * breathe) * hAlpha));
                painter.setPen(Qt::NoPen);
                painter.setBrush(haloColor);
                painter.drawRoundedRect(halo, halo.width() / 2.0, halo.width() / 2.0);
            }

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
                    fillCol = fillCol.lighter(100 + static_cast<int>((10 + 7 * breathe) * hAlpha));
                }
                painter.setPen(Qt::NoPen);
                painter.setBrush(fillCol);
                painter.drawRoundedRect(capsule, radius, radius);
            }

            if (hAlpha > 0.1 && barH > 18) {
                painter.save();
                QPainterPath clipPath;
                clipPath.addRoundedRect(capsule, radius, radius);
                painter.setClipPath(clipPath);
                double bandY = capsule.bottom() - (std::fmod(shimmerPhase * 0.35, 1.35) * (barH + 24.0)) + 12.0;
                QLinearGradient sheen(0, bandY - 14, 0, bandY + 14);
                sheen.setColorAt(0.0, QColor(255, 255, 255, 0));
                sheen.setColorAt(0.5, QColor(255, 255, 255, static_cast<int>(60 * hAlpha)));
                sheen.setColorAt(1.0, QColor(255, 255, 255, 0));
                painter.setBrush(sheen);
                painter.drawRect(capsule);
                painter.restore();
            }

            QString valText = QString::number(bars[i].value * ease, 'f', 1) + (unitLabel.isEmpty() ? "" : (" " + unitLabel));
            QFont valFont = painter.font();
            valFont.setBold(true);
            valFont.setPointSize(8);
            painter.setFont(valFont);
            int pillW = std::max(46, QFontMetrics(valFont).horizontalAdvance(valText) + 14);
            QRectF pill(x + barW / 2.0 - pillW / 2.0, y - 23, pillW, 18);
            painter.setPen(QPen(hAlpha > 0.3 ? QColor("#145331") : QColor("#DCE5E0"), 1.1));
            painter.setBrush(hAlpha > 0.3 ? QColor("#145331") : QColor("#FFFFFF"));
            painter.drawRoundedRect(pill, 9.0, 9.0);

            painter.setPen(hAlpha > 0.3 ? QColor("#FFFFFF") : QColor("#145331"));
            painter.drawText(pill, Qt::AlignCenter, valText);

            painter.setPen(hAlpha > 0.3 ? QColor("#145331") : QColor("#374151"));
            QFont lblFont = painter.font();
            lblFont.setBold(true);
            lblFont.setPointSize(7);
            painter.setFont(lblFont);
            painter.drawText(x - 28, topMargin + plotH + 5, barW + 56, 20, Qt::AlignCenter,
                             bars[i].label);
        }

        if (hoveredIndex >= 0 && hoveredIndex < count) {
            drawHoverCallout(painter, hoveredIndex);
        }
    }

private:
    void drawLegend(QPainter &painter, int ry) {
        QFont f = painter.font();
        f.setBold(true);
        f.setPointSize(8);
        painter.setFont(f);

        int offsetR = embedded ? 6 : 18;
        int bx = width() - offsetR - 72;
        int rx = bx - 74;

        if (rx > 150) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor("#145331"));
            painter.drawEllipse(rx, ry + 3, 9, 9);
            painter.setPen(QColor("#374151"));
            painter.drawText(rx + 13, ry, 58, 16, Qt::AlignVCenter | Qt::AlignLeft, "Primary");

            painter.setPen(QPen(QColor("#9CA3AF"), 1.0));
            painter.setBrush(QBrush(QColor("#9CA3AF"), Qt::BDiagPattern));
            painter.drawEllipse(bx, ry + 3, 9, 9);
            painter.setPen(QColor("#6B7280"));
            painter.drawText(bx + 13, ry, 62, 16, Qt::AlignVCenter | Qt::AlignLeft, "Baseline");
        }
    }

    void drawHoverCallout(QPainter &painter, int idx) {
        const ChartBar &b = bars[idx];
        QString header = QString("%1: %2%3")
                             .arg(b.label)
                             .arg(b.value, 0, 'f', 1)
                             .arg(unitLabel.isEmpty() ? "" : (" " + unitLabel));
        QString desc = b.detail.isEmpty()
                           ? (b.striped ? "Baseline reference policy" : "Primary optimized OS policy")
                           : b.detail;

        int boxW = std::min(width() - 20, 270);
        int boxH = 40;
        int bx = static_cast<int>(barRects[idx].center().x()) - boxW / 2;
        bx = std::max(8, std::min(width() - boxW - 8, bx));
        int by = embedded ? 26 : 38;

        QRectF callout(bx, by, boxW, boxH);
        painter.setPen(QPen(QColor("#145331"), 1.3));
        painter.setBrush(QColor(248, 250, 249, 248));
        painter.drawRoundedRect(callout, 10, 10);

        painter.setPen(QColor("#145331"));
        QFont hf = painter.font();
        hf.setBold(true);
        hf.setPointSize(8);
        painter.setFont(hf);
        painter.drawText(callout.adjusted(10, 3, -10, -20), Qt::AlignLeft | Qt::AlignVCenter, header);

        painter.setPen(QColor("#374151"));
        QFont df = painter.font();
        df.setBold(false);
        df.setPointSize(7);
        painter.setFont(df);
        painter.drawText(callout.adjusted(10, 19, -10, -3), Qt::AlignLeft | Qt::AlignVCenter, desc);
    }

    void stepAnimations() {
        double dt = std::clamp(frameClock.restart() / 1000.0, 0.004, 0.05);
        bool active = false;

        double maxGrowTime = 0.56 + static_cast<double>(bars.size()) * 0.06;
        if (growElapsed < maxGrowTime) {
            growElapsed += dt;
            active = true;
        }

        double cardTarget = cardHovered ? 1.0 : 0.0;
        if (std::abs(cardHoverAlpha - cardTarget) > 0.01) {
            cardHoverAlpha += (cardTarget - cardHoverAlpha) * std::min(1.0, dt * 13.0);
            active = true;
        } else {
            cardHoverAlpha = cardTarget;
        }

        for (size_t i = 0; i < barHoverAlpha.size(); ++i) {
            double target = (static_cast<int>(i) == hoveredIndex) ? 1.0 : 0.0;
            if (std::abs(barHoverAlpha[i] - target) > 0.01) {
                barHoverAlpha[i] += (target - barHoverAlpha[i]) * std::min(1.0, dt * 14.0);
                active = true;
            } else {
                barHoverAlpha[i] = target;
            }
        }

        if (hoveredIndex >= 0) {
            shimmerPhase += dt * 4.2;
            active = true;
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
    QString emptyText;
    std::vector<ChartBar> bars;
    std::vector<double> barHoverAlpha;
    std::vector<QRectF> barRects;
    int hoveredIndex;
    bool cardHovered;
    double cardHoverAlpha;
    double growElapsed;
    double shimmerPhase;
    bool embedded;
    QElapsedTimer frameClock;
    QTimer *animTimer;
};

class LiveChartWidget : public QWidget {
    Q_OBJECT
public:
    static constexpr int MAX_SAMPLES = 60;

    explicit LiveChartWidget(const QString &title = "Live Queue & Throughput",
                             const QString &xAxis = "Time (rolling window)",
                             const QString &yAxis = "Live Count / Rate",
                             QWidget *parent = nullptr)
        : QWidget(parent),
          chartTitle(title),
          xAxisTitle(xAxis),
          yAxisTitle(yAxis),
          seriesALabel("Queue"),
          seriesBLabel("Throughput"),
          seriesAUnit(""),
          seriesBUnit("/s"),
          seriesAPrecision(0),
          seriesBPrecision(2),
          seriesAColor("#D97706"),
          seriesBColor("#145331"),
          seriesA(MAX_SAMPLES, 0.0),
          seriesB(MAX_SAMPLES, 0.0),
          pulsePhase(0.0),
          scrollFraction(1.0),
          scaleMax(4.0),
          fixedMaxY(0.0),
          cardHovered(false),
          cardHoverAlpha(0.0),
          hoverSampleIdx(-1),
          embedded(false) {
        setMinimumHeight(212);
        setMouseTracking(true);

        frameClock.start();
        animTimer = new QTimer(this);
        animTimer->setInterval(16);
        connect(animTimer, &QTimer::timeout, this, &LiveChartWidget::stepAnimation);
        animTimer->start();
    }

    void setEmbedded(bool isEmbedded) {
        embedded = isEmbedded;
        update();
    }

    void setSeriesConfig(const QString &labelA,
                         const QString &unitA,
                         int precA,
                         const QString &labelB,
                         const QString &unitB,
                         int precB,
                         double fixedMax = 0.0) {
        seriesALabel = labelA;
        seriesAUnit = unitA;
        seriesAPrecision = precA;
        seriesBLabel = labelB;
        seriesBUnit = unitB;
        seriesBPrecision = precB;
        fixedMaxY = fixedMax;
        if (fixedMaxY > 0.0) {
            scaleMax = fixedMaxY;
        }
        update();
    }

    void pushSample(double valueA, double valueB) {
        seriesA.push_back(std::max(0.0, valueA));
        seriesB.push_back(std::max(0.0, valueB));
        while (static_cast<int>(seriesA.size()) > MAX_SAMPLES) {
            seriesA.pop_front();
        }
        while (static_cast<int>(seriesB.size()) > MAX_SAMPLES) {
            seriesB.pop_front();
        }
        scrollFraction = 0.0;
    }

protected:
    void enterEvent(QEnterEvent *event) override {
        cardHovered = true;
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override {
        cardHovered = false;
        hoverSampleIdx = -1;
        setCursor(Qt::ArrowCursor);
        QWidget::leaveEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        mousePos = event->position();
        QRectF plot = computePlotRect();
        if (plot.contains(mousePos) && !seriesA.empty()) {
            double frac = (mousePos.x() - plot.left()) / std::max(1.0, plot.width());
            int idx = static_cast<int>(std::round(frac * (MAX_SAMPLES - 1)));
            hoverSampleIdx = std::clamp(idx, 0, static_cast<int>(seriesA.size()) - 1);
            setCursor(Qt::CrossCursor);
        } else {
            hoverSampleIdx = -1;
            setCursor(Qt::ArrowCursor);
        }
        QWidget::mouseMoveEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        if (!embedded) {
            QRectF cardRect(1.5, 1.5, width() - 3.0, height() - 3.0);
            QColor borderCol(
                static_cast<int>(227 + (20 - 227) * cardHoverAlpha * 0.45),
                static_cast<int>(234 + (83 - 234) * cardHoverAlpha * 0.45),
                static_cast<int>(230 + (49 - 230) * cardHoverAlpha * 0.45)
            );
            p.setPen(QPen(borderCol, 1.2));
            p.setBrush(QColor("#FFFFFF"));
            p.drawRoundedRect(cardRect, 18, 18);
        }

        int hy = embedded ? 18 : 30;
        p.setPen(QColor("#111827"));
        QFont tf = p.font();
        tf.setBold(true);
        tf.setPointSize(embedded ? 9 : 11);
        p.setFont(tf);
        p.drawText(embedded ? 4 : 20, hy, chartTitle);

        drawLegend(p, embedded ? 6 : 18);

        QRectF plot = computePlotRect();

        QFont tickFont = p.font();
        tickFont.setBold(false);
        tickFont.setPointSize(7);
        p.setFont(tickFont);

        int gridSteps = 4;
        for (int g = 0; g <= gridSteps; ++g) {
            double frac = static_cast<double>(g) / gridSteps;
            double gy = plot.top() + plot.height() * frac;
            p.setPen(QPen(QColor("#E9EFEC"), 1.0, g == gridSteps ? Qt::SolidLine : Qt::DashLine));
            p.drawLine(QPointF(plot.left(), gy), QPointF(plot.right(), gy));

            double tickVal = scaleMax * (1.0 - frac);
            QString tickStr = (tickVal >= 10.0)
                                  ? QString::number(tickVal, 'f', 0)
                                  : QString::number(tickVal, 'f', (tickVal == std::floor(tickVal)) ? 0 : 1);
            p.setPen(QColor("#9CA3AF"));
            p.drawText(QRectF(plot.left() - 34, gy - 8, 28, 16),
                       Qt::AlignRight | Qt::AlignVCenter, tickStr);
        }

        p.save();
        p.translate(embedded ? 10 : 14, plot.center().y());
        p.rotate(-90);
        QFont af = p.font();
        af.setBold(true);
        af.setPointSize(7);
        p.setFont(af);
        p.setPen(QColor("#6B7280"));
        p.drawText(QRectF(-65, -9, 130, 18), Qt::AlignCenter, yAxisTitle);
        p.restore();

        p.setFont(af);
        p.setPen(QColor("#6B7280"));
        p.drawText(QRectF(plot.left(), height() - 18, plot.width(), 16),
                   Qt::AlignCenter, "X-Axis: " + xAxisTitle);

        p.save();
        p.setClipRect(plot.adjusted(-2, -10, 12, 6));

        std::vector<QPointF> ptsB = buildPoints(seriesB, plot);
        std::vector<QPointF> ptsA = buildPoints(seriesA, plot);

        if (ptsB.size() >= 2) {
            QPainterPath lineB = buildSmoothPath(ptsB);
            QPainterPath areaB = lineB;
            areaB.lineTo(ptsB.back().x(), plot.bottom());
            areaB.lineTo(ptsB.front().x(), plot.bottom());
            areaB.closeSubpath();

            QLinearGradient fillGrad(0, plot.top(), 0, plot.bottom());
            fillGrad.setColorAt(0.0, QColor(seriesBColor.red(), seriesBColor.green(), seriesBColor.blue(), 52));
            fillGrad.setColorAt(1.0, QColor(seriesBColor.red(), seriesBColor.green(), seriesBColor.blue(), 4));
            p.setPen(Qt::NoPen);
            p.setBrush(fillGrad);
            p.drawPath(areaB);

            p.setPen(QPen(seriesBColor, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(lineB);
        }

        if (ptsA.size() >= 2) {
            QPainterPath lineA = buildSmoothPath(ptsA);
            p.setPen(QPen(seriesAColor, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(lineA);
        }

        double pulse = 0.5 + 0.5 * std::sin(pulsePhase * 4.5);
        if (!ptsA.empty()) {
            QPointF pt = ptsA.back();
            pt.setX(std::min(pt.x(), plot.right()));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(seriesAColor.red(), seriesAColor.green(), seriesAColor.blue(),
                              static_cast<int>(75 * (1.0 - pulse * 0.5))));
            p.drawEllipse(pt, 5.5 + pulse * 4.0, 5.5 + pulse * 4.0);
            p.setPen(QPen(QColor("#FFFFFF"), 1.5));
            p.setBrush(seriesAColor);
            p.drawEllipse(pt, 3.8, 3.8);
        }
        if (!ptsB.empty()) {
            QPointF pt = ptsB.back();
            pt.setX(std::min(pt.x(), plot.right()));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(seriesBColor.red(), seriesBColor.green(), seriesBColor.blue(),
                              static_cast<int>(85 * (1.0 - pulse * 0.5))));
            p.drawEllipse(pt, 6.0 + pulse * 4.5, 6.0 + pulse * 4.5);
            p.setPen(QPen(QColor("#FFFFFF"), 1.6));
            p.setBrush(seriesBColor);
            p.drawEllipse(pt, 4.2, 4.2);
        }

        p.restore();

        if (hoverSampleIdx >= 0 &&
            hoverSampleIdx < static_cast<int>(ptsA.size()) &&
            hoverSampleIdx < static_cast<int>(ptsB.size())) {
            drawHoverCrosshair(p, plot, ptsA, ptsB);
        }
    }

private:
    QRectF computePlotRect() const {
        double left = embedded ? 46.0 : 56.0;
        double right = embedded ? 12.0 : 22.0;
        double top = embedded ? 38.0 : 54.0;
        double bottom = 28.0;
        return QRectF(left, top,
                      std::max(80.0, static_cast<double>(width()) - left - right),
                      std::max(60.0, static_cast<double>(height()) - top - bottom));
    }

    std::vector<QPointF> buildPoints(const std::deque<double> &series, const QRectF &plot) const {
        std::vector<QPointF> pts;
        int n = static_cast<int>(series.size());
        if (n == 0) return pts;

        double stepX = plot.width() / std::max(1, MAX_SAMPLES - 1);
        double shiftX = (1.0 - scrollFraction) * stepX * 0.65;
        pts.reserve(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) {
            double x = plot.left() + i * stepX + shiftX;
            double ratio = std::clamp(series[static_cast<size_t>(i)] / std::max(1.0, scaleMax), 0.0, 1.0);
            double y = plot.bottom() - ratio * (plot.height() - 6.0);
            pts.emplace_back(x, y);
        }
        return pts;
    }

    QPainterPath buildSmoothPath(const std::vector<QPointF> &pts) const {
        QPainterPath path;
        if (pts.empty()) return path;
        path.moveTo(pts[0]);
        for (size_t i = 1; i < pts.size(); ++i) {
            double midX = (pts[i - 1].x() + pts[i].x()) * 0.5;
            path.cubicTo(QPointF(midX, pts[i - 1].y()),
                         QPointF(midX, pts[i].y()),
                         pts[i]);
        }
        return path;
    }

    void drawLegend(QPainter &p, int ry) {
        QFont f = p.font();
        f.setBold(true);
        f.setPointSize(7);
        p.setFont(f);
        QFontMetrics fm(f);

        int offsetR = embedded ? 6 : 18;
        int wB = fm.horizontalAdvance(seriesBLabel) + 16;
        int wA = fm.horizontalAdvance(seriesALabel) + 16;
        int gx = width() - offsetR - wB;
        int ax = gx - wA - 8;

        if (ax > 120) {
            p.setPen(Qt::NoPen);
            p.setBrush(seriesAColor);
            p.drawEllipse(ax, ry + 3, 8, 8);
            p.setPen(QColor("#374151"));
            p.drawText(ax + 11, ry, wA, 15, Qt::AlignVCenter | Qt::AlignLeft, seriesALabel);

            p.setBrush(seriesBColor);
            p.drawEllipse(gx, ry + 3, 8, 8);
            p.setPen(QColor("#374151"));
            p.drawText(gx + 11, ry, wB, 15, Qt::AlignVCenter | Qt::AlignLeft, seriesBLabel);
        }
    }

    void drawHoverCrosshair(QPainter &p,
                            const QRectF &plot,
                            const std::vector<QPointF> &ptsA,
                            const std::vector<QPointF> &ptsB) {
        size_t idx = static_cast<size_t>(hoverSampleIdx);
        double cx = std::clamp(ptsB[idx].x(), plot.left(), plot.right());

        p.setPen(QPen(QColor("#9CA3AF"), 1.0, Qt::DashLine));
        p.drawLine(QPointF(cx, plot.top()), QPointF(cx, plot.bottom()));

        p.setPen(QPen(QColor("#FFFFFF"), 1.5));
        p.setBrush(seriesAColor);
        p.drawEllipse(QPointF(cx, ptsA[idx].y()), 4.2, 4.2);

        p.setBrush(seriesBColor);
        p.drawEllipse(QPointF(cx, ptsB[idx].y()), 4.4, 4.4);

        QString line1 = QString("%1: %2%3")
                            .arg(seriesALabel)
                            .arg(seriesA[idx], 0, 'f', seriesAPrecision)
                            .arg(seriesAUnit.isEmpty() ? "" : (" " + seriesAUnit));
        QString line2 = QString("%1: %2%3")
                            .arg(seriesBLabel)
                            .arg(seriesB[idx], 0, 'f', seriesBPrecision)
                            .arg(seriesBUnit.isEmpty() ? "" : (" " + seriesBUnit));

        QFont tf = p.font();
        tf.setBold(true);
        tf.setPointSize(7);
        p.setFont(tf);
        int tipW = std::max(QFontMetrics(tf).horizontalAdvance(line1),
                            QFontMetrics(tf).horizontalAdvance(line2)) + 20;
        int tipH = 38;
        double tx = cx + 10.0;
        if (tx + tipW > plot.right()) tx = cx - tipW - 10.0;
        double ty = plot.top() + 6.0;

        QRectF box(tx, ty, tipW, tipH);
        p.setPen(QPen(QColor("#DCE5E0"), 1.2));
        p.setBrush(QColor(255, 255, 255, 246));
        p.drawRoundedRect(box, 9, 9);

        p.setPen(seriesAColor);
        p.drawText(box.adjusted(9, 4, -9, -18), Qt::AlignLeft | Qt::AlignVCenter, line1);

        p.setPen(seriesBColor);
        p.drawText(box.adjusted(9, 19, -9, -4), Qt::AlignLeft | Qt::AlignVCenter, line2);
    }

    void stepAnimation() {
        double dt = std::clamp(frameClock.restart() / 1000.0, 0.004, 0.05);
        pulsePhase += dt;
        scrollFraction = std::min(1.0, scrollFraction + dt * 1.45);

        if (fixedMaxY <= 0.0) {
            double peak = 3.0;
            for (double v : seriesA) peak = std::max(peak, v);
            for (double v : seriesB) peak = std::max(peak, v);
            double targetMax = std::ceil((peak + 0.6) / 2.0) * 2.0;
            if (targetMax < 4.0) targetMax = 4.0;
            scaleMax += (targetMax - scaleMax) * std::min(1.0, dt * 6.0);
        }

        double cardTarget = cardHovered ? 1.0 : 0.0;
        cardHoverAlpha += (cardTarget - cardHoverAlpha) * std::min(1.0, dt * 10.0);

        update();
    }

    QString chartTitle;
    QString xAxisTitle;
    QString yAxisTitle;
    QString seriesALabel;
    QString seriesBLabel;
    QString seriesAUnit;
    QString seriesBUnit;
    int seriesAPrecision;
    int seriesBPrecision;
    QColor seriesAColor;
    QColor seriesBColor;
    std::deque<double> seriesA;
    std::deque<double> seriesB;
    double pulsePhase;
    double scrollFraction;
    double scaleMax;
    double fixedMaxY;
    bool cardHovered;
    double cardHoverAlpha;
    int hoverSampleIdx;
    bool embedded;
    QPointF mousePos;
    QElapsedTimer frameClock;
    QTimer *animTimer;
};

#endif
