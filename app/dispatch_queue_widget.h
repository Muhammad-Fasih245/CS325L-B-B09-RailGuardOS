#ifndef DISPATCH_QUEUE_WIDGET_H
#define DISPATCH_QUEUE_WIDGET_H

#include <QWidget>
#include <QPainter>
#include <QLinearGradient>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QFontMetrics>
#include <QColor>
#include <QTimer>
#include <QElapsedTimer>
#include <QEnterEvent>
#include <QString>
#include <vector>
#include <algorithm>
#include <cmath>
#include "timetable_engine.h"

class DispatchPulseTrack : public QWidget {
    Q_OBJECT

public:
    explicit DispatchPulseTrack(QWidget *parent = nullptr)
        : QWidget(parent),
          intervalMs(1800),
          progress(0.0),
          arrivalFlash(0.0) {
        setFixedHeight(18);
        frameTimer.start();
        animTimer = new QTimer(this);
        animTimer->setInterval(16);
        connect(animTimer, &QTimer::timeout, this, &DispatchPulseTrack::stepAnimation);
        animTimer->start();
    }

    void setIntervalMs(int ms) {
        intervalMs = std::clamp(ms, 300, 5000);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        double left = 10.0;
        double right = std::max(left + 40.0, static_cast<double>(width()) - 12.0);
        double cy = height() * 0.5;
        double span = right - left;

        p.setPen(QPen(QColor("#E3EAE6"), 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(left, cy), QPointF(right, cy));

        double dotX = left + span * progress;
        double trailStart = std::max(left, dotX - 64.0);
        QLinearGradient trail(trailStart, cy, dotX, cy);
        trail.setColorAt(0.0, QColor(20, 83, 49, 0));
        trail.setColorAt(1.0, QColor(20, 83, 49, 175));
        p.setPen(QPen(trail, 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(trailStart, cy), QPointF(dotX, cy));

        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#CBD5D0"));
        p.drawEllipse(QPointF(left, cy), 3.0, 3.0);

        if (arrivalFlash > 0.02) {
            double r = 4.0 + (1.0 - arrivalFlash) * 7.0;
            p.setPen(QPen(QColor(20, 83, 49, static_cast<int>(160 * arrivalFlash)), 1.4));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(QPointF(right, cy), r, r);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#529E74"));
        p.drawEllipse(QPointF(right, cy), 3.2, 3.2);

        p.setBrush(QColor(20, 83, 49, 55));
        p.drawEllipse(QPointF(dotX, cy), 7.0, 7.0);
        p.setPen(QPen(QColor("#FFFFFF"), 1.4));
        p.setBrush(QColor("#145331"));
        p.drawEllipse(QPointF(dotX, cy), 4.6, 4.6);
    }

private:
    void stepAnimation() {
        double dt = std::clamp(frameTimer.restart() / 1000.0, 0.004, 0.05);
        double periodSec = std::max(0.3, static_cast<double>(intervalMs) / 1000.0);
        progress += dt / periodSec;
        if (progress >= 1.0) {
            progress = std::fmod(progress, 1.0);
            arrivalFlash = 1.0;
        }
        if (arrivalFlash > 0.0) {
            arrivalFlash = std::max(0.0, arrivalFlash - dt * 2.4);
        }
        update();
    }

    int intervalMs;
    double progress;
    double arrivalFlash;
    QElapsedTimer frameTimer;
    QTimer *animTimer;
};

class DispatchQueueWidget : public QWidget {
    Q_OBJECT

public:
    explicit DispatchQueueWidget(QWidget *parent = nullptr)
        : QWidget(parent),
          lastSeq(0),
          lastLane(2),
          slideOffset(0.0),
          cardHovered(false),
          cardHoverAlpha(0.0) {
        for (int i = 0; i < 3; ++i) {
            laneCounts[i] = 0;
            laneFlash[i] = 0.0;
        }
        setFixedHeight(124);

        frameTimer.start();
        animTimer = new QTimer(this);
        animTimer->setInterval(16);
        connect(animTimer, &QTimer::timeout, this, &DispatchQueueWidget::stepAnimation);
        animTimer->start();
    }

    void syncQueues(int q1Count,
                    int q2Count,
                    int q3Count,
                    const std::vector<QString> &q1Chips,
                    const std::vector<QString> &q2Chips,
                    const std::vector<QString> &q3Chips,
                    const QueueEvent &ev) {
        laneCounts[0] = std::max(0, q1Count);
        laneCounts[1] = std::max(0, q2Count);
        laneCounts[2] = std::max(0, q3Count);
        laneChips[0] = q1Chips;
        laneChips[1] = q2Chips;
        laneChips[2] = q3Chips;

        if (ev.seq != lastSeq && ev.seq > 0) {
            lastSeq = ev.seq;
            lastLane = std::clamp(ev.queue_level, 1, 3);
            lastRoute = ev.route;
            laneFlash[lastLane - 1] = 1.0;
            slideOffset = 1.0;
        }
    }

protected:
    void enterEvent(QEnterEvent *event) override {
        cardHovered = true;
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override {
        cardHovered = false;
        QWidget::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QRectF card(1.5, 1.5, width() - 3.0, height() - 3.0);
        QColor borderCol(
            static_cast<int>(227 + (20 - 227) * cardHoverAlpha * 0.45),
            static_cast<int>(234 + (83 - 234) * cardHoverAlpha * 0.45),
            static_cast<int>(230 + (49 - 230) * cardHoverAlpha * 0.45)
        );
        p.setPen(QPen(borderCol, 1.2));
        p.setBrush(QColor("#FFFFFF"));
        p.drawRoundedRect(card, 18, 18);

        QFont tf = p.font();
        tf.setBold(true);
        tf.setPointSize(9);
        p.setFont(tf);
        p.setPen(QColor("#111827"));
        const QString title = "Live 3-Level Multilevel Queue (MLQ)";
        p.drawText(18, 22, title);

        const char *laneNames[3] = {
            "Q1 • VIP Express (P10)",
            "Q2 • Express (P8)",
            "Q3 • Freight (P2)"
        };
        const QColor laneColors[3] = {
            QColor("#145331"),
            QColor("#529E74"),
            QColor("#D97706")
        };
        const QColor laneTints[3] = {
            QColor("#E6F2EC"),
            QColor("#EDF6F1"),
            QColor("#FEF3C7")
        };
        const QColor laneTextDark[3] = {
            QColor("#145331"),
            QColor("#1E6F43"),
            QColor("#92400E")
        };

        double activeFlash = (lastLane >= 1 && lastLane <= 3) ? laneFlash[lastLane - 1] : 0.0;
        if (activeFlash > 0.05 && !lastRoute.isEmpty()) {
            QString evText = QString("Q%1 ENQUEUED  •  %2").arg(lastLane).arg(lastRoute);
            QFont ef = p.font();
            ef.setBold(true);
            ef.setPointSize(7);
            p.setFont(ef);
            int ew = QFontMetrics(ef).horizontalAdvance(evText) + 18;
            QRectF evPill(width() - ew - 18, 8, ew, 18);
            int alpha = static_cast<int>(std::clamp(activeFlash * 1.25, 0.0, 1.0) * 255.0);
            QColor ac = laneColors[lastLane - 1];
            QColor bg = laneTints[lastLane - 1];
            bg.setAlpha(alpha);
            ac.setAlpha(alpha);
            QColor fg = laneTextDark[lastLane - 1];
            fg.setAlpha(alpha);
            p.setPen(QPen(ac, 1.0));
            p.setBrush(bg);
            p.drawRoundedRect(evPill, 9.0, 9.0);
            p.setPen(fg);
            p.drawText(evPill, Qt::AlignCenter, evText);
        }

        double left = 28.0;
        double laneW = std::max(260.0, static_cast<double>(width()) - left - 18.0);
        double startY = 30.0;
        double laneH = 26.0;
        double gap = 5.0;

        p.setPen(QPen(QColor("#DCE5E0"), 1.5, Qt::DashLine));
        p.drawLine(QPointF(17.0, startY + laneH * 0.5),
                   QPointF(17.0, startY + 2.0 * (laneH + gap) + laneH * 0.5));

        for (int i = 0; i < 3; ++i) {
            double ly = startY + i * (laneH + gap);
            QRectF lane(left, ly, laneW, laneH);
            double f = laneFlash[i];

            p.setPen(Qt::NoPen);
            p.setBrush(laneColors[i]);
            p.drawEllipse(QPointF(17.0, ly + laneH * 0.5), 3.6 + 1.4 * f, 3.6 + 1.4 * f);

            QColor bg("#F8FAF9");
            QColor border("#E3EAE6");
            double penW = 1.0;
            if (f > 0.02) {
                QColor tCol = laneTints[i];
                bg = QColor(
                    static_cast<int>(248 + (tCol.red() - 248) * f),
                    static_cast<int>(250 + (tCol.green() - 250) * f),
                    static_cast<int>(249 + (tCol.blue() - 249) * f)
                );
                border = laneColors[i];
                penW = 1.0 + 1.0 * f;
            }
            p.setPen(QPen(border, penW));
            p.setBrush(bg);
            p.drawRoundedRect(lane, 9.0, 9.0);

            QRectF tag(lane.left() + 5.0, lane.top() + 3.5, 148.0, laneH - 7.0);
            p.setPen(Qt::NoPen);
            p.setBrush(laneColors[i]);
            p.drawRoundedRect(tag, 7.0, 7.0);

            QFont bf = p.font();
            bf.setBold(true);
            bf.setPointSize(7);
            p.setFont(bf);
            p.setPen(QColor("#FFFFFF"));
            p.drawText(tag, Qt::AlignCenter, laneNames[i]);

            QString cntTxt = QString::number(laneCounts[i]);
            int cw = std::max(26, QFontMetrics(bf).horizontalAdvance(cntTxt) + 12);
            QRectF cntPill(tag.right() + 7.0, lane.top() + 4.0, cw, laneH - 8.0);
            p.setBrush(laneTints[i]);
            p.setPen(QPen(laneColors[i].lighter(135), 0.9));
            p.drawRoundedRect(cntPill, 7.0, 7.0);
            p.setPen(laneTextDark[i]);
            p.drawText(cntPill, Qt::AlignCenter, cntTxt);

            double chipX = cntPill.right() + 10.0;
            double chipMaxRight = lane.right() - 8.0;
            const auto &chips = laneChips[i];

            if (chips.empty()) {
                QFont ef = p.font();
                ef.setBold(false);
                ef.setPointSize(7);
                p.setFont(ef);
                p.setPen(QColor("#9CA3AF"));
                p.drawText(QRectF(chipX, lane.top(), chipMaxRight - chipX, laneH),
                           Qt::AlignLeft | Qt::AlignVCenter, "Waiting for arrivals");
            } else {
                QFont cf = p.font();
                cf.setPointSize(7);
                int maxDraw = std::min(4, static_cast<int>(chips.size()));
                for (int c = 0; c < maxDraw; ++c) {
                    bool newest = (c == 0 && f > 0.04);
                    cf.setBold(newest || c == 0);
                    p.setFont(cf);
                    QString txt = QFontMetrics(cf).elidedText(chips[static_cast<size_t>(c)], Qt::ElideRight, 155);
                    int chipW = QFontMetrics(cf).horizontalAdvance(txt) + 14;
                    double drawX = chipX;
                    if (newest && slideOffset > 0.01) {
                        drawX -= 10.0 * slideOffset * slideOffset;
                    }
                    if (drawX + chipW > chipMaxRight) break;

                    QRectF chipRect(drawX, lane.top() + 4.0, chipW, laneH - 8.0);
                    p.setPen(QPen(newest ? laneColors[i] : QColor("#D5E0DA"), newest ? 1.2 : 0.9));
                    p.setBrush(newest ? laneTints[i] : QColor("#FFFFFF"));
                    p.drawRoundedRect(chipRect, 6.5, 6.5);
                    p.setPen(newest ? laneTextDark[i] : QColor("#374151"));
                    p.drawText(chipRect, Qt::AlignCenter, txt);
                    chipX += chipW + 6.0;
                }
            }
        }
    }

private:
    void stepAnimation() {
        double dt = std::clamp(frameTimer.restart() / 1000.0, 0.004, 0.05);
        for (int i = 0; i < 3; ++i) {
            laneFlash[i] = std::max(0.0, laneFlash[i] - dt * 1.15);
        }
        slideOffset = std::max(0.0, slideOffset - dt * 3.6);

        double targetHover = cardHovered ? 1.0 : 0.0;
        cardHoverAlpha += (targetHover - cardHoverAlpha) * std::min(1.0, dt * 11.0);
        update();
    }

    int laneCounts[3];
    double laneFlash[3];
    std::vector<QString> laneChips[3];
    quint64 lastSeq;
    int lastLane;
    QString lastRoute;
    double slideOffset;
    bool cardHovered;
    double cardHoverAlpha;
    QElapsedTimer frameTimer;
    QTimer *animTimer;
};

#endif
