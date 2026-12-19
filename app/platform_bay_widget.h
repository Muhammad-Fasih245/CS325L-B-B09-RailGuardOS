#ifndef PLATFORM_BAY_WIDGET_H
#define PLATFORM_BAY_WIDGET_H

#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QFontMetrics>
#include <QColor>
#include <QTimer>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QEnterEvent>
#include <algorithm>
#include <cmath>
#include "bubble_widgets.h"
#include "platforms_engine.h"

class PlatformBayWidget : public QWidget {
    Q_OBJECT

public:
    explicit PlatformBayWidget(int index, QWidget *parent = nullptr)
        : QWidget(parent),
          bayIndex(index),
          isOccupied(false),
          isOffline(false),
          departing(false),
          currentTrainId(0),
          currentPid(-1),
          servedCount(0),
          totalServedCount(0),
          trainPos(0.0),
          targetPos(0.0),
          boardingProgress(0.0),
          loadRatio(0.0),
          pulsePhase(0.0),
          cardHovered(false),
          cardHoverAlpha(0.0) {
        setMinimumHeight(196);
        setMinimumHeight(232);
        setMouseTracking(true);

        faultBtn = new PillActionButton("!", "Simulate Fault", PillActionButton::OutlineWhite, this);
        faultBtn->setMinimumHeight(30);
        connect(faultBtn, &QPushButton::clicked, this, [this]() {
            emit faultToggleRequested(bayIndex);
        });

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(16, 12, 16, 13);
        outer->addStretch(1);

        auto *bottom = new QHBoxLayout();
        bottom->addStretch(1);
        bottom->addWidget(faultBtn);
        outer->addLayout(bottom);

        frameClock.start();
        animTimer = new QTimer(this);
        animTimer->setInterval(16);
        connect(animTimer, &QTimer::timeout, this, &PlatformBayWidget::stepAnimation);
        animTimer->start();
    }

    void syncSlot(const PlatformSlot &slot, int totalServed) {
        bool wasOccupied = isOccupied;
        bool wasOffline = isOffline;
        int prevTrainId = currentTrainId;

        isOffline = slot.offline;
        isOccupied = !slot.offline && slot.occupied;
        servedCount = std::max(0, slot.served_count);
        totalServedCount = std::max(0, totalServed);

        if (isOffline) {
            departing = false;
            trainPos = -0.35;
            boardingProgress = 0.0;
            if (!wasOffline) {
                faultBtn->setVariant(PillActionButton::PrimaryGreen);
                faultBtn->setIconText("✓");
                faultBtn->setLabelText("Restore Online");
            }
        } else {
            if (wasOffline) {
                faultBtn->setVariant(PillActionButton::OutlineWhite);
                faultBtn->setIconText("!");
                faultBtn->setLabelText("Simulate Fault");
            }

            if (isOccupied) {
                if (!wasOccupied || slot.train_id != prevTrainId) {
                    trainPos = -0.22;
                    boardingProgress = 0.0;
                }
                departing = false;
                targetPos = 0.50;
                currentTrainId = slot.train_id;
                currentRoute = slot.route;
                currentPid = static_cast<int>(slot.worker_pid);
            } else if (wasOccupied && !departing) {
                departing = true;
                targetPos = 1.32;
            }
        }
    }

signals:
    void faultToggleRequested(int index);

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

        QRectF r(1.5, 1.5, width() - 3.0, height() - 3.0);
        if (isOffline) {
            double pulse = 0.5 + 0.5 * std::sin(pulsePhase * 3.8);
            QColor borderCol(
                static_cast<int>(220 + 20 * pulse),
                static_cast<int>(38 + 30 * pulse),
                static_cast<int>(38 + 30 * pulse)
            );
            p.setPen(QPen(borderCol, 1.5));
            p.setBrush(QColor("#FFF8F8"));
            p.drawRoundedRect(r, 18, 18);

            p.save();
            QPainterPath clip;
            clip.addRoundedRect(r, 18, 18);
            p.setClipPath(clip);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(220, 38, 38, static_cast<int>(150 + 85 * pulse)));
            p.drawRect(QRectF(r.left(), r.top(), 5.5, r.height()));
            p.restore();
        } else {
            QColor borderCol(
                static_cast<int>(227 + (20 - 227) * cardHoverAlpha * 0.45),
                static_cast<int>(234 + (83 - 234) * cardHoverAlpha * 0.45),
                static_cast<int>(230 + (49 - 230) * cardHoverAlpha * 0.45)
            );
            p.setPen(QPen(borderCol, 1.2));
            p.setBrush(QColor("#FFFFFF"));
            p.drawRoundedRect(r, 18, 18);
        }

        drawTopHeader(p);
        drawSchematicBay(p);
        drawCaptionAndLoadBar(p);
    }

private:
    void drawTopHeader(QPainter &p) {
        QFont tf = p.font();
        tf.setBold(true);
        tf.setPointSize(9);
        p.setFont(tf);
        p.setPen(isOffline ? QColor("#991B1B") : QColor("#374151"));
        p.drawText(QRectF(18, 13, 120, 22), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("PLATFORM %1").arg(bayIndex + 1));

        QString badgeText = isOffline ? "OFFLINE" : (isOccupied ? "BOARDING" : "FREE");
        QColor badgeBg = isOffline ? QColor("#FEF2F2") : (isOccupied ? QColor("#FEF3C7") : QColor("#E6F2EC"));
        QColor badgeFg = isOffline ? QColor("#B91C1C") : (isOccupied ? QColor("#92400E") : QColor("#145331"));
        QColor dotCol = isOffline ? QColor("#DC2626") : (isOccupied ? QColor("#D97706") : QColor("#1E6F43"));

        QFont bf = p.font();
        bf.setBold(true);
        bf.setPointSize(8);
        p.setFont(bf);
        int bw = QFontMetrics(bf).horizontalAdvance(badgeText) + 28;
        QRectF pill(width() - bw - 16, 12, bw, 22);
        p.setPen(QPen(isOffline ? QColor("#FCA5A5") : (isOccupied ? QColor("#FCD34D") : QColor("#C6E2D3")), 1.0));
        p.setBrush(badgeBg);
        p.drawRoundedRect(pill, 11, 11);

        p.setPen(Qt::NoPen);
        p.setBrush(dotCol);
        p.drawEllipse(QPointF(pill.left() + 11, pill.center().y()), 3.5, 3.5);
        p.setPen(badgeFg);
        p.drawText(pill.adjusted(18, 0, -6, 0), Qt::AlignVCenter | Qt::AlignLeft, badgeText);
    }

    void drawSchematicBay(QPainter &p) {
        double bx = 16.0;
        double bw = std::max(140.0, static_cast<double>(width()) - 32.0);
        double by = 48.0;
        double bh = std::max(68.0, static_cast<double>(height()) - 132.0);
        QRectF bayBox(bx, by, bw, bh);

        p.setPen(QPen(isOffline ? QColor("#FECACA") : QColor("#E3EAE6"), 1.0));
        p.setBrush(isOffline ? QColor("#FEF2F2") : QColor("#F8FAF9"));
        p.drawRoundedRect(bayBox, 12, 12);

        p.save();
        QPainterPath clip;
        clip.addRoundedRect(bayBox, 12, 12);
        p.setClipPath(clip);

        double deckTop = bayBox.top() + 8.0;
        double deckH = std::min(22.0, bayBox.height() * 0.30);
        QRectF deck(bayBox.left() + 10.0, deckTop, bayBox.width() - 20.0, deckH);
        p.setPen(Qt::NoPen);
        p.setBrush(isOffline ? QColor("#FDE8E8") : QColor("#E8ECEA"));
        p.drawRoundedRect(deck, 5, 5);

        p.setBrush(isOffline ? QColor("#DC2626") : QColor("#D97706"));
        p.drawRect(QRectF(deck.left() + 2.0, deck.bottom() - 3.0, deck.width() - 4.0, 2.6));

        if (isOccupied && !isOffline && boardingProgress > 0.01) {
            double progW = (deck.width() - 4.0) * std::clamp(boardingProgress, 0.0, 1.0);
            p.setBrush(QColor("#145331"));
            p.drawRect(QRectF(deck.left() + 2.0, deck.bottom() - 3.0, progW, 2.6));
        }

        double railY = deck.bottom() + (bayBox.bottom() - deck.bottom()) * 0.54;
        double x1 = bayBox.left() + 6.0;
        double x2 = bayBox.right() - 6.0;

        p.setPen(QPen(isOffline ? QColor("#FEE2E2") : QColor("#DCE5E0"), 14.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(x1, railY), QPointF(x2, railY));
        p.setPen(QPen(isOffline ? QColor("#FEF2F2") : QColor("#EDF2EF"), 10.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(x1, railY), QPointF(x2, railY));

        if (!isOffline) {
            p.setPen(QPen(QColor("#C6D1CC"), 2.0, Qt::SolidLine, Qt::RoundCap));
            for (double sx = x1 + 6; sx <= x2 - 6; sx += 14.0) {
                p.drawLine(QPointF(sx, railY - 6.0), QPointF(sx, railY + 6.0));
            }
        }

        p.setPen(QPen(isOffline ? QColor("#FCA5A5") : QColor("#6B7280"), 1.6));
        p.drawLine(QPointF(x1, railY - 3.2), QPointF(x2, railY - 3.2));
        p.drawLine(QPointF(x1, railY + 3.2), QPointF(x2, railY + 3.2));
        if (!isOffline) {
            p.setPen(QPen(QColor(255, 255, 255, 160), 0.8));
            p.drawLine(QPointF(x1, railY - 3.8), QPointF(x2, railY - 3.8));
        }

        drawMiniSemaphore(p, bayBox.left() + 18.0, railY);

        if (isOffline) {
            drawFaultBarrier(p, bayBox, railY);
        } else if (isOccupied || departing) {
            drawBayTrain(p, bayBox, railY);
        } else {
            double stopX = bayBox.left() + bayBox.width() * 0.72;
            p.setPen(QPen(QColor("#529E74"), 1.4, Qt::DashLine));
            p.drawLine(QPointF(stopX, railY - 12.0), QPointF(stopX, railY + 12.0));
        }

        p.restore();
    }

    void drawMiniSemaphore(QPainter &p, double sx, double railY) {
        p.setPen(QPen(QColor("#374151"), 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(sx, railY - 5.0), QPointF(sx, railY - 22.0));

        QRectF head(sx - 5.5, railY - 30.0, 11.0, 16.0);
        p.setPen(QPen(QColor("#111827"), 1.0));
        p.setBrush(QColor("#1F2937"));
        p.drawRoundedRect(head, 4.5, 4.5);

        QColor lampCol = isOffline ? QColor("#DC2626") : (isOccupied ? QColor("#F59E0B") : QColor("#22C55E"));
        QPointF lc(sx, railY - 22.0);
        double pulse = 0.5 + 0.5 * std::sin(pulsePhase * 4.5);
        double glowR = isOffline ? (6.5 + 4.0 * pulse) : 6.0;
        QRadialGradient glow(lc, glowR);
        glow.setColorAt(0.0, QColor(lampCol.red(), lampCol.green(), lampCol.blue(), isOffline ? 150 : 95));
        glow.setColorAt(1.0, QColor(lampCol.red(), lampCol.green(), lampCol.blue(), 0));
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(lc, glowR, glowR);

        p.setBrush(lampCol);
        p.drawEllipse(lc, 3.0, 3.0);
    }

    void drawFaultBarrier(QPainter &p, const QRectF &bayBox, double railY) {
        QRectF barrier(bayBox.left() + 36.0, railY - 11.0, bayBox.width() - 56.0, 22.0);
        p.setPen(QPen(QColor("#DC2626"), 1.3));
        p.setBrush(QColor("#FEE2E2"));
        p.drawRoundedRect(barrier, 6, 6);

        p.save();
        QPainterPath clip;
        clip.addRoundedRect(barrier, 6, 6);
        p.setClipPath(clip);
        p.setPen(Qt::NoPen);
        p.setBrush(QBrush(QColor(220, 38, 38, 125), Qt::BDiagPattern));
        p.drawRect(barrier);
        p.restore();

        double pulse = 0.5 + 0.5 * std::sin(pulsePhase * 4.2);
        QRectF tag(barrier.center().x() - 78.0, barrier.center().y() - 7.5, 156.0, 15.0);
        p.setPen(QPen(QColor(220, 38, 38, static_cast<int>(150 + 85 * pulse)), 0.9));
        p.setBrush(QColor("#FFFFFF"));
        p.drawRoundedRect(tag, 5.5, 5.5);

        QFont f = p.font();
        f.setBold(true);
        f.setPointSize(6);
        p.setFont(f);
        p.setPen(QColor("#B91C1C"));
        p.drawText(tag, Qt::AlignCenter, "TRACK FAULT • AUTO-REROUTING");
    }

    void drawBayTrain(QPainter &p, const QRectF &bayBox, double railY) {
        double cx = bayBox.left() + bayBox.width() * trainPos;
        double locoW = 42.0;
        double locoH = 17.0;
        double coachW = 36.0;
        double coachH = 15.5;
        double gap = 4.0;
        bool braking = isOccupied && std::abs(trainPos - targetPos) > 0.01 && trainPos < targetPos;

        QPointF coachCenter(cx - locoW * 0.5 - gap - coachW * 0.5, railY);
        QPointF locoCenter(cx + 12.0, railY);
        coachCenter.setX(locoCenter.x() - locoW * 0.5 - gap - coachW * 0.5);

        if (isOccupied) {
            QLinearGradient cone(locoCenter.x() + locoW * 0.45, railY,
                                 locoCenter.x() + locoW * 0.45 + 34.0, railY);
            cone.setColorAt(0.0, QColor(254, 243, 199, 175));
            cone.setColorAt(1.0, QColor(254, 243, 199, 0));
            QPainterPath beam;
            beam.moveTo(locoCenter.x() + locoW * 0.45, railY - 3.0);
            beam.lineTo(locoCenter.x() + locoW * 0.45 + 34.0, railY - 11.0);
            beam.lineTo(locoCenter.x() + locoW * 0.45 + 34.0, railY + 11.0);
            beam.lineTo(locoCenter.x() + locoW * 0.45, railY + 3.0);
            beam.closeSubpath();
            p.setPen(Qt::NoPen);
            p.setBrush(cone);
            p.drawPath(beam);
        }

        if (braking) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(156, 163, 175, 110));
            p.drawEllipse(QPointF(locoCenter.x() + 8.0, railY + locoH * 0.5 + 1.5), 3.6, 2.5);
            p.drawEllipse(QPointF(locoCenter.x() - 10.0, railY + locoH * 0.5 + 2.0), 4.2, 2.8);
        }

        p.setPen(QPen(QColor("#374151"), 2.0));
        p.drawLine(QPointF(coachCenter.x() + coachW * 0.46, railY),
                   QPointF(locoCenter.x() - locoW * 0.46, railY));

        QRectF cBody(coachCenter.x() - coachW * 0.5, railY - coachH * 0.5, coachW, coachH);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(17, 24, 39, 26));
        p.drawRoundedRect(cBody.translated(0, 2), 3.5, 3.5);
        p.setBrush(QColor("#1F2937"));
        p.drawEllipse(QPointF(cBody.left() + 8, cBody.bottom() - 0.5), 2.5, 2.5);
        p.drawEllipse(QPointF(cBody.right() - 8, cBody.bottom() - 0.5), 2.5, 2.5);

        p.setPen(QPen(QColor("#145331"), 1.0));
        p.setBrush(QColor("#1E6F43"));
        p.drawRoundedRect(cBody, 3.5, 3.5);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#F59E0B"));
        p.drawRect(QRectF(cBody.left() + 1.0, cBody.bottom() - 3.8, cBody.width() - 2.0, 1.8));
        p.setBrush(QColor(209, 250, 229, 210));
        for (int w = 0; w < 3; ++w) {
            p.drawRoundedRect(QRectF(cBody.left() + 4.5 + w * 10.0, cBody.top() + 3.0, 7.0, 4.5), 1.0, 1.0);
        }
        p.setBrush(QColor(239, 68, 68, 195));
        p.drawEllipse(QPointF(cBody.left() + 0.5, railY), 2.0, 2.0);

        QRectF lBody(locoCenter.x() - locoW * 0.5, railY - locoH * 0.5, locoW, locoH);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#1F2937"));
        p.drawEllipse(QPointF(lBody.left() + 9, lBody.bottom() - 0.5), 2.6, 2.6);
        p.drawEllipse(QPointF(lBody.right() - 9, lBody.bottom() - 0.5), 2.6, 2.6);

        QPainterPath cab;
        cab.moveTo(lBody.left(), lBody.top());
        cab.lineTo(lBody.right() - 11.0, lBody.top());
        cab.quadTo(lBody.right() + 4.0, lBody.top() + 2.0, lBody.right() + 4.0, railY + 0.5);
        cab.quadTo(lBody.right() + 4.0, lBody.bottom(), lBody.right() - 7.0, lBody.bottom());
        cab.lineTo(lBody.left(), lBody.bottom());
        cab.closeSubpath();

        p.setPen(QPen(QColor("#0F3D24"), 1.1));
        p.setBrush(QColor("#145331"));
        p.drawPath(cab);

        QPainterPath ws;
        ws.moveTo(lBody.right() - 13.0, lBody.top() + 2.4);
        ws.lineTo(lBody.right() - 4.0, lBody.top() + 4.2);
        ws.lineTo(lBody.right() - 1.5, railY);
        ws.lineTo(lBody.right() - 13.0, railY);
        ws.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(224, 242, 254, 225));
        p.drawPath(ws);

        p.setBrush(QColor("#F59E0B"));
        p.drawRoundedRect(QRectF(lBody.right() - 10.0, railY + 3.0, 11.0, 2.4), 1.0, 1.0);
        p.setBrush(QColor("#FEF3C7"));
        p.drawEllipse(QPointF(lBody.right() + 1.5, railY), 2.0, 2.0);
    }

    void drawCaptionAndLoadBar(QPainter &p) {
        double infoTop = static_cast<double>(height()) - 78.0;
        QFont cf = p.font();
        cf.setBold(isOccupied);
        cf.setPointSize(8);
        p.setFont(cf);

        QString caption;
        if (isOffline) {
            caption = "Track isolated • Incoming trains diverted to healthy bays";
            p.setPen(QColor("#991B1B"));
        } else if (isOccupied) {
            caption = QString("TR-%1 • %2 • PID: %3").arg(currentTrainId).arg(currentRoute).arg(currentPid);
            p.setPen(QColor("#111827"));
        } else {
            caption = "Slot Unlocked • Ready for next arrival";
            p.setPen(QColor("#6B7280"));
        }
        p.drawText(QRectF(18, infoTop, width() - 36, 18), Qt::AlignLeft | Qt::AlignVCenter, caption);

        double loadAreaTop = static_cast<double>(height()) - 42.0;
        double pct = (totalServedCount > 0)
                         ? std::clamp(static_cast<double>(servedCount) / static_cast<double>(totalServedCount), 0.0, 1.0)
                         : 0.0;

        QFont sf = p.font();
        sf.setBold(true);
        sf.setPointSize(8);
        p.setFont(sf);
        p.setPen(isOffline ? QColor("#B91C1C") : QColor("#145331"));
        p.drawText(QRectF(18, loadAreaTop, 88, 16), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("Served: %1").arg(servedCount));

        double barW = std::max(56.0, std::min(126.0, static_cast<double>(width()) - 210.0));
        QRectF track(18, loadAreaTop + 19, barW, 5.5);
        p.setPen(Qt::NoPen);
        p.setBrush(isOffline ? QColor("#FEE2E2") : QColor("#E3EAE6"));
        p.drawRoundedRect(track, 2.75, 2.75);

        double fillW = track.width() * loadRatio;
        if (fillW > 1.0) {
            QColor fillCol = isOffline ? QColor("#DC2626") : (isOccupied ? QColor("#D97706") : QColor("#1E6F43"));
            p.setBrush(fillCol);
            p.drawRoundedRect(QRectF(track.left(), track.top(), fillW, track.height()), 2.75, 2.75);
        }

        if (totalServedCount > 0 && barW > 70.0) {
            QFont pf = p.font();
            pf.setBold(false);
            pf.setPointSize(7);
            p.setFont(pf);
            p.setPen(QColor("#6B7280"));
            p.drawText(QRectF(track.right() + 6, loadAreaTop + 14, 34, 14),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       QString("%1%").arg(static_cast<int>(std::round(pct * 100.0))));
        }
    }

    void stepAnimation() {
        double dt = std::clamp(frameClock.restart() / 1000.0, 0.004, 0.05);
        pulsePhase += dt;

        double targetHover = cardHovered ? 1.0 : 0.0;
        cardHoverAlpha += (targetHover - cardHoverAlpha) * std::min(1.0, dt * 11.0);

        double targetLoad = (totalServedCount > 0)
                                ? std::clamp(static_cast<double>(servedCount) / static_cast<double>(totalServedCount), 0.0, 1.0)
                                : 0.0;
        loadRatio += (targetLoad - loadRatio) * std::min(1.0, dt * 6.0);

        if (isOccupied) {
            double rate = (std::abs(targetPos - trainPos) < 0.02) ? 8.0 : 3.2;
            trainPos += (targetPos - trainPos) * std::min(1.0, dt * rate);
            if (std::abs(targetPos - trainPos) < 0.05) {
                boardingProgress = std::min(1.0, boardingProgress + dt * 0.42);
            }
        } else if (departing) {
            trainPos += dt * 0.92;
            if (trainPos >= 1.32) {
                departing = false;
                trainPos = -0.25;
                boardingProgress = 0.0;
            }
        }

        update();
    }

    int bayIndex;
    bool isOccupied;
    bool isOffline;
    bool departing;
    int currentTrainId;
    QString currentRoute;
    int currentPid;
    int servedCount;
    int totalServedCount;
    double trainPos;
    double targetPos;
    double boardingProgress;
    double loadRatio;
    double pulsePhase;
    bool cardHovered;
    double cardHoverAlpha;

    PillActionButton *faultBtn;
    QElapsedTimer frameClock;
    QTimer *animTimer;
};

#endif
