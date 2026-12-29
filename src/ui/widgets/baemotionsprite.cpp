#include "ui/widgets/baemotionsprite.h"

#include <QDir>
#include <QPainter>
#include <algorithm>

BaeMotionLibrary &BaeMotionLibrary::instance()
{
    static BaeMotionLibrary inst;
    return inst;
}

QVector<QPixmap> BaeMotionLibrary::loadSequence(const QString &prefix, const QString &ext, int count, int digits)
{
    QVector<QPixmap> out;
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        const QString path = QStringLiteral("%1%2.%3")
                                 .arg(prefix)
                                 .arg(i, digits, 10, QLatin1Char('0'))
                                 .arg(ext);
        QPixmap pm(path);
        if (pm.isNull()) {
            break;
        }
        out.append(pm);
    }
    return out;
}

void BaeMotionLibrary::ensureLoaded()
{
    if (m_loaded) {
        return;
    }
    m_loaded = true;
    m_splashFrames = loadSequence(QStringLiteral(":/animations/splash/splash_"), QStringLiteral("jpg"), 90, 4);
    m_pulseFrames = loadSequence(QStringLiteral(":/animations/pulse/pulse_"), QStringLiteral("png"), 48, 4);
    m_sparkFrames = loadSequence(QStringLiteral(":/animations/spark/spark_"), QStringLiteral("png"), 18, 4);
}

QPixmap BaeMotionLibrary::tintPixmap(const QPixmap &src, const QColor &color)
{
    if (src.isNull()) {
        return {};
    }
    QPixmap out(src.size());
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.drawPixmap(0, 0, src);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(out.rect(), color);
    p.end();
    return out;
}

QPixmap BaeMotionLibrary::splashFrame(int index) const
{
    if (m_splashFrames.isEmpty()) {
        return {};
    }
    return m_splashFrames[std::clamp(index, 0, int(m_splashFrames.size()) - 1)];
}

QPixmap BaeMotionLibrary::pulseFrameTinted(int index, const QColor &tint) const
{
    if (m_pulseFrames.isEmpty()) {
        return {};
    }
    const int n = int(m_pulseFrames.size());
    const int i = ((index % n) + n) % n;
    const QRgb rgb = tint.rgba();
    if (m_cachedPulseRgb != rgb || m_tintedPulseFrames.size() != n) {
        m_cachedPulseRgb = rgb;
        m_tintedPulseFrames = QVector<QPixmap>(n);
    }
    if (m_tintedPulseFrames[i].isNull()) {
        m_tintedPulseFrames[i] = tintPixmap(m_pulseFrames[i], tint);
    }
    return m_tintedPulseFrames[i];
}

QPixmap BaeMotionLibrary::sparkFrameTinted(int index, const QColor &tint) const
{
    if (m_sparkFrames.isEmpty()) {
        return {};
    }
    const int n = int(m_sparkFrames.size());
    const int i = std::clamp(index, 0, n - 1);
    const QRgb rgb = tint.rgba();
    if (m_cachedSparkRgb != rgb || m_tintedSparkFrames.size() != n) {
        m_cachedSparkRgb = rgb;
        m_tintedSparkFrames = QVector<QPixmap>(n);
    }
    if (m_tintedSparkFrames[i].isNull()) {
        m_tintedSparkFrames[i] = tintPixmap(m_sparkFrames[i], tint);
    }
    return m_tintedSparkFrames[i];
}

// ==================== SparkBurstOverlay ====================

SparkBurstOverlay::SparkBurstOverlay(QWidget *parent)
    : QWidget(parent)
    , m_timer(new QTimer(this))
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    hide();

    m_timer->setInterval(33); // 30 fps matching BAE render
    connect(m_timer, &QTimer::timeout, this, [this]() {
        const int maxFrames = BaeMotionLibrary::instance().hasSparkFrames()
            ? BaeMotionLibrary::instance().sparkFrameCount()
            : 18;
        for (int i = m_bursts.size() - 1; i >= 0; --i) {
            ++m_bursts[i].frame;
            if (m_bursts[i].frame >= maxFrames) {
                m_bursts.removeAt(i);
            }
        }
        if (m_bursts.isEmpty()) {
            m_timer->stop();
            hide();
        }
        update();
    });
}

void SparkBurstOverlay::triggerAtGlobal(const QPoint &globalPos, const QColor &tint, int displaySize)
{
    triggerAtLocal(mapFromGlobal(globalPos), tint, displaySize);
}

void SparkBurstOverlay::triggerAtLocal(const QPoint &localPos, const QColor &tint, int displaySize)
{
    BaeMotionLibrary::instance().ensureLoaded();
    if (parentWidget()) {
        setGeometry(parentWidget()->rect());
    }
    Burst b;
    b.center = localPos;
    b.tint = tint;
    b.size = displaySize;
    b.frame = 0;
    m_bursts.append(b);
    raise();
    show();
    if (!m_timer->isActive()) {
        m_timer->start();
    }
    update();
}

void SparkBurstOverlay::paintEvent(QPaintEvent *)
{
    if (m_bursts.isEmpty()) {
        return;
    }
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const auto &lib = BaeMotionLibrary::instance();
    for (const Burst &b : m_bursts) {
        if (lib.hasSparkFrames()) {
            const QPixmap frame = lib.sparkFrameTinted(b.frame, b.tint);
            if (!frame.isNull()) {
                const QRect target(b.center.x() - b.size / 2, b.center.y() - b.size / 2, b.size, b.size);
                p.drawPixmap(target, frame);
                continue;
            }
        }
        // Lightweight vector fallback when BAE sprite frames are absent
        const qreal t = qreal(b.frame) / 18.0;
        QColor c = b.tint;
        c.setAlphaF(std::max(0.0, 1.0 - t));
        p.setPen(QPen(c, 2.5));
        p.setBrush(Qt::NoBrush);
        const qreal r = 10.0 + t * (b.size * 0.42);
        p.drawEllipse(QPointF(b.center), r, r);
    }
}
