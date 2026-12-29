#include "ui/widgets/mascotcompanionwidget.h"
#include "ui/theme/thememanager.h"

#include <QContextMenuEvent>
#include <QFont>
#include <QFontMetrics>
#include <QHideEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QShowEvent>
#include <algorithm>
#include <cmath>

MascotCompanionWidget::MascotCompanionWidget(int avatarSize, QWidget *parent)
    : QWidget(parent)
    , m_avatarSize(avatarSize)
    , m_timer(new QTimer(this))
{
    m_playingImg.load(QStringLiteral(":/images/mascot_playing.png"));
    m_idleImg.load(QStringLiteral(":/images/mascot_idle.png"));
    setCursor(Qt::PointingHandCursor);
    setAutoFillBackground(false);
    setFixedSize(avatarSize + 64, avatarSize + 62);
    setToolTip(QStringLiteral("点一下陪你听歌，右键可隐藏小人"));

    m_timer->setTimerType(Qt::PreciseTimer);
    m_timer->setInterval(33);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        const qreal dt = m_elapsed.isValid()
            ? std::clamp(m_elapsed.restart() / 1000.0, 0.001, 0.05)
            : 0.016;
        stepFrame(dt);
    });
}

void MascotCompanionWidget::setExternalClock(bool enabled)
{
    if (m_externalClock == enabled) {
        return;
    }
    m_externalClock = enabled;
    updateTimerState();
}

void MascotCompanionWidget::updateTimerState()
{
    if (m_externalClock || !isVisible()) {
        m_timer->stop();
        return;
    }
    m_timer->setInterval(m_playing ? 16 : 33);
    if (!m_timer->isActive()) {
        m_elapsed.restart();
        m_timer->start();
    }
}

void MascotCompanionWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateTimerState();
}

void MascotCompanionWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_timer->stop();
}

void MascotCompanionWidget::stepFrame(qreal dt)
{
    dt = std::clamp(dt, 0.001, 0.05);
    m_phase += dt * (m_playing ? 4.4 : 2.0);

    // Damped spring bounce
    m_bounceY += m_bounceVel * dt;
    const qreal springK = 140.0;
    const qreal damping = 12.0;
    m_bounceVel += (-springK * m_bounceY - damping * m_bounceVel) * dt;
    if (std::abs(m_bounceY) < 0.05 && std::abs(m_bounceVel) < 0.05) {
        m_bounceY = 0.0;
        m_bounceVel = 0.0;
    }

    if (m_bubbleRemaining > 0.0) {
        m_bubbleRemaining = std::max(0.0, m_bubbleRemaining - dt);
    }

    if (m_playing) {
        m_noteTimer += dt;
        if (m_noteTimer >= 0.85) {
            m_noteTimer = 0.0;
            spawnNote();
        }
    }
    for (int i = m_notes.size() - 1; i >= 0; --i) {
        m_notes[i].life += dt;
        m_notes[i].y += m_notes[i].vy * dt;
        m_notes[i].x += std::sin(m_notes[i].life * 4.5 + i) * 0.25;
        if (m_notes[i].life >= m_notes[i].maxLife) {
            m_notes.removeAt(i);
        }
    }
    update();
}

void MascotCompanionWidget::ensureScaledSprites(qreal dpr)
{
    if (std::abs(m_cachedDpr - dpr) < 0.01) {
        return;
    }
    m_cachedDpr = dpr;
    const int pxSize = qMax(1, qRound(m_avatarSize * dpr));
    if (!m_playingImg.isNull()) {
        m_playingScaled = m_playingImg.scaled(pxSize, pxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        m_playingScaled.setDevicePixelRatio(dpr);
    }
    if (!m_idleImg.isNull()) {
        m_idleScaled = m_idleImg.scaled(pxSize, pxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        m_idleScaled.setDevicePixelRatio(dpr);
    }
}

void MascotCompanionWidget::setPlaying(bool playing)
{
    if (m_playing != playing) {
        m_playing = playing;
        triggerHappyBounce();
        if (playing) {
            spawnNote();
        }
        updateTimerState();
    }
}

void MascotCompanionWidget::setCurrentTrackTitle(const QString &title)
{
    if (m_trackTitle != title) {
        m_trackTitle = title;
        if (!title.isEmpty() && m_playing) {
            say(QStringLiteral("这首好听喵♪"), 2400);
        }
    }
}

void MascotCompanionWidget::setCompactMode(bool compact)
{
    m_compact = compact;
    update();
}

void MascotCompanionWidget::triggerHappyBounce()
{
    m_bounceVel = -165.0;
}

void MascotCompanionWidget::say(const QString &line, int durationMs)
{
    m_bubbleText = line;
    m_bubbleRemaining = durationMs / 1000.0;
    triggerHappyBounce();
    update();
}

void MascotCompanionWidget::spawnNote()
{
    if (m_notes.size() >= 4) {
        return;
    }
    NoteParticle n;
    const qreal cx = width() * 0.52;
    n.x = cx + (QRandomGenerator::global()->bounded(44) - 22);
    n.y = height() - m_avatarSize * 0.85;
    n.vy = -(22.0 + QRandomGenerator::global()->bounded(14));
    n.life = 0.0;
    n.maxLife = 1.65;
    n.doubleNote = QRandomGenerator::global()->bounded(2) == 1;
    m_notes.append(n);
}

QString MascotCompanionWidget::randomChatter() const
{
    if (!m_playing) {
        static const QStringList idleLines = {
            QStringLiteral("歇会儿耳朵喵～"),
            QStringLiteral("点播放就打拍子!"),
            QStringLiteral("本喵陪着你呀")
        };
        return idleLines[QRandomGenerator::global()->bounded(idleLines.size())];
    }
    static const QStringList playLines = {
        QStringLiteral("节奏真好听喵♪"),
        QStringLiteral("晃起来晃起来～"),
        QStringLiteral("这首循环几遍?"),
        QStringLiteral("耳朵开心得翘啦")
    };
    return playLines[QRandomGenerator::global()->bounded(playLines.size())];
}

void MascotCompanionWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        say(randomChatter(), 2600);
        if (m_playing) {
            spawnNote();
        }
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void MascotCompanionWidget::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu menu(this);
    QAction *hideAct = menu.addAction(QStringLiteral("暂时隐藏 Q 版小人"));
    connect(hideAct, &QAction::triggered, this, &MascotCompanionWidget::hideRequested);
    menu.exec(event->globalPos());
}

void MascotCompanionWidget::paintEvent(QPaintEvent *)
{
    const StylePalette &pal = ThemeManager::instance().palette();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const qreal w = width();
    const qreal h = height();

    // Floating musical note particles themed to current art style
    for (const NoteParticle &n : m_notes) {
        const qreal t = n.life / n.maxLife;
        const qreal alpha = (t < 0.2) ? (t / 0.2) : std::max(0.0, 1.0 - (t - 0.2) / 0.8);
        QColor nc = n.doubleNote ? pal.secondary() : pal.primary();
        nc.setAlphaF(alpha * 0.9);
        p.setPen(nc);
        QFont nf(QStringLiteral("Segoe UI Symbol"), 14, QFont::Bold);
        p.setFont(nf);
        p.drawText(QPointF(n.x, n.y), n.doubleNote ? QStringLiteral("♫") : QStringLiteral("♪"));
    }

    // Speech bubble when interacted
    if (m_bubbleRemaining > 0.0 && !m_bubbleText.isEmpty()) {
        const qreal alpha = std::min(1.0, m_bubbleRemaining / 0.35);
        p.save();
        p.setOpacity(alpha);
        QFont bf = font();
        bf.setPointSize(9);
        bf.setBold(true);
        p.setFont(bf);
        const QFontMetrics fm(bf);
        const int tw = fm.horizontalAdvance(m_bubbleText) + 18;
        const int th = 26;
        const QRectF bubble((w - tw) * 0.5, 4, tw, th);
        p.setBrush(pal.surface());
        p.setPen(QPen(pal.border(), qMax(1, pal.borderWidth)));
        p.drawRoundedRect(bubble, 11, 11);
        // Tiny speech tail
        QPainterPath tail;
        tail.moveTo(w * 0.5 - 5, bubble.bottom() - 1);
        tail.lineTo(w * 0.5, bubble.bottom() + 6);
        tail.lineTo(w * 0.5 + 5, bubble.bottom() - 1);
        p.drawPath(tail);
        p.setPen(pal.text());
        p.drawText(bubble, Qt::AlignCenter, m_bubbleText);
        p.restore();
    }

    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    ensureScaledSprites(dpr);
    const QPixmap &img = (m_playing && !m_playingScaled.isNull()) ? m_playingScaled : m_idleScaled;
    if (img.isNull()) {
        return;
    }

    const qreal bob = m_playing ? std::sin(m_phase) * 4.2 : std::sin(m_phase) * 1.8;
    const qreal tilt = m_playing ? std::sin(m_phase * 0.5) * 3.0 : std::sin(m_phase * 0.5) * 1.0;
    const qreal scaleX = m_playing ? (1.0 + std::sin(m_phase * 2.0) * 0.018) : 1.0;
    const qreal scaleY = m_playing ? (1.0 - std::sin(m_phase * 2.0) * 0.018) : 1.0;

    // Subtle soft ground shadow matching current palette
    QColor sh = pal.text();
    sh.setAlpha(28);
    p.setPen(Qt::NoPen);
    p.setBrush(sh);
    p.drawEllipse(QPointF(w * 0.5, h - 6), m_avatarSize * 0.30, 5.5);

    const qreal drawSize = m_avatarSize;
    const QPointF anchor(w * 0.5, h - 6 + bob + m_bounceY);
    p.save();
    p.translate(anchor);
    p.rotate(tilt);
    p.scale(scaleX, scaleY);
    p.drawPixmap(QPointF(-drawSize * 0.5, -drawSize), img);
    p.restore();
}
