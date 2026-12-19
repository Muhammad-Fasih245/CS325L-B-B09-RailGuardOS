#ifndef LRU_CACHE_WIDGET_H
#define LRU_CACHE_WIDGET_H

#include <QWidget>
#include <QPainter>
#include <QPainterPath>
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
        frameClock.start();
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
        double dt = std::clamp(frameClock.restart() / 1000.0, 0.004, 0.05);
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
    QElapsedTimer frameClock;
    QTimer *animTimer;
};

class LruCacheWidget : public QWidget {
    Q_OBJECT

public:
    explicit LruCacheWidget(QWidget *parent = nullptr)
        : QWidget(parent),
          lastSeq(0),
          lastEventHit(true),
          eventFlash(0.0),
          evictFade(0.0),
          slideOffset(0.0),
          cardHovered(false),
          cardHoverAlpha(0.0) {
        for (int i = 0; i < 4; ++i) {
            frames[i] = "";
        }
        setFixedHeight(112);

        frameClock.start();
        animTimer = new QTimer(this);
        animTimer->setInterval(16);
        connect(animTimer, &QTimer::timeout, this, &LruCacheWidget::stepAnimation);
        animTimer->start();
    }

    void syncCache(const std::vector<QString> &snapshot, const CacheEvent &ev) {
        QString prevSlot3 = frames[3];
        for (int i = 0; i < 4; ++i) {
            frames[i] = (i < static_cast<int>(snapshot.size())) ? snapshot[static_cast<size_t>(i)] : "";
        }

        if (ev.seq != lastSeq && ev.seq > 0) {
            lastSeq = ev.seq;
            lastEventRoute = ev.route;
            lastEventHit = ev.hit;
            eventFlash = 1.0;
            slideOffset = 1.0;

            if (!ev.hit && !prevSlot3.isEmpty() && prevSlot3 != ev.route) {
                evictedRoute = prevSlot3;
                evictFade = 1.0;
            }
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
        const QString title = "Live 4-Slot LRU Route Cache";
        p.drawText(18, 25, title);

        int badgeX = 18 + QFontMetrics(tf).horizontalAdvance(title) + 12;
        if (eventFlash > 0.05 && !lastEventRoute.isEmpty()) {
            QString bText = lastEventHit
                                ? QString("HIT → MRU  •  %1").arg(lastEventRoute)
                                : QString("MISS → LOADED  •  %1").arg(lastEventRoute);
            QFont bf = p.font();
            bf.setBold(true);
            bf.setPointSize(7);
            p.setFont(bf);
            int bw = QFontMetrics(bf).horizontalAdvance(bText) + 18;
            QRectF badge(badgeX, 11, bw, 19);
            int alpha = static_cast<int>(std::clamp(eventFlash * 1.35, 0.0, 1.0) * 255.0);
            QColor bg = lastEventHit ? QColor(230, 242, 236, alpha) : QColor(254, 243, 199, alpha);
            QColor fg = lastEventHit ? QColor(20, 83, 49, alpha) : QColor(146, 64, 14, alpha);
            p.setPen(QPen(lastEventHit ? QColor(82, 158, 116, alpha) : QColor(217, 119, 6, alpha), 1.0));
            p.setBrush(bg);
            p.drawRoundedRect(badge, 9.5, 9.5);
            p.setPen(fg);
            p.drawText(badge, Qt::AlignCenter, bText);
        }

        if (evictFade > 0.04 && !evictedRoute.isEmpty()) {
            QFont ef = p.font();
            ef.setBold(true);
            ef.setPointSize(7);
            p.setFont(ef);
            QString eText = QString("EVICT  •  %1").arg(evictedRoute);
            int ew = QFontMetrics(ef).horizontalAdvance(eText) + 18;
            QRectF evPill(width() - ew - 18, 11, ew, 19);
            int a = static_cast<int>(std::clamp(evictFade, 0.0, 1.0) * 255.0);
            p.setPen(QPen(QColor(220, 38, 38, a), 1.0));
            p.setBrush(QColor(254, 242, 242, a));
            p.drawRoundedRect(evPill, 9.5, 9.5);
            p.setPen(QColor(185, 28, 28, a));
            p.drawText(evPill, Qt::AlignCenter, eText);
        }

        double left = 18.0;
        double right = static_cast<double>(width()) - 18.0;
        double arrowGap = 24.0;
        double avail = std::max(280.0, right - left - arrowGap * 3.0);
        double slotW = avail / 4.0;
        double slotY = 40.0;
        double slotH = 56.0;

        static const char *slotTags[4] = {"MRU • Slot 0", "Slot 1", "Slot 2", "LRU • Slot 3"};

        for (int i = 0; i < 4; ++i) {
            double sx = left + i * (slotW + arrowGap);
            if (i == 0 && slideOffset > 0.01) {
                sx -= 12.0 * slideOffset * slideOffset;
            }
            QRectF slot(sx, slotY, slotW, slotH);

            bool empty = frames[i].isEmpty();
            bool pulse0 = (i == 0 && eventFlash > 0.03);

            QColor bg = empty ? QColor("#F8FAF9") : QColor("#FFFFFF");
            QColor stroke = empty ? QColor("#DCE5E0") : QColor("#D5E0DA");
            double penW = 1.2;

            if (pulse0) {
                double f = eventFlash;
                if (lastEventHit) {
                    bg = QColor(
                        static_cast<int>(255 + (230 - 255) * f),
                        static_cast<int>(255 + (242 - 255) * f),
                        static_cast<int>(255 + (236 - 255) * f)
                    );
                    stroke = QColor("#145331");
                    penW = 1.2 + 1.1 * f;
                } else {
                    bg = QColor(
                        static_cast<int>(255 + (254 - 255) * f),
                        static_cast<int>(255 + (243 - 255) * f),
                        static_cast<int>(255 + (199 - 255) * f)
                    );
                    stroke = QColor("#D97706");
                    penW = 1.2 + 1.1 * f;
                }
            }

            p.setPen(QPen(stroke, penW));
            p.setBrush(bg);
            p.drawRoundedRect(slot, 12, 12);

            QFont lf = p.font();
            lf.setBold(true);
            lf.setPointSize(7);
            p.setFont(lf);
            p.setPen(i == 0 ? QColor("#145331") : (i == 3 ? QColor("#6B7280") : QColor("#9CA3AF")));
            p.drawText(slot.adjusted(10, 6, -10, -30), Qt::AlignLeft | Qt::AlignVCenter, slotTags[i]);

            QFont rf = p.font();
            rf.setBold(!empty);
            rf.setPointSize(9);
            p.setFont(rf);
            p.setPen(empty ? QColor("#9CA3AF") : QColor("#111827"));
            QString routeTxt = empty ? "EMPTY" : frames[i];
            QString elided = QFontMetrics(rf).elidedText(routeTxt, Qt::ElideRight, static_cast<int>(slot.width() - 20));
            p.drawText(slot.adjusted(10, 24, -10, -6), Qt::AlignLeft | Qt::AlignVCenter, elided);

            if (i < 3) {
                double ax1 = sx + slotW + 5.0;
                double ax2 = ax1 + arrowGap - 10.0;
                double ay = slotY + slotH * 0.5;
                p.setPen(QPen(QColor("#CBD5D0"), 1.6, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(QPointF(ax1, ay), QPointF(ax2, ay));
                p.drawLine(QPointF(ax2 - 4.0, ay - 3.5), QPointF(ax2, ay));
                p.drawLine(QPointF(ax2 - 4.0, ay + 3.5), QPointF(ax2, ay));
            }
        }
    }

private:
    void stepAnimation() {
        double dt = std::clamp(frameClock.restart() / 1000.0, 0.004, 0.05);
        eventFlash = std::max(0.0, eventFlash - dt * 1.15);
        evictFade = std::max(0.0, evictFade - dt * 0.72);
        slideOffset = std::max(0.0, slideOffset - dt * 3.4);

        double targetHover = cardHovered ? 1.0 : 0.0;
        cardHoverAlpha += (targetHover - cardHoverAlpha) * std::min(1.0, dt * 11.0);
        update();
    }

    QString frames[4];
    quint64 lastSeq;
    QString lastEventRoute;
    bool lastEventHit;
    QString evictedRoute;
    double eventFlash;
    double evictFade;
    double slideOffset;
    bool cardHovered;
    double cardHoverAlpha;
    QElapsedTimer frameClock;
    QTimer *animTimer;
};

#endif
