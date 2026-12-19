#ifndef TRACK_CANVAS_H
#define TRACK_CANVAS_H

#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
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
#include <algorithm>
#include <cmath>
#include "rail_ipc.h"

class TrackCanvas : public QWidget {
    Q_OBJECT

public:
    explicit TrackCanvas(QWidget *parent = nullptr)
        : QWidget(parent),
          emergencyHalt(false),
          queueDepth(0),
          healthyCount(4),
          nextBayCursor(0),
          pulsePhase(0.0),
          flowOffset(0.0),
          signalBlend(0.0),
          cardHovered(false),
          cardHoverAlpha(0.0),
          hoveredTrainIdx(-1),
          hoveredStaged(false),
          stagedHiddenCount(0) {
        for (int i = 0; i < 4; ++i) {
            bayOffline[i] = false;
        }

        setFixedHeight(204);
        setMouseTracking(true);

        frameClock.start();
        animTimer = new QTimer(this);
        animTimer->setInterval(16);
        connect(animTimer, &QTimer::timeout, this, &TrackCanvas::stepAnimation);
        animTimer->start();
    }

    void syncState(bool halted,
                   int queueCount,
                   int healthyPlatforms,
                   const std::vector<TrainPacket> &queued,
                   int offlineMask = -1) {
        emergencyHalt = halted;
        queueDepth = std::max(0, queueCount);
        healthyCount = std::clamp(healthyPlatforms, 0, 4);
        stagedPackets = queued;

        if (offlineMask >= 0) {
            for (int i = 0; i < 4; ++i) {
                bayOffline[i] = ((offlineMask & (1 << i)) != 0);
            }
        } else {
            for (int i = 0; i < 4; ++i) {
                bayOffline[i] = (i >= healthyCount);
            }
        }

        for (auto &t : movingTrains) {
            if (t.xNorm < switchStartNorm() && bayOffline[t.targetBay]) {
                t.targetBay = pickHealthyBay(t.targetBay);
                t.rerouted = true;
            }
        }
    }

    void onTrainCleared(int id, const QString &route, int priority, bool isExpress) {
        double startX = 0.08;
        bool wasStaged = false;
        for (const auto &s : stagedRenderItems) {
            if (s.trainId == id) {
                startX = std::clamp(s.xNorm, 0.06, stopLineNorm() - 0.05);
                wasStaged = true;
                break;
            }
        }

        if (!wasStaged) {
            double minFront = 1.0;
            for (const auto &t : movingTrains) {
                if (t.xNorm < switchStartNorm() && t.xNorm < minFront) {
                    minFront = t.xNorm;
                }
            }
            if (minFront < 0.18) {
                startX = std::max(0.05, minFront - 0.09);
            } else {
                startX = isExpress ? 0.24 : 0.10;
            }
        }

        MovingTrain train;
        train.id = id;
        train.route = route;
        train.priority = priority;
        train.isExpress = isExpress || (priority >= 10);
        train.xNorm = startX;
        train.speed = train.isExpress ? 0.11 : 0.075;
        train.targetBay = pickHealthyBay(-1);
        train.rerouted = hasOfflineBay();
        train.decelerating = false;
        train.overtakeOffset = train.isExpress ? -1.0 : 0.0;
        train.hitRect = QRectF();
        train.screenCenter = QPointF();

        if (movingTrains.size() >= 14) {
            movingTrains.erase(movingTrains.begin());
        }
        movingTrains.push_back(train);
        update();
    }

protected:
    void enterEvent(QEnterEvent *event) override {
        cardHovered = true;
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override {
        cardHovered = false;
        hoveredTrainIdx = -1;
        setCursor(Qt::ArrowCursor);
        QWidget::leaveEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        mousePos = event->position();
        updateHoverHit();
        QWidget::mouseMoveEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QRectF cardRect(1.5, 1.5, width() - 3.0, height() - 3.0);
        QColor borderCol(
            static_cast<int>(227 + (20 - 227) * cardHoverAlpha * 0.45),
            static_cast<int>(234 + (83 - 234) * cardHoverAlpha * 0.45),
            static_cast<int>(230 + (49 - 230) * cardHoverAlpha * 0.45)
        );
        p.setPen(QPen(borderCol, 1.2));
        p.setBrush(QColor("#FFFFFF"));
        p.drawRoundedRect(cardRect, 18, 18);

        drawHeader(p);

        const TrackLayout lay = computeLayout();
        buildStagedRenderList(lay);
        drawStagingZone(p, lay);
        drawTracksAndTurnouts(p, lay);
        drawOfflineBarriers(p, lay);
        drawSemaphore(p, lay);
        drawPlatformBadges(p, lay);

        for (auto &s : stagedRenderItems) {
            drawTrainConsist(p, lay, s.xNorm, 0.0, s.center, 0.0, s.trainId, s.priority,
                             s.isExpress, false, true, s.haltedAtRed, false,
                             0.0, -1, false, s.hitRect);
        }

        for (auto &t : movingTrains) {
            double angleDeg = 0.0;
            t.screenCenter = evalPoseAt(t.xNorm, t.targetBay, t.isExpress, t.overtakeOffset < 0.0, lay, angleDeg);
            bool stopped = emergencyHalt && t.xNorm <= stopLineNorm() + 0.005 && t.speed < 0.015;
            drawTrainConsist(p, lay, t.xNorm, t.speed, t.screenCenter, angleDeg, t.id, t.priority,
                             t.isExpress, t.rerouted, false, stopped, t.decelerating,
                             t.overtakeOffset, t.targetBay, true, t.hitRect);
        }

        drawHoverTooltip(p);
    }

private:
    struct MovingTrain {
        int id;
        QString route;
        int priority;
        bool isExpress;
        double xNorm;
        double speed;
        int targetBay;
        bool rerouted;
        bool decelerating;
        double overtakeOffset;
        QPointF screenCenter;
        QRectF hitRect;
    };

    struct StagedItem {
        int trainId;
        QString route;
        int priority;
        bool isExpress;
        bool haltedAtRed;
        double xNorm;
        QPointF center;
        QRectF hitRect;
    };

    struct TrackLayout {
        double mainStartX;
        double stopLineX;
        double switchStartX;
        double bayStartX;
        double bayEndX;
        double trackWidth;
        double mainY;
        double bayY[4];
    };

    double stopLineNorm() const { return 0.405; }
    double switchStartNorm() const { return 0.465; }
    double bayStartNorm() const { return 0.695; }

    bool hasOfflineBay() const {
        for (int i = 0; i < 4; ++i) {
            if (bayOffline[i]) return true;
        }
        return false;
    }

    int pickHealthyBay(int avoidIdx) {
        for (int step = 0; step < 4; ++step) {
            int candidate = (nextBayCursor + step) % 4;
            if (!bayOffline[candidate] && candidate != avoidIdx) {
                nextBayCursor = (candidate + 1) % 4;
                return candidate;
            }
        }
        for (int i = 0; i < 4; ++i) {
            if (!bayOffline[i]) return i;
        }
        return 0;
    }

    TrackLayout computeLayout() const {
        TrackLayout lay;
        lay.mainStartX = 24.0;
        lay.bayEndX = std::max(280.0, static_cast<double>(width()) - 58.0);
        lay.trackWidth = lay.bayEndX - lay.mainStartX;
        lay.stopLineX = lay.mainStartX + lay.trackWidth * stopLineNorm();
        lay.switchStartX = lay.mainStartX + lay.trackWidth * switchStartNorm();
        lay.bayStartX = lay.mainStartX + lay.trackWidth * bayStartNorm();

        double topY = 58.0;
        double bottomY = static_cast<double>(height()) - 26.0;
        double span = std::max(96.0, bottomY - topY);
        for (int i = 0; i < 4; ++i) {
            lay.bayY[i] = topY + (span * i) / 3.0;
        }
        lay.mainY = (topY + bottomY) * 0.5;
        return lay;
    }

    QPointF cubicPoint(const QPointF &p0, const QPointF &p1,
                       const QPointF &p2, const QPointF &p3, double u) const {
        double m = 1.0 - u;
        return p0 * (m * m * m)
             + p1 * (3.0 * m * m * u)
             + p2 * (3.0 * m * u * u)
             + p3 * (u * u * u);
    }

    QPointF cubicTangent(const QPointF &p0, const QPointF &p1,
                         const QPointF &p2, const QPointF &p3, double u) const {
        double m = 1.0 - u;
        return (p1 - p0) * (3.0 * m * m)
             + (p2 - p1) * (6.0 * m * u)
             + (p3 - p2) * (3.0 * u * u);
    }

    QPointF evalPoseAt(double xNorm, int targetBay, bool isExpress, bool allowOvertake,
                       const TrackLayout &lay, double &angleDeg) const {
        double clampedX = std::clamp(xNorm, 0.0, 1.08);
        double x = lay.mainStartX + clampedX * lay.trackWidth;
        if (clampedX <= switchStartNorm() || targetBay < 0) {
            angleDeg = 0.0;
            double yShift = 0.0;
            if (isExpress && allowOvertake && clampedX < stopLineNorm() - 0.025) {
                yShift = -16.0 * std::max(0.0, 1.0 - std::abs(clampedX - 0.22) / 0.16);
            }
            return QPointF(x, lay.mainY + yShift);
        }
        if (clampedX >= bayStartNorm()) {
            angleDeg = 0.0;
            return QPointF(x, lay.bayY[targetBay]);
        }

        double u = std::clamp((clampedX - switchStartNorm()) / (bayStartNorm() - switchStartNorm()), 0.0, 1.0);
        double cp = (lay.bayStartX - lay.switchStartX) * 0.48;
        QPointF p0(lay.switchStartX, lay.mainY);
        QPointF p1(lay.switchStartX + cp, lay.mainY);
        QPointF p2(lay.bayStartX - cp, lay.bayY[targetBay]);
        QPointF p3(lay.bayStartX, lay.bayY[targetBay]);

        QPointF pos = cubicPoint(p0, p1, p2, p3, u);
        QPointF tan = cubicTangent(p0, p1, p2, p3, u);
        angleDeg = std::atan2(tan.y(), tan.x()) * (180.0 / 3.14159265358979323846);
        return pos;
    }

    void buildStagedRenderList(const TrackLayout &lay) {
        stagedRenderItems.clear();

        std::vector<TrainPacket> waiting;
        waiting.reserve(stagedPackets.size());
        for (const auto &pkt : stagedPackets) {
            bool alreadyMoving = false;
            for (const auto &m : movingTrains) {
                if (m.id == pkt.train_id) {
                    alreadyMoving = true;
                    break;
                }
            }
            if (!alreadyMoving) {
                waiting.push_back(pkt);
            }
        }

        std::stable_sort(waiting.begin(), waiting.end(),
                         [](const TrainPacket &a, const TrainPacket &b) {
                             bool aExp = a.priority >= 10;
                             bool bExp = b.priority >= 10;
                             if (aExp != bExp) return aExp;
                             return a.dwell_sec < b.dwell_sec;
                         });

        double spacing = 74.0;
        double frontX = lay.stopLineX - 36.0;
        for (const auto &m : movingTrains) {
            if (m.xNorm <= stopLineNorm() + 0.005) {
                double mx = lay.mainStartX + m.xNorm * lay.trackWidth;
                frontX = std::min(frontX, mx - spacing);
            }
        }

        int maxShown = std::min(5, static_cast<int>(waiting.size()));
        for (int i = 0; i < maxShown; ++i) {
            double cx = frontX - i * spacing;
            if (cx < lay.mainStartX + 38.0) break;

            const auto &pkt = waiting[static_cast<size_t>(i)];
            bool isExp = pkt.priority >= 10;
            StagedItem item;
            item.trainId = pkt.train_id;
            item.route = QString::fromUtf8(pkt.route);
            item.priority = pkt.priority;
            item.isExpress = isExp;
            item.haltedAtRed = emergencyHalt;
            item.xNorm = (cx - lay.mainStartX) / lay.trackWidth;
            item.center = QPointF(cx, isExp ? (lay.mainY - 9.0) : lay.mainY);
            item.hitRect = QRectF();
            stagedRenderItems.push_back(item);
        }
        stagedHiddenCount = std::max(0, static_cast<int>(waiting.size()) - static_cast<int>(stagedRenderItems.size()));
    }

    void drawHeader(QPainter &p) {
        QFont tf = p.font();
        tf.setBold(true);
        tf.setPointSize(10);
        p.setFont(tf);
        p.setPen(QColor("#111827"));
        const QString titleText = "Live Track & Signal Interlocking";
        p.drawText(20, 26, titleText);

        int badgeX = 20 + QFontMetrics(tf).horizontalAdvance(titleText) + 14;
        QString stateText = emergencyHalt ? "HALT • SIGUSR1" : "GO • SJF ACTIVE";
        QColor stateBg = emergencyHalt ? QColor("#FEF2F2") : QColor("#E6F2EC");
        QColor stateFg = emergencyHalt ? QColor("#DC2626") : QColor("#145331");

        QFont bf = p.font();
        bf.setBold(true);
        bf.setPointSize(8);
        p.setFont(bf);
        QFontMetrics fm(bf);
        int bw = fm.horizontalAdvance(stateText) + 26;
        QRectF pill(badgeX, 11, bw, 20);
        p.setPen(Qt::NoPen);
        p.setBrush(stateBg);
        p.drawRoundedRect(pill, 10, 10);

        p.setBrush(stateFg);
        p.drawEllipse(QPointF(pill.left() + 10, pill.center().y()), 3.5, 3.5);
        p.setPen(stateFg);
        p.drawText(pill.adjusted(16, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, stateText);

        if (hasOfflineBay()) {
            QString rrText = "AUTO-REROUTING";
            int rw = fm.horizontalAdvance(rrText) + 18;
            QRectF rpill(pill.right() + 8, 11, rw, 20);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#FEF3C7"));
            p.drawRoundedRect(rpill, 10, 10);
            p.setPen(QColor("#92400E"));
            p.drawText(rpill, Qt::AlignCenter, rrText);
        }

        int rx = width() - 20;
        auto drawLegendItem = [&](const QString &lbl, const QColor &swatch, bool hatched) {
            int tw = fm.horizontalAdvance(lbl);
            rx -= (18 + tw);
            QRectF sw(rx, 16, 12, 10);
            if (hatched) {
                p.setPen(QPen(QColor("#DC2626"), 1.0));
                p.setBrush(QBrush(QColor("#DC2626"), Qt::BDiagPattern));
            } else {
                p.setPen(QPen(swatch.darker(115), 1.0));
                p.setBrush(swatch);
            }
            p.drawRoundedRect(sw, 3, 3);
            p.setPen(QColor("#6B7280"));
            p.drawText(rx + 16, 11, tw + 4, 20, Qt::AlignVCenter | Qt::AlignLeft, lbl);
            rx -= 12;
        };

        if (width() > 780) {
            drawLegendItem("Offline Bay", QColor("#DC2626"), true);
            drawLegendItem("Freight", QColor("#475569"), false);
            drawLegendItem("Passenger", QColor("#529E74"), false);
            drawLegendItem("Express P10", QColor("#145331"), false);
        }
    }

    void drawStagingZone(QPainter &p, const TrackLayout &lay) {
        QRectF zone(lay.mainStartX - 4, lay.mainY - 50,
                    lay.stopLineX - lay.mainStartX - 8, 88);
        p.setPen(QPen(QColor("#DCE5E0"), 1.1, Qt::DashLine));
        p.setBrush(QColor("#F8FAF9"));
        p.drawRoundedRect(zone, 12, 12);

        QFont f = p.font();
        f.setBold(true);
        f.setPointSize(7);
        p.setFont(f);
        p.setPen(QColor("#6B7280"));
        p.drawText(QRectF(zone.left() + 10, zone.top() + 5, 160, 14),
                   Qt::AlignLeft | Qt::AlignVCenter, "QUEUE STAGING ZONE");

        QString qText = QString("%1 waiting").arg(queueDepth);
        QFontMetrics fm(f);
        int qw = fm.horizontalAdvance(qText) + 14;
        QRectF qPill(zone.right() - qw - 8, zone.top() + 4, qw, 16);
        p.setPen(Qt::NoPen);
        p.setBrush(queueDepth > 0 ? QColor("#FEF3C7") : QColor("#E6F2EC"));
        p.drawRoundedRect(qPill, 8, 8);
        p.setPen(queueDepth > 0 ? QColor("#92400E") : QColor("#145331"));
        p.drawText(qPill, Qt::AlignCenter, qText);

        if (stagedHiddenCount > 0) {
            QString extra = QString("+%1").arg(stagedHiddenCount);
            QRectF ep(zone.left() + 8, lay.mainY + 19, 30, 15);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#E3EAE6"));
            p.drawRoundedRect(ep, 7, 7);
            p.setPen(QColor("#374151"));
            p.drawText(ep, Qt::AlignCenter, extra);
        }
    }

    void drawSleepers(QPainter &p, double x1, double x2, double y, double step) {
        p.setPen(QPen(QColor("#C6D1CC"), 2.0, Qt::SolidLine, Qt::RoundCap));
        for (double x = x1; x <= x2; x += step) {
            p.drawLine(QPointF(x, y - 6.0), QPointF(x, y + 6.0));
        }
    }

    void drawTracksAndTurnouts(QPainter &p, const TrackLayout &lay) {
        p.setPen(QPen(QColor("#DCE5E0"), 17.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(lay.mainStartX, lay.mainY), QPointF(lay.switchStartX, lay.mainY));
        p.setPen(QPen(QColor("#E9EFEC"), 13.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(lay.mainStartX, lay.mainY), QPointF(lay.switchStartX, lay.mainY));
        drawSleepers(p, lay.mainStartX + 6, lay.switchStartX - 4, lay.mainY, 15.0);

        p.setPen(QPen(QColor("#6B7280"), 1.6));
        p.drawLine(QPointF(lay.mainStartX, lay.mainY - 3.2), QPointF(lay.switchStartX, lay.mainY - 3.2));
        p.drawLine(QPointF(lay.mainStartX, lay.mainY + 3.2), QPointF(lay.switchStartX, lay.mainY + 3.2));
        p.setPen(QPen(QColor(255, 255, 255, 165), 0.8));
        p.drawLine(QPointF(lay.mainStartX, lay.mainY - 3.8), QPointF(lay.switchStartX, lay.mainY - 3.8));
        p.drawLine(QPointF(lay.mainStartX, lay.mainY + 2.6), QPointF(lay.switchStartX, lay.mainY + 2.6));

        bool activeBay[4] = {false, false, false, false};
        bool reroutedBay[4] = {false, false, false, false};
        for (const auto &t : movingTrains) {
            if (t.xNorm >= stopLineNorm() - 0.04) {
                activeBay[t.targetBay] = true;
                if (t.rerouted) reroutedBay[t.targetBay] = true;
            }
        }

        double cp = (lay.bayStartX - lay.switchStartX) * 0.48;
        for (int i = 0; i < 4; ++i) {
            double by = lay.bayY[i];
            QPainterPath curve;
            curve.moveTo(lay.switchStartX, lay.mainY);
            curve.cubicTo(lay.switchStartX + cp, lay.mainY,
                          lay.bayStartX - cp, by,
                          lay.bayStartX, by);

            if (bayOffline[i]) {
                p.setPen(QPen(QColor("#FEE2E2"), 10.0, Qt::SolidLine, Qt::RoundCap));
                p.drawPath(curve);
                p.setPen(QPen(QColor("#F87171"), 1.6, Qt::DashLine));
                p.drawPath(curve);
            } else {
                QColor bedCol = activeBay[i]
                                    ? (reroutedBay[i] ? QColor("#FEF3C7") : QColor("#E6F2EC"))
                                    : QColor("#E9EFEC");
                p.setPen(QPen(QColor("#DCE5E0"), 12.0, Qt::SolidLine, Qt::RoundCap));
                p.drawPath(curve);
                p.setPen(QPen(bedCol, 9.0, Qt::SolidLine, Qt::RoundCap));
                p.drawPath(curve);

                QColor railCol = activeBay[i]
                                     ? (reroutedBay[i] ? QColor("#D97706") : QColor("#1E6F43"))
                                     : QColor("#9CA3AF");
                p.setPen(QPen(railCol, activeBay[i] ? 2.4 : 1.7, Qt::SolidLine, Qt::RoundCap));
                p.drawPath(curve);

                if (activeBay[i]) {
                    QPen flowPen(reroutedBay[i] ? QColor("#F59E0B") : QColor("#86EFAC"),
                                 1.4, Qt::DashLine, Qt::RoundCap);
                    flowPen.setDashPattern({5.0, 7.0});
                    flowPen.setDashOffset(-flowOffset);
                    p.setPen(flowPen);
                    p.drawPath(curve);
                }
            }

            p.setPen(QPen(bayOffline[i] ? QColor("#FEE2E2") : QColor("#DCE5E0"), 14.0, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(lay.bayStartX, by), QPointF(lay.bayEndX, by));
            p.setPen(QPen(bayOffline[i] ? QColor("#FEF2F2") : QColor("#E9EFEC"), 11.0, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(lay.bayStartX, by), QPointF(lay.bayEndX, by));
            if (!bayOffline[i]) {
                drawSleepers(p, lay.bayStartX + 8, lay.bayEndX - 8, by, 15.0);
            }

            QColor bayRail = bayOffline[i]
                                 ? QColor("#FCA5A5")
                                 : (activeBay[i] ? (reroutedBay[i] ? QColor("#D97706") : QColor("#1E6F43"))
                                                 : QColor("#6B7280"));
            p.setPen(QPen(bayRail, activeBay[i] ? 1.8 : 1.4));
            p.drawLine(QPointF(lay.bayStartX, by - 3.0), QPointF(lay.bayEndX, by - 3.0));
            p.drawLine(QPointF(lay.bayStartX, by + 3.0), QPointF(lay.bayEndX, by + 3.0));
            if (!bayOffline[i]) {
                QPen healthyFlow(QColor(82, 158, 116, activeBay[i] ? 150 : 65), 1.0, Qt::DashLine);
                healthyFlow.setDashPattern({4.0, 9.0});
                healthyFlow.setDashOffset(-flowOffset * (emergencyHalt ? 0.0 : 0.7));
                p.setPen(healthyFlow);
                p.drawLine(QPointF(lay.bayStartX + 6, by), QPointF(lay.bayEndX - 6, by));
            }
        }

        p.setPen(QPen(QColor("#FFFFFF"), 1.6));
        p.setBrush(QColor("#145331"));
        p.drawEllipse(QPointF(lay.switchStartX, lay.mainY), 4.6, 4.6);
    }

    void drawOfflineBarriers(QPainter &p, const TrackLayout &lay) {
        QFont f = p.font();
        f.setBold(true);
        f.setPointSize(7);
        p.setFont(f);

        for (int i = 0; i < 4; ++i) {
            if (!bayOffline[i]) continue;
            double bw = std::max(72.0, (lay.bayEndX - lay.bayStartX) * 0.78);
            double bx = lay.bayStartX + ((lay.bayEndX - lay.bayStartX) - bw) * 0.5;
            QRectF barrier(bx, lay.bayY[i] - 10.0, bw, 20.0);

            p.setPen(QPen(QColor("#DC2626"), 1.2));
            p.setBrush(QColor("#FEE2E2"));
            p.drawRoundedRect(barrier, 6, 6);

            p.save();
            QPainterPath clip;
            clip.addRoundedRect(barrier, 6, 6);
            p.setClipPath(clip);
            p.setBrush(QBrush(QColor(220, 38, 38, 120), Qt::BDiagPattern));
            p.setPen(Qt::NoPen);
            p.drawRect(barrier);
            p.restore();

            QRectF tag(barrier.center().x() - 26, barrier.center().y() - 7, 52, 14);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#FFFFFF"));
            p.drawRoundedRect(tag, 5, 5);
            p.setPen(QColor("#B91C1C"));
            p.drawText(tag, Qt::AlignCenter, "OFFLINE");
        }
    }

    void drawSemaphore(QPainter &p, const TrackLayout &lay) {
        double sx = lay.stopLineX;
        double my = lay.mainY;

        QColor stopCol = emergencyHalt ? QColor("#DC2626") : QColor("#CBD5D0");
        p.setPen(QPen(stopCol, emergencyHalt ? 2.8 : 2.0, Qt::DashLine));
        p.drawLine(QPointF(sx, my - 22), QPointF(sx, my + 22));

        double mastX = sx + 8.0;
        double headBottomY = my - 18.0;
        double headTopY = headBottomY - 36.0;
        p.setPen(QPen(QColor("#374151"), 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(mastX, my - 8.0), QPointF(mastX, headBottomY));
        p.setBrush(QColor("#374151"));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(mastX - 6, my - 11, 12, 4), 2, 2);

        QRectF head(mastX - 9.0, headTopY, 18.0, 36.0);
        p.setPen(QPen(QColor("#111827"), 1.2));
        p.setBrush(QColor("#1F2937"));
        p.drawRoundedRect(head, 8, 8);

        QPointF redCenter(mastX, headTopY + 10.0);
        QPointF greenCenter(mastX, headTopY + 26.0);
        double redAlpha = signalBlend;
        double greenAlpha = 1.0 - signalBlend;

        if (redAlpha > 0.15) {
            double pulse = 0.5 + 0.5 * std::sin(pulsePhase * 4.2);
            double rRadius = 9.0 + pulse * 9.0;
            QColor ringCol(220, 38, 38, static_cast<int>((110 - pulse * 75) * redAlpha));
            p.setPen(QPen(ringCol, 1.8));
            p.setBrush(QColor(220, 38, 38, static_cast<int>(38 * redAlpha)));
            p.drawEllipse(redCenter, rRadius, rRadius);
        }

        QColor redLens(
            static_cast<int>(75 + (239 - 75) * redAlpha),
            static_cast<int>(85 + (68 - 85) * redAlpha),
            static_cast<int>(99 + (68 - 99) * redAlpha)
        );
        if (redAlpha > 0.25) {
            QRadialGradient glow(redCenter, 10.0);
            glow.setColorAt(0.0, QColor(239, 68, 68, static_cast<int>(130 * redAlpha)));
            glow.setColorAt(1.0, QColor(239, 68, 68, 0));
            p.setPen(Qt::NoPen);
            p.setBrush(glow);
            p.drawEllipse(redCenter, 10.0, 10.0);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(redLens);
        p.drawEllipse(redCenter, 5.2, 5.2);

        QColor greenLens(
            static_cast<int>(75 + (34 - 75) * greenAlpha),
            static_cast<int>(85 + (197 - 85) * greenAlpha),
            static_cast<int>(99 + (94 - 99) * greenAlpha)
        );
        if (greenAlpha > 0.25) {
            QRadialGradient glow(greenCenter, 10.0);
            glow.setColorAt(0.0, QColor(34, 197, 94, static_cast<int>(120 * greenAlpha)));
            glow.setColorAt(1.0, QColor(34, 197, 94, 0));
            p.setPen(Qt::NoPen);
            p.setBrush(glow);
            p.drawEllipse(greenCenter, 10.0, 10.0);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(greenLens);
        p.drawEllipse(greenCenter, 5.2, 5.2);

        QString lbl = emergencyHalt ? "HALT" : "GO";
        QRectF lblPill(mastX + 14.0, headTopY + 9.0, 38.0, 18.0);
        p.setPen(QPen(emergencyHalt ? QColor("#DC2626") : QColor("#145331"), 1.1));
        p.setBrush(emergencyHalt ? QColor("#FEF2F2") : QColor("#E6F2EC"));
        p.drawRoundedRect(lblPill, 9, 9);

        QFont lf = p.font();
        lf.setBold(true);
        lf.setPointSize(7);
        p.setFont(lf);
        p.setPen(emergencyHalt ? QColor("#B91C1C") : QColor("#145331"));
        p.drawText(lblPill, Qt::AlignCenter, lbl);
    }

    void drawPlatformBadges(QPainter &p, const TrackLayout &lay) {
        QFont f = p.font();
        f.setBold(true);
        f.setPointSize(8);
        p.setFont(f);

        for (int i = 0; i < 4; ++i) {
            QRectF badge(lay.bayEndX + 8.0, lay.bayY[i] - 11.0, 34.0, 22.0);
            bool off = bayOffline[i];
            p.setPen(QPen(off ? QColor("#DC2626") : QColor("#CBE0D5"), 1.2));
            p.setBrush(off ? QColor("#FEF2F2") : QColor("#E6F2EC"));
            p.drawRoundedRect(badge, 8, 8);
            p.setPen(off ? QColor("#B91C1C") : QColor("#145331"));
            p.drawText(badge, Qt::AlignCenter, QString("P%1").arg(i + 1));
        }
    }

    void drawCoachBody(QPainter &p, const QPointF &pos, double angleDeg, double cw, double ch,
                       bool isExpress, bool isFreight, bool rerouted, bool drawTail) {
        p.save();
        p.translate(pos);
        p.rotate(angleDeg);

        QRectF body(-cw / 2.0, -ch / 2.0, cw, ch);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(17, 24, 39, 24));
        p.drawRoundedRect(body.translated(0.0, 2.0), 3.0, 3.0);

        p.setBrush(QColor("#1F2937"));
        p.drawEllipse(QPointF(-cw * 0.28, ch / 2.0 - 0.3), 2.0, 2.0);
        p.drawEllipse(QPointF(cw * 0.28, ch / 2.0 - 0.3), 2.0, 2.0);

        if (isFreight) {
            p.setPen(QPen(QColor("#334155"), 1.0));
            p.setBrush(QColor("#64748B"));
            p.drawRoundedRect(body.adjusted(0, 1.5, 0, 0), 2.5, 2.5);
            p.setPen(QPen(QColor("#475569"), 0.8));
            for (double rx = -cw * 0.25; rx <= cw * 0.25; rx += cw * 0.25) {
                p.drawLine(QPointF(rx, body.top() + 2.5), QPointF(rx, body.bottom() - 1.5));
            }
        } else if (isExpress) {
            p.setPen(QPen(QColor("#0F3D24"), 1.0));
            p.setBrush(QColor("#145331"));
            p.drawRoundedRect(body, 3.2, 3.2);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#D97706"));
            p.drawRect(QRectF(body.left() + 1.0, body.bottom() - 3.6, cw - 2.0, 1.6));
            p.setBrush(QColor(209, 250, 229, 200));
            p.drawRoundedRect(QRectF(body.left() + 2.6, body.top() + 2.6, 5.2, 3.6), 1.0, 1.0);
            p.drawRoundedRect(QRectF(body.right() - 7.8, body.top() + 2.6, 5.2, 3.6), 1.0, 1.0);
        } else {
            p.setPen(QPen(rerouted ? QColor("#D97706") : QColor("#529E74"), 1.0));
            p.setBrush(QColor("#F8FAF9"));
            p.drawRoundedRect(body, 3.2, 3.2);
            p.setPen(Qt::NoPen);
            p.setBrush(rerouted ? QColor("#D97706") : QColor("#1E6F43"));
            p.drawRect(QRectF(body.left() + 1.0, body.bottom() - 3.4, cw - 2.0, 1.5));
            p.setBrush(QColor("#334155"));
            p.drawRoundedRect(QRectF(body.left() + 2.6, body.top() + 2.6, 5.4, 3.4), 1.0, 1.0);
            p.drawRoundedRect(QRectF(body.right() - 8.0, body.top() + 2.6, 5.4, 3.4), 1.0, 1.0);
        }

        if (drawTail) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(239, 68, 68, 190));
            p.drawEllipse(QPointF(body.left() + 0.5, 0.0), 1.8, 1.8);
        }
        p.restore();
    }

    void drawTrainConsist(QPainter &p,
                          const TrackLayout &lay,
                          double xNorm,
                          double speed,
                          const QPointF &locoCenter,
                          double angleDeg,
                          int trainId,
                          int priority,
                          bool isExpress,
                          bool rerouted,
                          bool staged,
                          bool halted,
                          bool decelerating,
                          double overtakeOffset,
                          int targetBay,
                          bool isMoving,
                          QRectF &outHitRect) {
        bool isFreight = (!isExpress && priority <= 2);
        int coachCount = isExpress ? 2 : 1;
        double locoW = isExpress ? 32.0 : (isFreight ? 25.0 : 28.0);
        double locoH = isExpress ? 15.0 : (isFreight ? 13.0 : 14.0);
        double coachW = isExpress ? 17.0 : (isFreight ? 17.0 : 19.0);
        double coachH = isExpress ? 12.5 : (isFreight ? 11.0 : 12.0);
        double gapPx = 3.5;

        double spanPx = locoW * 0.5 + coachCount * (coachW + gapPx);
        outHitRect = QRectF(locoCenter.x() - spanPx, locoCenter.y() - 12.0,
                            spanPx + locoW * 0.6, 24.0);

        if (isMoving && isExpress && speed > 0.08 && !halted) {
            p.save();
            p.translate(locoCenter);
            p.rotate(angleDeg);
            p.setPen(QPen(QColor(82, 158, 116, 110), 1.2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(-spanPx - 12.0, -4.0), QPointF(-spanPx - 3.0, -4.0));
            p.drawLine(QPointF(-spanPx - 16.0, 2.0), QPointF(-spanPx - 5.0, 2.0));
            p.restore();
        }

        for (int c = coachCount; c >= 1; --c) {
            double distPx = locoW * 0.5 + (c - 0.5) * coachW + c * gapPx;
            double coachAng = angleDeg;
            QPointF coachPos;
            if (isMoving && targetBay >= 0) {
                double dxNorm = distPx / std::max(120.0, lay.trackWidth);
                coachPos = evalPoseAt(xNorm - dxNorm, targetBay, isExpress, overtakeOffset < 0.0, lay, coachAng);
            } else {
                coachPos = QPointF(locoCenter.x() - distPx, locoCenter.y());
            }

            p.setPen(QPen(QColor("#374151"), 1.6));
            double prevDist = (c == 1) ? (locoW * 0.45) : (locoW * 0.5 + (c - 1.5) * coachW + (c - 1) * gapPx);
            QPointF prevPos;
            if (isMoving && targetBay >= 0) {
                double pa = 0.0;
                prevPos = evalPoseAt(xNorm - prevDist / std::max(120.0, lay.trackWidth),
                                     targetBay, isExpress, overtakeOffset < 0.0, lay, pa);
            } else {
                prevPos = QPointF(locoCenter.x() - prevDist, locoCenter.y());
            }
            p.drawLine(coachPos, prevPos);

            drawCoachBody(p, coachPos, coachAng, coachW, coachH,
                          isExpress, isFreight, rerouted, (c == coachCount));
        }

        p.save();
        p.translate(locoCenter);
        p.rotate(angleDeg);

        if (!halted && (!staged || isExpress)) {
            QLinearGradient beam(locoW * 0.45, 0.0, locoW * 0.45 + 28.0, 0.0);
            beam.setColorAt(0.0, QColor(254, 243, 199, 155));
            beam.setColorAt(1.0, QColor(254, 243, 199, 0));
            QPainterPath cone;
            cone.moveTo(locoW * 0.45, -2.5);
            cone.lineTo(locoW * 0.45 + 28.0, -9.5);
            cone.lineTo(locoW * 0.45 + 28.0, 9.5);
            cone.lineTo(locoW * 0.45, 2.5);
            cone.closeSubpath();
            p.setPen(Qt::NoPen);
            p.setBrush(beam);
            p.drawPath(cone);
        }

        if (decelerating || halted) {
            double puffAlpha = halted ? (0.45 + 0.35 * std::sin(pulsePhase * 5.0)) : 0.75;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(156, 163, 175, static_cast<int>(105 * puffAlpha)));
            p.drawEllipse(QPointF(locoW * 0.12, locoH * 0.5 + 1.5), 3.0, 2.4);
            p.drawEllipse(QPointF(-locoW * 0.18, locoH * 0.5 + 2.0), 3.8, 2.6);
        }

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(17, 24, 39, 30));
        QPainterPath shadow;
        shadow.moveTo(-locoW * 0.5, -locoH * 0.5 + 2.0);
        shadow.lineTo(locoW * 0.25, -locoH * 0.5 + 2.0);
        shadow.quadTo(locoW * 0.56, -locoH * 0.35 + 2.0, locoW * 0.56, 2.0);
        shadow.quadTo(locoW * 0.56, locoH * 0.5 + 2.0, locoW * 0.32, locoH * 0.5 + 2.0);
        shadow.lineTo(-locoW * 0.5, locoH * 0.5 + 2.0);
        shadow.closeSubpath();
        p.drawPath(shadow);

        p.setBrush(QColor("#1F2937"));
        p.drawEllipse(QPointF(-locoW * 0.26, locoH * 0.5 - 0.3), 2.3, 2.3);
        p.drawEllipse(QPointF(locoW * 0.22, locoH * 0.5 - 0.3), 2.3, 2.3);

        QPainterPath cab;
        cab.moveTo(-locoW * 0.5, -locoH * 0.5);
        cab.lineTo(locoW * 0.20, -locoH * 0.5);
        cab.quadTo(locoW * 0.56, -locoH * 0.38, locoW * 0.56, 0.2);
        cab.quadTo(locoW * 0.56, locoH * 0.5, locoW * 0.32, locoH * 0.5);
        cab.lineTo(-locoW * 0.5, locoH * 0.5);
        cab.closeSubpath();

        QColor bodyFill = isExpress ? QColor("#145331")
                                    : (isFreight ? QColor("#334155") : QColor("#1E6F43"));
        QColor bodyBorder = halted ? QColor("#DC2626")
                                   : (rerouted ? QColor("#D97706")
                                               : (isExpress ? QColor("#0B351E") : QColor("#1F2937")));
        p.setPen(QPen(bodyBorder, halted ? 1.5 : 1.0));
        p.setBrush(bodyFill);
        p.drawPath(cab);

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 60));
        p.drawRoundedRect(QRectF(-locoW * 0.38, -locoH * 0.42, locoW * 0.42, 2.2), 1.0, 1.0);

        QPainterPath windshield;
        windshield.moveTo(locoW * 0.14, -locoH * 0.34);
        windshield.lineTo(locoW * 0.34, -locoH * 0.24);
        windshield.lineTo(locoW * 0.42, 0.0);
        windshield.lineTo(locoW * 0.14, 0.0);
        windshield.closeSubpath();
        p.setBrush(QColor(224, 242, 254, 220));
        p.drawPath(windshield);

        QColor noseStripe = isExpress ? QColor("#F59E0B")
                                      : (rerouted ? QColor("#D97706")
                                                  : (isFreight ? QColor("#94A3B8") : QColor("#A7F3D0")));
        p.setBrush(noseStripe);
        p.drawRoundedRect(QRectF(locoW * 0.30, locoH * 0.14, locoW * 0.22, 2.6), 1.0, 1.0);

        if (!halted) {
            p.setBrush(QColor("#FEF3C7"));
            p.drawEllipse(QPointF(locoW * 0.48, 0.0), 1.8, 1.8);
        } else {
            p.setBrush(QColor("#EF4444"));
            p.drawEllipse(QPointF(-locoW * 0.44, -locoH * 0.38), 2.5, 2.5);
        }

        if (isExpress) {
            QRectF pTag(-locoW * 0.44, -3.4, 17.5, 9.0);
            p.setBrush(QColor("#FFFFFF"));
            p.drawRoundedRect(pTag, 3.0, 3.0);
            QFont pf = p.font();
            pf.setBold(true);
            pf.setPointSize(5);
            p.setFont(pf);
            p.setPen(QColor("#145331"));
            p.drawText(pTag, Qt::AlignCenter, QString("P%1").arg(priority));
        }

        p.restore();

        QFont idf = p.font();
        idf.setBold(true);
        idf.setPointSize(6);
        p.setFont(idf);
        QString idTxt = QString("TR-%1").arg(trainId);
        int tw = QFontMetrics(idf).horizontalAdvance(idTxt) + 8;
        QRectF idPill(locoCenter.x() - tw * 0.5, locoCenter.y() - locoH * 0.5 - 12.5, tw, 11.5);
        p.setPen(QPen(halted ? QColor("#DC2626") : (isExpress ? QColor("#145331") : QColor("#CBD5D0")), 0.8));
        p.setBrush(isExpress ? QColor("#E6F2EC") : QColor(255, 255, 255, 238));
        p.drawRoundedRect(idPill, 4.5, 4.5);
        p.setPen(halted ? QColor("#B91C1C") : (isExpress ? QColor("#145331") : QColor("#374151")));
        p.drawText(idPill, Qt::AlignCenter, idTxt);
    }

    void drawHoverTooltip(QPainter &p) {
        if (hoveredTrainIdx < 0) return;

        QString line1;
        QString line2;
        QPointF anchor;
        QColor accent("#145331");

        if (hoveredStaged) {
            if (hoveredTrainIdx >= static_cast<int>(stagedRenderItems.size())) return;
            const auto &s = stagedRenderItems[static_cast<size_t>(hoveredTrainIdx)];
            line1 = QString("TR-%1  •  P%2%3")
                        .arg(s.trainId)
                        .arg(s.priority)
                        .arg(s.isExpress ? " Express" : (s.priority <= 2 ? " Freight" : ""));
            line2 = QString("%1  •  %2").arg(s.route, s.haltedAtRed ? "HELD AT RED" : "WAITING");
            anchor = s.center;
            accent = s.haltedAtRed ? QColor("#DC2626") : (s.isExpress ? QColor("#145331") : QColor("#529E74"));
        } else {
            if (hoveredTrainIdx >= static_cast<int>(movingTrains.size())) return;
            const auto &t = movingTrains[static_cast<size_t>(hoveredTrainIdx)];
            bool stopped = emergencyHalt && t.xNorm <= stopLineNorm() + 0.005 && t.speed < 0.015;
            QString state = stopped
                                ? "HELD AT RED"
                                : (t.rerouted ? QString("REROUTED → P%1").arg(t.targetBay + 1)
                                              : QString("MOVING → P%1").arg(t.targetBay + 1));
            line1 = QString("TR-%1  •  P%2%3")
                        .arg(t.id)
                        .arg(t.priority)
                        .arg(t.isExpress ? " Express" : (t.priority <= 2 ? " Freight" : ""));
            line2 = QString("%1  •  %2").arg(t.route, state);
            anchor = t.screenCenter;
            accent = stopped ? QColor("#DC2626") : (t.rerouted ? QColor("#D97706") : QColor("#145331"));
        }

        QFont hf = p.font();
        hf.setBold(true);
        hf.setPointSize(8);
        QFont df = p.font();
        df.setBold(false);
        df.setPointSize(7);
        int tipW = std::max(QFontMetrics(hf).horizontalAdvance(line1),
                            QFontMetrics(df).horizontalAdvance(line2)) + 22;
        tipW = std::clamp(tipW, 140, 270);
        int tipH = 38;

        double tx = std::clamp(anchor.x() - tipW * 0.5, 12.0, static_cast<double>(width() - tipW - 12));
        double ty = anchor.y() - tipH - 22.0;
        if (ty < 34.0) ty = anchor.y() + 18.0;

        QRectF box(tx, ty, tipW, tipH);
        p.setPen(QPen(accent, 1.3));
        p.setBrush(QColor(255, 255, 255, 248));
        p.drawRoundedRect(box, 9, 9);

        p.setFont(hf);
        p.setPen(accent);
        p.drawText(box.adjusted(10, 4, -10, -18), Qt::AlignLeft | Qt::AlignVCenter, line1);

        p.setFont(df);
        p.setPen(QColor("#374151"));
        p.drawText(box.adjusted(10, 19, -10, -4), Qt::AlignLeft | Qt::AlignVCenter, line2);
    }

    void updateHoverHit() {
        int found = -1;
        bool isStaged = false;

        for (int i = static_cast<int>(movingTrains.size()) - 1; i >= 0; --i) {
            if (movingTrains[static_cast<size_t>(i)].hitRect.adjusted(-4, -4, 4, 4).contains(mousePos)) {
                found = i;
                isStaged = false;
                break;
            }
        }
        if (found < 0) {
            for (int i = static_cast<int>(stagedRenderItems.size()) - 1; i >= 0; --i) {
                if (stagedRenderItems[static_cast<size_t>(i)].hitRect.adjusted(-4, -4, 4, 4).contains(mousePos)) {
                    found = i;
                    isStaged = true;
                    break;
                }
            }
        }

        hoveredTrainIdx = found;
        hoveredStaged = isStaged;
        setCursor(found >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }

    void stepAnimation() {
        double dt = std::clamp(frameClock.restart() / 1000.0, 0.004, 0.05);
        pulsePhase += dt;
        flowOffset = std::fmod(flowOffset + dt * (emergencyHalt ? 0.0 : 28.0), 24.0);

        double targetSig = emergencyHalt ? 1.0 : 0.0;
        signalBlend += (targetSig - signalBlend) * std::min(1.0, dt * 10.0);

        double cardTarget = cardHovered ? 1.0 : 0.0;
        cardHoverAlpha += (cardTarget - cardHoverAlpha) * std::min(1.0, dt * 10.0);

        double stopNorm = stopLineNorm() - 0.05;
        double minGapNorm = (width() > 0) ? (84.0 / std::max(300.0, static_cast<double>(width()))) : 0.09;

        for (size_t i = 0; i < movingTrains.size(); ++i) {
            MovingTrain &t = movingTrains[i];
            double cruise = t.isExpress ? 0.145 : (t.priority <= 2 ? 0.09 : 0.108);
            double targetSpeed = cruise;

            if (emergencyHalt && t.xNorm <= stopNorm + 0.025) {
                double distToStop = stopNorm - t.xNorm;
                for (size_t j = 0; j < movingTrains.size(); ++j) {
                    if (i == j) continue;
                    const MovingTrain &other = movingTrains[j];
                    if (other.xNorm > t.xNorm && other.xNorm <= stopNorm + 0.03) {
                        distToStop = std::min(distToStop, other.xNorm - t.xNorm - minGapNorm);
                    }
                }
                if (distToStop <= 0.005) {
                    targetSpeed = 0.0;
                } else if (distToStop < 0.10) {
                    targetSpeed = cruise * (distToStop / 0.10);
                }
            }

            t.decelerating = (targetSpeed < t.speed - 0.006);
            double accel = (targetSpeed < t.speed) ? 4.8 : 2.8;
            t.speed += (targetSpeed - t.speed) * std::min(1.0, dt * accel);
            if (t.speed < 0.002 && targetSpeed == 0.0) t.speed = 0.0;

            double nextX = t.xNorm + t.speed * dt;
            if (emergencyHalt && t.xNorm <= stopNorm + 0.025 && nextX > stopNorm) {
                nextX = stopNorm;
                t.speed = 0.0;
            }
            t.xNorm = nextX;
        }

        movingTrains.erase(
            std::remove_if(movingTrains.begin(), movingTrains.end(),
                           [](const MovingTrain &t) { return t.xNorm > 1.09; }),
            movingTrains.end());

        if (hoveredTrainIdx >= 0) {
            updateHoverHit();
        }
        update();
    }

    bool emergencyHalt;
    int queueDepth;
    int healthyCount;
    bool bayOffline[4];
    int nextBayCursor;

    std::vector<TrainPacket> stagedPackets;
    std::vector<StagedItem> stagedRenderItems;
    std::vector<MovingTrain> movingTrains;

    double pulsePhase;
    double flowOffset;
    double signalBlend;
    bool cardHovered;
    double cardHoverAlpha;
    int hoveredTrainIdx;
    bool hoveredStaged;
    int stagedHiddenCount;
    QPointF mousePos;

    QElapsedTimer frameClock;
    QTimer *animTimer;
};

#endif
