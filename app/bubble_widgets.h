#ifndef BUBBLE_WIDGETS_H
#define BUBBLE_WIDGETS_H

#include <QPushButton>
#include <QFrame>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QEasingCurve>
#include <QEnterEvent>
#include <QColor>
#include <QTimer>
#include <cmath>

class BubbleIconButton : public QPushButton {
    Q_OBJECT
    Q_PROPERTY(qreal hoverScale READ hoverScale WRITE setHoverScale)

public:
    explicit BubbleIconButton(const QString &symbol,
                              const QColor &baseBg = QColor("#FFFFFF"),
                              const QColor &hoverBg = QColor("#E6F2EC"),
                              const QColor &fg = QColor("#145331"),
                              int diameter = 38,
                              QWidget *parent = nullptr)
        : QPushButton(parent),
          m_symbol(symbol),
          m_baseBg(baseBg),
          m_hoverBg(hoverBg),
          m_fg(fg),
          m_scale(1.0) {
        setFixedSize(diameter, diameter);
        setCursor(Qt::PointingHandCursor);
        m_anim = new QPropertyAnimation(this, "hoverScale", this);
        m_anim->setDuration(180);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
    }

    qreal hoverScale() const { return m_scale; }
    void setHoverScale(qreal s) {
        m_scale = s;
        update();
    }

    void setSymbol(const QString &symbol) {
        if (m_symbol != symbol) {
            m_symbol = symbol;
            update();
        }
    }

    void setColors(const QColor &baseBg, const QColor &hoverBg, const QColor &fg) {
        m_baseBg = baseBg;
        m_hoverBg = hoverBg;
        m_fg = fg;
        update();
    }

protected:
    void enterEvent(QEnterEvent *event) override {
        m_anim->stop();
        m_anim->setStartValue(m_scale);
        m_anim->setEndValue(1.12);
        m_anim->start();
        QPushButton::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override {
        m_anim->stop();
        m_anim->setStartValue(m_scale);
        m_anim->setEndValue(1.0);
        m_anim->start();
        QPushButton::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        qreal t = (m_scale - 1.0) / 0.12;
        if (t < 0.0) t = 0.0;
        if (t > 1.0) t = 1.0;

        QColor bg(
            static_cast<int>(m_baseBg.red() + (m_hoverBg.red() - m_baseBg.red()) * t),
            static_cast<int>(m_baseBg.green() + (m_hoverBg.green() - m_baseBg.green()) * t),
            static_cast<int>(m_baseBg.blue() + (m_hoverBg.blue() - m_baseBg.blue()) * t)
        );

        QPointF center(width() / 2.0, height() / 2.0);
        p.save();
        p.translate(center);
        p.scale(m_scale * 0.88, m_scale * 0.88);
        p.translate(-center);

        QRectF circleRect(2, 2, width() - 4, height() - 4);
        p.setPen(QPen(QColor("#DCE5E0"), 1.2));
        p.setBrush(bg);
        p.drawEllipse(circleRect);

        p.setPen(m_fg);
        QFont f = font();
        f.setBold(true);
        f.setPointSize(10);
        p.setFont(f);
        p.drawText(circleRect, Qt::AlignCenter, m_symbol);
        p.restore();
    }

private:
    QString m_symbol;
    QColor m_baseBg;
    QColor m_hoverBg;
    QColor m_fg;
    qreal m_scale;
    QPropertyAnimation *m_anim;
};

class PillActionButton : public QPushButton {
    Q_OBJECT
    Q_PROPERTY(qreal hoverProgress READ hoverProgress WRITE setHoverProgress)

public:
    enum StyleVariant { PrimaryGreen, OutlineWhite, DangerRed };

    explicit PillActionButton(const QString &iconBubble,
                              const QString &label,
                              StyleVariant variant = PrimaryGreen,
                              QWidget *parent = nullptr)
        : QPushButton(parent),
          m_icon(iconBubble),
          m_label(label),
          m_variant(variant),
          m_progress(0.0) {
        setMinimumHeight(42);
        setCursor(Qt::PointingHandCursor);
        m_anim = new QPropertyAnimation(this, "hoverProgress", this);
        m_anim->setDuration(180);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        updateMinimumWidth();
    }

    qreal hoverProgress() const { return m_progress; }
    void setHoverProgress(qreal p) {
        m_progress = p;
        update();
    }

    void setVariant(StyleVariant v) {
        if (m_variant != v) {
            m_variant = v;
            update();
        }
    }

    void setIconText(const QString &icon) {
        if (m_icon != icon) {
            m_icon = icon;
            update();
        }
    }

    void setLabelText(const QString &text) {
        if (m_label != text) {
            m_label = text;
            updateMinimumWidth();
            update();
        }
    }

protected:
    void enterEvent(QEnterEvent *event) override {
        m_anim->stop();
        m_anim->setStartValue(m_progress);
        m_anim->setEndValue(1.0);
        m_anim->start();
        QPushButton::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override {
        m_anim->stop();
        m_anim->setStartValue(m_progress);
        m_anim->setEndValue(0.0);
        m_anim->start();
        QPushButton::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QColor bg1, bg2, textCol, borderCol, bubbleBg, bubbleFg;
        if (m_variant == PrimaryGreen) {
            bg1 = QColor("#145331");
            bg2 = QColor("#1E6F43");
            textCol = QColor("#FFFFFF");
            borderCol = QColor("#145331");
            bubbleBg = QColor(255, 255, 255, 45);
            bubbleFg = QColor("#FFFFFF");
        } else if (m_variant == DangerRed) {
            bg1 = QColor("#DC2626");
            bg2 = QColor("#B91C1C");
            textCol = QColor("#FFFFFF");
            borderCol = QColor("#DC2626");
            bubbleBg = QColor(255, 255, 255, 50);
            bubbleFg = QColor("#FFFFFF");
        } else {
            bg1 = QColor("#FFFFFF");
            bg2 = QColor("#EAF4EE");
            textCol = QColor("#111827");
            borderCol = QColor("#D5E0DA");
            bubbleBg = QColor("#E6F2EC");
            bubbleFg = QColor("#145331");
        }

        QColor curBg(
            static_cast<int>(bg1.red() + (bg2.red() - bg1.red()) * m_progress),
            static_cast<int>(bg1.green() + (bg2.green() - bg1.green()) * m_progress),
            static_cast<int>(bg1.blue() + (bg2.blue() - bg1.blue()) * m_progress)
        );

        qreal lift = -1.5 * m_progress;
        QRectF pillRect(1, 2 + lift, width() - 2, height() - 4);
        p.setPen(QPen(borderCol, 1.2));
        p.setBrush(curBg);
        p.drawRoundedRect(pillRect, pillRect.height() / 2.0, pillRect.height() / 2.0);

        qreal bSize = 26.0 + 2.0 * m_progress;
        QRectF bRect(pillRect.left() + 8, pillRect.center().y() - bSize / 2.0, bSize, bSize);
        p.setPen(Qt::NoPen);
        p.setBrush(bubbleBg);
        p.drawEllipse(bRect);

        p.setPen(bubbleFg);
        QFont f = font();
        f.setBold(true);
        f.setPointSize(9);
        p.setFont(f);
        p.drawText(bRect, Qt::AlignCenter, m_icon);

        p.setPen(textCol);
        f.setPointSize(9);
        p.setFont(f);
        QRectF textRect(bRect.right() + 9, pillRect.top(), pillRect.width() - bSize - 24, pillRect.height());
        p.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, m_label);
    }

private:
    void updateMinimumWidth() {
        QFontMetrics fm(font());
        setMinimumWidth(fm.horizontalAdvance(m_label) + 66);
    }

    QString m_icon;
    QString m_label;
    StyleVariant m_variant;
    qreal m_progress;
    QPropertyAnimation *m_anim;
};

class HoverCard : public QFrame {
    Q_OBJECT
    Q_PROPERTY(qreal hoverProgress READ hoverProgress WRITE setHoverProgress)

public:
    explicit HoverCard(bool heroForestGradient = false, QWidget *parent = nullptr)
        : QFrame(parent), m_hero(heroForestGradient), m_alert(false), m_progress(0.0), m_pulsePhase(0.0) {
        m_anim = new QPropertyAnimation(this, "hoverProgress", this);
        m_anim->setDuration(200);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);

        m_pulseTimer = new QTimer(this);
        m_pulseTimer->setInterval(30);
        connect(m_pulseTimer, &QTimer::timeout, this, [this]() {
            m_pulsePhase += 0.14;
            update();
        });
    }

    qreal hoverProgress() const { return m_progress; }
    void setHoverProgress(qreal p) {
        m_progress = p;
        update();
    }

    void setHeroMode(bool hero) {
        m_hero = hero;
        update();
    }

    void setAlertMode(bool alert) {
        if (m_alert != alert) {
            m_alert = alert;
            if (m_alert) {
                m_pulsePhase = 0.0;
                m_pulseTimer->start();
            } else {
                m_pulseTimer->stop();
            }
            update();
        }
    }

protected:
    void enterEvent(QEnterEvent *event) override {
        m_anim->stop();
        m_anim->setStartValue(m_progress);
        m_anim->setEndValue(1.0);
        m_anim->start();
        QFrame::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override {
        m_anim->stop();
        m_anim->setStartValue(m_progress);
        m_anim->setEndValue(0.0);
        m_anim->start();
        QFrame::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QRectF r(1, 1, width() - 2, height() - 2);
        if (m_alert) {
            double pulse = 0.5 + 0.5 * std::sin(m_pulsePhase);
            QLinearGradient grad(r.topLeft(), r.bottomRight());
            grad.setColorAt(0.0, QColor("#7F1D1D"));
            QColor rightCol(
                static_cast<int>(165 + 32 * pulse + 18 * m_progress),
                static_cast<int>(28 + 10 * pulse),
                static_cast<int>(28 + 10 * pulse)
            );
            grad.setColorAt(1.0, rightCol);

            QColor borderCol(
                static_cast<int>(185 + 55 * pulse),
                static_cast<int>(28 + 40 * pulse),
                static_cast<int>(28 + 40 * pulse)
            );
            p.setPen(QPen(borderCol, 1.8));
            p.setBrush(grad);
            p.drawRoundedRect(r, 18, 18);

            // Subtle pulsing left accent stripe
            p.save();
            QPainterPath clip;
            clip.addRoundedRect(r, 18, 18);
            p.setClipPath(clip);
            QColor accent(254, static_cast<int>(150 + 60 * pulse), static_cast<int>(150 + 60 * pulse),
                          static_cast<int>(170 + 80 * pulse));
            p.setPen(Qt::NoPen);
            p.setBrush(accent);
            p.drawRect(QRectF(r.left(), r.top(), 6.0, r.height()));
            p.restore();
        } else if (m_hero) {
            QLinearGradient grad(r.topLeft(), r.bottomRight());
            grad.setColorAt(0.0, QColor("#11482B"));
            grad.setColorAt(1.0, m_progress > 0.5 ? QColor("#217647") : QColor("#1A633B"));
            p.setPen(QPen(QColor("#145331"), 1.2));
            p.setBrush(grad);
            p.drawRoundedRect(r, 18, 18);
        } else {
            QColor border(
                static_cast<int>(227 + (107 - 227) * m_progress),
                static_cast<int>(234 + (176 - 234) * m_progress),
                static_cast<int>(230 + (138 - 230) * m_progress)
            );
            QColor fill(255, 255, static_cast<int>(255 - 3 * m_progress));
            p.setPen(QPen(border, 1.3));
            p.setBrush(fill);
            p.drawRoundedRect(r, 18, 18);
        }
    }

private:
    bool m_hero;
    bool m_alert;
    qreal m_progress;
    double m_pulsePhase;
    QPropertyAnimation *m_anim;
    QTimer *m_pulseTimer;
};

#endif