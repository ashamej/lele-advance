#include "ui/pages/nowplayingoverlay.h"
#include "ui/widgets/baemotionsprite.h"
#include "ui/widgets/styledecorator.h"

#include <QEasingCurve>
#include <QFrame>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QMetaObject>
#include <QMouseEvent>
#include <QPaintDevice>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QShowEvent>
#include <QStyle>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

// ==================== VinylArtworkCard ====================

VinylArtworkCard::VinylArtworkCard(QWidget *parent)
    : QWidget(parent)
    , m_timer(new QTimer(this))
{
    setMinimumSize(380, 340);
    BaeMotionLibrary::instance().ensureLoaded();
    m_timer->setTimerType(Qt::PreciseTimer);
    m_timer->setInterval(16);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        const qreal dt = m_elapsed.isValid()
            ? std::clamp(m_elapsed.restart() / 1000.0, 0.001, 0.05)
            : 0.016;
        stepFrame(dt);
    });
}

void VinylArtworkCard::setExternalClock(bool enabled)
{
    m_externalClock = enabled;
    if (enabled) {
        m_timer->stop();
    } else if (m_playing && isVisible() && !m_timer->isActive()) {
        m_elapsed.restart();
        m_timer->start();
    }
}

void VinylArtworkCard::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_timer->stop();
}

void VinylArtworkCard::stepFrame(qreal dt)
{
    dt = std::clamp(dt, 0.001, 0.05);
    m_angle = std::fmod(m_angle + dt * 28.0, 360.0);
    m_pulseTick += dt * 30.0; // 30fps BAE pulse cycle
    if (m_pulseTick >= 1.0) {
        const int advance = int(m_pulseTick);
        m_pulseTick -= advance;
        m_pulseFrame += advance;
    }
    m_pulseAlpha = std::min(1.0, m_pulseAlpha + dt * 3.0);
    update();
}

void VinylArtworkCard::setArtwork(const QPixmap &cover)
{
    m_cover = cover;
    ++m_coverRevision;
    update();
}

void VinylArtworkCard::setPlaying(bool playing)
{
    m_playing = playing;
    if (playing) {
        m_pulseAlpha = std::max(m_pulseAlpha, 0.25);
        if (!m_externalClock && isVisible() && !m_timer->isActive()) {
            m_elapsed.restart();
            m_timer->start();
        }
    } else {
        m_timer->stop();
        m_pulseAlpha = 0.0;
    }
    update();
}

void VinylArtworkCard::ensureCaches(qreal cardSize, qreal dpr, const StylePalette &pal)
{
    const bool geomChanged = std::abs(m_cachedCardSize - cardSize) > 0.5
        || std::abs(m_cachedDpr - dpr) > 0.01
        || m_cachedStyle != pal.style;
    const bool coverChanged = geomChanged || (m_cachedCoverRevision != m_coverRevision);

    if (geomChanged) {
        m_cachedCardSize = cardSize;
        m_cachedDpr = dpr;
        m_cachedStyle = pal.style;

        const qreal vinylR = cardSize * 0.37;
        const int discDim = qMax(16, int(std::ceil(vinylR * 2.0)) + 4);
        QPixmap disc(qRound(discDim * dpr), qRound(discDim * dpr));
        disc.setDevicePixelRatio(dpr);
        disc.fill(Qt::transparent);

        QPainter dp(&disc);
        dp.setRenderHint(QPainter::Antialiasing, true);
        dp.translate(discDim * 0.5, discDim * 0.5);
        dp.setPen(QPen(QColor(22, 22, 24), 1.5));
        dp.setBrush(QColor(28, 28, 32));
        dp.drawEllipse(QPointF(0, 0), vinylR, vinylR);

        // Concentric vinyl grooves
        dp.setBrush(Qt::NoBrush);
        for (int i = 1; i <= 9; ++i) {
            const qreal gr = vinylR * (0.40 + i * 0.06);
            dp.setPen(QPen(QColor(255, 255, 255, i % 3 == 0 ? 34 : 16), 1.0));
            dp.drawEllipse(QPointF(0, 0), gr, gr);
        }
        // Center vinyl label + spindle mark
        dp.setBrush(pal.primary());
        dp.setPen(QPen(QColor(255, 255, 255, 190), 1.4));
        dp.drawEllipse(QPointF(0, 0), vinylR * 0.28, vinylR * 0.28);
        dp.setBrush(pal.canvas());
        dp.setPen(Qt::NoPen);
        dp.drawEllipse(QPointF(0, 0), vinylR * 0.065, vinylR * 0.065);
        // Subtle tick to make rotation visually unmistakable
        dp.setPen(QPen(QColor(255, 255, 255, 210), 2.0, Qt::SolidLine, Qt::RoundCap));
        dp.drawLine(QPointF(vinylR * 0.14, 0), QPointF(vinylR * 0.24, 0));
        dp.end();
        m_cachedVinylDisc = disc;
    }

    if (coverChanged) {
        m_cachedCoverRevision = m_coverRevision;
        const qreal sleeveSize = cardSize * 0.62;
        const int sleeveDim = qMax(16, int(std::ceil(sleeveSize)));
        const int pxDim = qMax(16, qRound(sleeveDim * dpr));
        QPixmap sleeve(pxDim, pxDim);
        sleeve.setDevicePixelRatio(dpr);
        sleeve.fill(Qt::transparent);

        const qreal radius = qMax(4, pal.radiusCard - 2);
        const QRectF localRect(0.0, 0.0, sleeveSize, sleeveSize);
        QPainter sp(&sleeve);
        sp.setRenderHint(QPainter::Antialiasing, true);
        sp.setRenderHint(QPainter::SmoothPixmapTransform, true);
        sp.save();
        QPainterPath sleevePath;
        sleevePath.addRoundedRect(localRect, radius, radius);
        sp.setClipPath(sleevePath);
        if (!m_cover.isNull()) {
            const int targetPx = qMax(16, qRound(sleeveSize * dpr));
            const QPixmap scaled = m_cover.scaled(targetPx, targetPx,
                                                  Qt::KeepAspectRatioByExpanding,
                                                  Qt::SmoothTransformation);
            const int sx = qMax(0, (scaled.width() - targetPx) / 2);
            const int sy = qMax(0, (scaled.height() - targetPx) / 2);
            sp.drawPixmap(localRect, scaled, QRectF(sx, sy, targetPx, targetPx));
        } else {
            sp.fillRect(localRect, pal.canvas());
        }
        sp.restore();
        sp.setPen(QPen(pal.border(), qMax(1, pal.borderWidth)));
        sp.setBrush(Qt::NoBrush);
        sp.drawRoundedRect(localRect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
        sp.end();
        m_cachedSleeve = sleeve;
    }
}

void VinylArtworkCard::paintEvent(QPaintEvent *)
{
    const StylePalette &pal = ThemeManager::instance().palette();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const qreal w = width();
    const qreal h = height();
    const qreal cardSize = std::min(w - 20.0, h - 20.0);
    if (cardSize <= 20.0) {
        return;
    }
    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    ensureCaches(cardSize, dpr, pal);

    const QRectF cardRect((w - cardSize) * 0.5, (h - cardSize) * 0.5, cardSize, cardSize);

    // Tactile frame card matching Stitch reference
    p.setBrush(pal.surface());
    p.setPen(QPen(pal.border(), qMax(1, pal.borderWidth)));
    p.drawRoundedRect(cardRect, pal.radiusCard, pal.radiusCard);

    // Rotating vinyl disc peeking out behind album sleeve on the right
    const qreal vinylR = cardSize * 0.37;
    const QPointF vinylCenter(cardRect.left() + cardSize * 0.58, cardRect.center().y() + cardSize * 0.02);

    // BAE GPU-rendered transparent acoustic pulse halo behind vinyl (cached per theme color)
    const auto &motionLib = BaeMotionLibrary::instance();
    if (motionLib.hasPulseFrames() && (m_playing || m_pulseAlpha > 0.02)) {
        const QPixmap halo = motionLib.pulseFrameTinted(m_pulseFrame, pal.primary());
        if (!halo.isNull()) {
            const qreal haloSize = vinylR * 2.52;
            p.save();
            p.setOpacity(m_playing ? 0.72 : m_pulseAlpha * 0.5);
            p.drawPixmap(QRectF(vinylCenter.x() - haloSize * 0.5,
                                vinylCenter.y() - haloSize * 0.5,
                                haloSize, haloSize),
                         halo, QRectF(halo.rect()));
            p.restore();
        }
    }

    if (!m_cachedVinylDisc.isNull()) {
        const qreal discDim = m_cachedVinylDisc.width() / m_cachedVinylDisc.devicePixelRatio();
        p.save();
        p.translate(vinylCenter);
        p.rotate(m_angle);
        p.drawPixmap(QPointF(-discDim * 0.5, -discDim * 0.5), m_cachedVinylDisc);
        p.restore();
    }

    // Album cover sleeve on left-center (pre-scaled & pre-clipped)
    const qreal sleeveSize = cardSize * 0.62;
    const QPointF sleeveTopLeft(cardRect.left() + cardSize * 0.09,
                                cardRect.center().y() - sleeveSize * 0.48);
    if (!m_cachedSleeve.isNull()) {
        p.drawPixmap(sleeveTopLeft, m_cachedSleeve);
    }

    // Minimalist tonearm anchored at top-right of card
    const QPointF pivot(cardRect.right() - cardSize * 0.11, cardRect.top() + cardSize * 0.04);
    const qreal armAngle = m_playing ? 23.0 : 4.0;
    p.save();
    p.translate(pivot);
    p.rotate(armAngle);
    p.setPen(QPen(pal.border(), 3.2, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(0, 0), QPointF(-cardSize * 0.10, cardSize * 0.34));
    p.setPen(QPen(pal.border(), 1.2));
    p.setBrush(pal.tertiary());
    p.drawRect(QRectF(-cardSize * 0.135, cardSize * 0.30, 14, 22));
    p.restore();

    // Pivot cap
    p.setPen(QPen(pal.border(), 2.0));
    p.setBrush(pal.surface());
    p.drawEllipse(pivot, 13, 13);
    p.setBrush(pal.primary());
    p.setPen(Qt::NoPen);
    p.drawEllipse(pivot, 5, 5);
}

// ==================== MiniVisualizerBar ====================

MiniVisualizerBar::MiniVisualizerBar(QWidget *parent)
    : QWidget(parent)
    , m_timer(new QTimer(this))
{
    setFixedHeight(28);
    m_timer->setTimerType(Qt::PreciseTimer);
    m_timer->setInterval(24);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        const qreal dt = m_elapsed.isValid()
            ? std::clamp(m_elapsed.restart() / 1000.0, 0.001, 0.05)
            : 0.024;
        stepFrame(dt);
        if (!isAnimating()) {
            m_timer->stop();
        }
    });
}

void MiniVisualizerBar::setExternalClock(bool enabled)
{
    m_externalClock = enabled;
    if (enabled) {
        m_timer->stop();
    } else if (isAnimating() && isVisible() && !m_timer->isActive()) {
        m_elapsed.restart();
        m_timer->start();
    }
}

void MiniVisualizerBar::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_timer->stop();
}

void MiniVisualizerBar::stepFrame(qreal dt)
{
    dt = std::clamp(dt, 0.001, 0.05);
    if (m_playing) {
        m_phase += dt * 5.8;
        m_energy = std::min(1.0, m_energy + dt * 3.3);
        update();
    } else if (m_energy > 0.01) {
        m_energy = std::max(0.0, m_energy - dt * 2.9);
        update();
    }
}

void MiniVisualizerBar::setPlaying(bool playing)
{
    m_playing = playing;
    if (!m_externalClock && isVisible() && !m_timer->isActive()) {
        m_elapsed.restart();
        m_timer->start();
    }
    update();
}

void MiniVisualizerBar::paintEvent(QPaintEvent *)
{
    const StylePalette &pal = ThemeManager::instance().palette();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    constexpr int kBars = 18;
    const qreal w = width();
    const qreal h = height();
    const qreal gap = 5.0;
    const qreal barW = std::max(3.0, (w - gap * (kBars - 1)) / kBars);
    const qreal cy = h * 0.5;

    for (int i = 0; i < kBars; ++i) {
        const qreal env = 0.45 + 0.55 * std::sin((i + 0.5) / kBars * 3.14159265);
        const qreal wave = 0.5 + 0.5 * std::sin(m_phase * 1.2 + i * 0.65)
                         + 0.25 * std::sin(m_phase * 2.1 - i * 0.4);
        const qreal amp = std::clamp(wave * 0.72 * env, 0.08, 1.0);
        const qreal bh = 4.0 + m_energy * amp * (h - 6.0);
        const qreal x = i * (barW + gap);

        QColor col = (i % 3 == 0) ? pal.secondary() : pal.primary();
        col.setAlphaF(0.35 + 0.60 * m_energy);
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        p.drawRoundedRect(QRectF(x, cy - bh * 0.5, barW, bh), barW * 0.5, barW * 0.5);
    }
}

// ==================== LyricStageCanvas ====================

LyricStageCanvas::LyricStageCanvas(QWidget *parent)
    : QWidget(parent)
    , m_smoothTimer(new QTimer(this))
{
    setCursor(Qt::PointingHandCursor);
    m_smoothTimer->setInterval(16);
    connect(m_smoothTimer, &QTimer::timeout, this, [this]() {
        const qreal diff = m_targetOffset - m_scrollOffset;
        if (std::abs(diff) < 0.5) {
            m_scrollOffset = m_targetOffset;
            m_smoothTimer->stop();
        } else {
            m_scrollOffset += diff * 0.16;
        }
        update();
    });
}

void LyricStageCanvas::setLyrics(const QVector<LyricLine> &lines, const QString &hint)
{
    m_lines = lines;
    m_hint = hint;
    m_activeIdx = -1;
    m_scrollOffset = 0.0;
    m_targetOffset = 0.0;
    m_userScrolling = false;
    update();
}

void LyricStageCanvas::setPositionMs(qint64 posMs)
{
    if (m_lines.isEmpty()) {
        return;
    }
    const int idx = LyricParser::findActiveLineIndex(m_lines, posMs);
    if (idx != m_activeIdx) {
        m_activeIdx = idx;
        if (!m_userScrolling && m_activeIdx >= 0) {
            m_targetOffset = m_activeIdx * 54.0;
            if (!m_smoothTimer->isActive()) {
                m_smoothTimer->start();
            }
        }
        update();
    }
}

void LyricStageCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && !m_lines.isEmpty()) {
        const QPointF pt = event->position();
        for (const auto &entry : m_lineRects) {
            if (entry.first.contains(pt)) {
                m_userScrolling = false;
                emit seekRequested(m_lines[entry.second].timeMs);
                return;
            }
        }
    }
    QWidget::mousePressEvent(event);
}

void LyricStageCanvas::wheelEvent(QWheelEvent *event)
{
    if (m_lines.isEmpty()) {
        return;
    }
    m_userScrolling = true;
    const qreal maxScroll = std::max(0.0, (m_lines.size() - 1) * 54.0);
    m_targetOffset = std::clamp(m_targetOffset - event->angleDelta().y() * 0.45, 0.0, maxScroll);
    if (!m_smoothTimer->isActive()) {
        m_smoothTimer->start();
    }
    event->accept();
}

void LyricStageCanvas::paintEvent(QPaintEvent *)
{
    const StylePalette &pal = ThemeManager::instance().palette();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    m_lineRects.clear();
    const qreal w = width();
    const qreal h = height();

    if (m_lines.isEmpty()) {
        p.setPen(pal.textMuted());
        QFont f = font();
        f.setPointSize(13);
        p.setFont(f);
        p.drawText(rect().adjusted(24, 0, -24, 0), Qt::AlignCenter | Qt::TextWordWrap,
                   m_hint.isEmpty() ? QStringLiteral("暂无同步歌词，点击右上角「导入 .lrc」添加外挂歌词") : m_hint);
        return;
    }

    const qreal centerY = h * 0.48;
    const qreal rowH = 54.0;

    for (int i = 0; i < m_lines.size(); ++i) {
        const qreal y = centerY + i * rowH - m_scrollOffset - rowH * 0.5;
        if (y < -rowH || y > h + rowH) {
            continue;
        }
        const bool active = (i == m_activeIdx);
        const qreal dist = std::abs(y + rowH * 0.5 - centerY) / (h * 0.5);
        const qreal alpha = std::clamp(1.0 - dist * 0.72, 0.22, 1.0);

        QRectF r(22, y, w - 36, rowH);
        m_lineRects.append(qMakePair(r, i));

        if (active) {
            // Left accent indicator bar matching Stitch design
            p.setPen(Qt::NoPen);
            p.setBrush(pal.primary());
            p.drawRoundedRect(QRectF(6, y + 10, 4.5, rowH - 20), 2, 2);

            QFont af = font();
            af.setPointSize(20);
            af.setBold(true);
            p.setFont(af);
            p.setPen(pal.text());
            const QString elided = QFontMetrics(af).elidedText(m_lines[i].text, Qt::ElideRight, int(r.width()));
            p.drawText(r, Qt::AlignLeft | Qt::AlignVCenter, elided);
        } else {
            QFont nf = font();
            nf.setPointSize(14);
            nf.setBold(false);
            p.setFont(nf);
            QColor col = pal.textMuted();
            col.setAlphaF(alpha);
            p.setPen(col);
            const QString elided = QFontMetrics(nf).elidedText(m_lines[i].text, Qt::ElideRight, int(r.width()));
            p.drawText(r, Qt::AlignLeft | Qt::AlignVCenter, elided);
        }
    }
}

// ==================== NowPlayingOverlay ====================

    NowPlayingOverlay::NowPlayingOverlay(CoverCache *coverCache, QWidget *parent)
    : QWidget(parent)
    , m_coverCache(coverCache)
    , m_slideAnim(new QVariantAnimation(this))
    , m_stageTimer(new QTimer(this))
{
    setAttribute(Qt::WA_StyledBackground, false);
    hide();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 18, 24, 16);
    root->setSpacing(14);

    // Z Top Stroke: Collapse + Style badge on left; 5-style pills + lyric tools + dual switch on right
    auto *topBar = new QHBoxLayout();
    topBar->setSpacing(8);

    auto *collapseBtn = new QPushButton(QStringLiteral("⌄ 收起舞台"), this);
    collapseBtn->setFixedSize(110, 38);
    collapseBtn->setCursor(Qt::PointingHandCursor);
    connect(collapseBtn, &QPushButton::clicked, this, [this]() {
        closeStage(false);
    });
    topBar->addWidget(collapseBtn);

    m_styleBadge = new QLabel(ThemeManager::instance().palette().name, this);
    m_styleBadge->setObjectName(QStringLiteral("HitBadge"));
    m_styleBadge->setFixedSize(82, 32);
    m_styleBadge->setAlignment(Qt::AlignCenter);
    topBar->addWidget(m_styleBadge);

    topBar->addStretch();

    auto *styleGroup = new QFrame(this);
    styleGroup->setObjectName(QStringLiteral("SegmentGroup"));
    styleGroup->setFixedSize(318, 38);
    auto *sgl = new QHBoxLayout(styleGroup);
    sgl->setContentsMargins(2, 1, 2, 1);
    sgl->setSpacing(0);
    for (ArtStyle st : ThemeManager::allStyles()) {
        const StylePalette &sp = ThemeManager::paletteFor(st);
        auto *btn = new QPushButton(sp.shortName, styleGroup);
        btn->setObjectName(QStringLiteral("StylePill"));
        btn->setFixedSize(62, 32);
        btn->setCursor(Qt::PointingHandCursor);
        connect(btn, &QPushButton::clicked, this, [this, st, btn]() {
            emit styleSelected(st, btn->mapToGlobal(btn->rect().center()));
        });
        sgl->addWidget(btn);
        m_styleButtons.append(qMakePair(st, btn));
    }
    topBar->addWidget(styleGroup);

    auto *importLrcBtn = new QPushButton(QStringLiteral("导入 .lrc 歌词"), this);
    importLrcBtn->setFixedSize(112, 38);
    importLrcBtn->setCursor(Qt::PointingHandCursor);
    connect(importLrcBtn, &QPushButton::clicked, this, &NowPlayingOverlay::importLyricRequested);
    topBar->addWidget(importLrcBtn);

    auto *offsetWrap = new QFrame(this);
    offsetWrap->setObjectName(QStringLiteral("SegmentGroup"));
    offsetWrap->setFixedSize(114, 38);
    auto *ol = new QHBoxLayout(offsetWrap);
    ol->setContentsMargins(1, 1, 1, 1);
    ol->setSpacing(0);
    auto *minusBtn = new QPushButton(QStringLiteral("-0.5s"), offsetWrap);
    minusBtn->setObjectName(QStringLiteral("SegmentBtn"));
    minusBtn->setFixedSize(54, 32);
    connect(minusBtn, &QPushButton::clicked, this, [this]() { emit adjustOffsetRequested(-500); });
    auto *plusBtn = new QPushButton(QStringLiteral("+0.5s"), offsetWrap);
    plusBtn->setObjectName(QStringLiteral("SegmentBtn"));
    plusBtn->setFixedSize(54, 32);
    connect(plusBtn, &QPushButton::clicked, this, [this]() { emit adjustOffsetRequested(500); });
    ol->addWidget(minusBtn);
    ol->addWidget(plusBtn);
    topBar->addWidget(offsetWrap);

    m_favBtn = new QPushButton(QStringLiteral("♡"), this);
    m_favBtn->setFixedSize(36, 36);
    m_favBtn->setCursor(Qt::PointingHandCursor);
    connect(m_favBtn, &QPushButton::clicked, this, &NowPlayingOverlay::toggleFavoriteRequested);
    topBar->addWidget(m_favBtn);

    auto *tabWrap = new QFrame(this);
    tabWrap->setObjectName(QStringLiteral("SegmentGroup"));
    tabWrap->setFixedSize(142, 38);
    auto *tl = new QHBoxLayout(tabWrap);
    tl->setContentsMargins(1, 1, 1, 1);
    tl->setSpacing(0);
    m_lyricTabBtn = new QPushButton(QStringLiteral("同步歌词"), tabWrap);
    m_lyricTabBtn->setObjectName(QStringLiteral("SegmentBtn"));
    m_lyricTabBtn->setFixedSize(68, 32);
    m_lyricTabBtn->setCursor(Qt::PointingHandCursor);
    m_queueTabBtn = new QPushButton(QStringLiteral("播放队列"), tabWrap);
    m_queueTabBtn->setObjectName(QStringLiteral("SegmentBtn"));
    m_queueTabBtn->setFixedSize(68, 32);
    m_queueTabBtn->setCursor(Qt::PointingHandCursor);
    connect(m_lyricTabBtn, &QPushButton::clicked, this, [this]() { showQueueTab(false); });
    connect(m_queueTabBtn, &QPushButton::clicked, this, [this]() { showQueueTab(true); });
    tl->addWidget(m_lyricTabBtn);
    tl->addWidget(m_queueTabBtn);
    topBar->addWidget(tabWrap);

    root->addLayout(topBar);

    // Z Diagonal Center Stage
    auto *center = new QHBoxLayout();
    center->setSpacing(34);

    // Left Column: Vinyl turntable artwork + metadata
    auto *leftCol = new QVBoxLayout();
    leftCol->setSpacing(12);
    m_vinylCard = new VinylArtworkCard(this);
    leftCol->addWidget(m_vinylCard, 1);

    auto *metaRow = new QHBoxLayout();
    auto *metaCol = new QVBoxLayout();
    metaCol->setSpacing(3);
    m_trackTitleLbl = new QLabel(QStringLiteral("暂未播放曲目"), this);
    QFont mtf = m_trackTitleLbl->font();
    mtf.setPointSize(20);
    mtf.setBold(true);
    m_trackTitleLbl->setFont(mtf);
    m_trackTitleLbl->setWordWrap(true);
    m_trackMetaLbl = new QLabel(QStringLiteral("从本地曲库双击曲目开始播放"), this);
    m_trackMetaLbl->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 13px;"));
    metaCol->addWidget(m_trackTitleLbl);
    metaCol->addWidget(m_trackMetaLbl);
    metaRow->addLayout(metaCol, 1);

    m_formatBadge = new QLabel(QStringLiteral("LOCAL"), this);
    m_formatBadge->setObjectName(QStringLiteral("FormatBadge"));
    metaRow->addWidget(m_formatBadge, 0, Qt::AlignTop);
    leftCol->addLayout(metaRow);

    m_visualizer = new MiniVisualizerBar(this);
    leftCol->addWidget(m_visualizer);

    center->addLayout(leftCol, 5);

    // Right Column: Dual Stack (Synchronized Lyrics / Doubly Linked List Queue)
    m_rightStack = new QStackedWidget(this);

    auto *lyricPage = new QWidget(m_rightStack);
    auto *ll = new QVBoxLayout(lyricPage);
    ll->setContentsMargins(0, 6, 0, 6);
    ll->setSpacing(6);

    auto *lyricHeader = new QHBoxLayout();
    auto *hintLbl = new QLabel(QStringLiteral("点击任意歌词行立即跳播 · 滚轮可浏览前后句"), lyricPage);
    hintLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #6B7280;"));
    auto *syncTag = new QLabel(QStringLiteral("LRC 逐行同步"), lyricPage);
    syncTag->setStyleSheet(QStringLiteral("font-size: 11px; color: #6B7280; font-family:'Cascadia Mono','Consolas',monospace;"));
    lyricHeader->addWidget(hintLbl);
    lyricHeader->addStretch();
    lyricHeader->addWidget(syncTag);
    ll->addLayout(lyricHeader);

    auto *div1 = new QFrame(lyricPage);
    div1->setFrameShape(QFrame::HLine);
    div1->setStyleSheet(QStringLiteral("color: rgba(120,120,120,60);"));
    ll->addWidget(div1);

    m_lyricCanvas = new LyricStageCanvas(lyricPage);
    connect(m_lyricCanvas, &LyricStageCanvas::seekRequested, this, &NowPlayingOverlay::seekRequested);
    ll->addWidget(m_lyricCanvas, 1);

    auto *div2 = new QFrame(lyricPage);
    div2->setFrameShape(QFrame::HLine);
    div2->setStyleSheet(QStringLiteral("color: rgba(120,120,120,60);"));
    ll->addWidget(div2);

    m_lyricStatusLbl = new QLabel(QStringLiteral("等待加载歌词..."), lyricPage);
    m_lyricStatusLbl->setStyleSheet(QStringLiteral("font-size: 11px; color: #6B7280; font-family:'Cascadia Mono','Consolas',monospace;"));
    auto *statusRow = new QHBoxLayout();
    statusRow->setContentsMargins(0, 0, 0, 0);
    statusRow->addWidget(m_lyricStatusLbl, 1, Qt::AlignBottom);
    m_mascot = new MascotCompanionWidget(106, lyricPage);
    statusRow->addWidget(m_mascot, 0, Qt::AlignRight | Qt::AlignBottom);
    ll->addLayout(statusRow);
    m_rightStack->addWidget(lyricPage);

    // Queue Panel (F5 Doubly Linked List Playback Queue)
    auto *queueCard = new QFrame(m_rightStack);
    queueCard->setObjectName(QStringLiteral("QueuePanel"));
    auto *ql = new QVBoxLayout(queueCard);
    ql->setContentsMargins(14, 12, 14, 12);
    ql->setSpacing(8);
    auto *qHeader = new QHBoxLayout();
    auto *qTitle = new QLabel(QStringLiteral("双向链表播放队列"), queueCard);
    qTitle->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 700;"));
    auto *qClear = new QPushButton(QStringLiteral("清空队列"), queueCard);
    qClear->setObjectName(QStringLiteral("GhostButton"));
    connect(qClear, &QPushButton::clicked, this, &NowPlayingOverlay::clearQueueRequested);
    qHeader->addWidget(qTitle);
    qHeader->addStretch();
    qHeader->addWidget(qClear);
    ql->addLayout(qHeader);

    m_queueList = new QListWidget(queueCard);
    connect(m_queueList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        const int row = m_queueList->row(item);
        if (row >= 0) {
            emit playQueueIndexRequested(row);
        }
    });
    ql->addWidget(m_queueList, 1);
    m_rightStack->addWidget(queueCard);

    center->addWidget(m_rightStack, 6);
    root->addLayout(center, 1);

    // Z Bottom Playback Bar
    auto *bottomCard = new QFrame(this);
    bottomCard->setObjectName(QStringLiteral("PlayerDockCard"));
    auto *bl = new QHBoxLayout(bottomCard);
    bl->setContentsMargins(16, 10, 16, 10);
    bl->setSpacing(14);

    auto *miniCol = new QVBoxLayout();
    miniCol->setSpacing(1);
    m_miniTitleLbl = new QLabel(QStringLiteral("暂未播放"), bottomCard);
    m_miniTitleLbl->setStyleSheet(QStringLiteral("font-weight: 700;"));
    m_miniTitleLbl->setFixedWidth(180);
    m_miniArtistLbl = new QLabel(QStringLiteral("—"), bottomCard);
    m_miniArtistLbl->setStyleSheet(QStringLiteral("font-size: 11px; color: #6B7280;"));
    m_miniArtistLbl->setFixedWidth(180);
    miniCol->addWidget(m_miniTitleLbl);
    miniCol->addWidget(m_miniArtistLbl);
    bl->addLayout(miniCol);

    auto *ctrlCol = new QVBoxLayout();
    ctrlCol->setSpacing(4);
    auto *seekRow = new QHBoxLayout();
    m_elapsedLbl = new QLabel(QStringLiteral("00:00"), bottomCard);
    m_elapsedLbl->setStyleSheet(QStringLiteral("font-family:'Cascadia Mono','Consolas',monospace; font-size:11px; color:#6B7280;"));
    m_progressSlider = new ClickableBarSlider(Qt::Horizontal, bottomCard);
    m_progressSlider->setObjectName(QStringLiteral("ProgressSlider"));
    m_progressSlider->setRange(0, 1000);
    connect(m_progressSlider, &ClickableBarSlider::seekRequested, this, [this](int val) {
        if (m_durationMs > 0) {
            emit seekRequested((qint64(val) * m_durationMs) / 1000);
        }
    });
    m_totalLbl = new QLabel(QStringLiteral("00:00"), bottomCard);
    m_totalLbl->setStyleSheet(QStringLiteral("font-family:'Cascadia Mono','Consolas',monospace; font-size:11px; color:#6B7280;"));
    seekRow->addWidget(m_elapsedLbl);
    seekRow->addWidget(m_progressSlider, 1);
    seekRow->addWidget(m_totalLbl);
    ctrlCol->addLayout(seekRow);

    auto *btns = new QHBoxLayout();
    btns->setSpacing(12);
    btns->addStretch();
    m_modeBtn = new QPushButton(QStringLiteral("循环"), bottomCard);
    m_modeBtn->setObjectName(QStringLiteral("GhostButton"));
    m_modeBtn->setFixedSize(52, 32);
    connect(m_modeBtn, &QPushButton::clicked, this, &NowPlayingOverlay::cycleModeRequested);
    auto *prevBtn = new QPushButton(QStringLiteral("|◀"), bottomCard);
    prevBtn->setObjectName(QStringLiteral("IconButton"));
    prevBtn->setFixedSize(34, 34);
    connect(prevBtn, &QPushButton::clicked, this, &NowPlayingOverlay::previousRequested);
    m_playBtn = new QPushButton(QStringLiteral("▶"), bottomCard);
    m_playBtn->setObjectName(QStringLiteral("PlayCircleButton"));
    m_playBtn->setFixedSize(44, 44);
    connect(m_playBtn, &QPushButton::clicked, this, &NowPlayingOverlay::togglePlayPauseRequested);
    auto *nextBtn = new QPushButton(QStringLiteral("▶|"), bottomCard);
    nextBtn->setObjectName(QStringLiteral("IconButton"));
    nextBtn->setFixedSize(34, 34);
    connect(nextBtn, &QPushButton::clicked, this, &NowPlayingOverlay::nextRequested);
    btns->addWidget(m_modeBtn);
    btns->addWidget(prevBtn);
    btns->addWidget(m_playBtn);
    btns->addWidget(nextBtn);
    btns->addStretch();
    ctrlCol->addLayout(btns);
    bl->addLayout(ctrlCol, 1);

    m_muteBtn = new QPushButton(QStringLiteral("80%"), bottomCard);
    m_muteBtn->setObjectName(QStringLiteral("GhostButton"));
    m_muteBtn->setFixedSize(48, 32);
    connect(m_muteBtn, &QPushButton::clicked, this, &NowPlayingOverlay::toggleMuteRequested);
    m_volumeSlider = new ClickableBarSlider(Qt::Horizontal, bottomCard);
    m_volumeSlider->setObjectName(QStringLiteral("VolumeSlider"));
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(80);
    m_volumeSlider->setFixedSize(100, 22);
    connect(m_volumeSlider, &ClickableBarSlider::seekRequested, this, &NowPlayingOverlay::volumeChangedRequested);
    bl->addWidget(m_muteBtn);
    bl->addWidget(m_volumeSlider);
    root->addWidget(bottomCard);

    m_slideAnim->setDuration(260);
    m_slideAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_slideAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        move(0, v.toInt());
    });
    connect(m_slideAnim, &QVariantAnimation::finished, this, [this]() {
        if (!m_open) {
            hide();
        }
    });

    auto refreshTheme = [this]() {
        const StylePalette &pal = ThemeManager::instance().palette();
        m_activeStyle = pal.style;
        m_styleBadge->setText(pal.name);
        m_progressSlider->setTrackColors(pal.surfaceAlt(), pal.primary(), QColor(255, 255, 255), pal.border());
        m_volumeSlider->setTrackColors(pal.surfaceAlt(), pal.secondary(), QColor(255, 255, 255), pal.border());
        refreshStylePills();
        update();
    };
    m_vinylCard->setExternalClock(true);
    m_visualizer->setExternalClock(true);
    m_mascot->setExternalClock(true);
    m_stageTimer->setTimerType(Qt::PreciseTimer);
    connect(m_stageTimer, &QTimer::timeout, this, [this]() {
        const qreal dt = m_stageClock.isValid()
            ? std::clamp(m_stageClock.restart() / 1000.0, 0.001, 0.05)
            : 0.016;
        if (m_playing && m_vinylCard) {
            m_vinylCard->stepFrame(dt);
        }
        if (m_visualizer && m_visualizer->isAnimating()) {
            m_visualizer->stepFrame(dt);
        }
        if (m_mascot && m_mascot->isVisible()) {
            m_mascot->stepFrame(dt);
        }
    });

    connect(&ThemeManager::instance(), &ThemeManager::styleChanged, this, refreshTheme);
    refreshTheme();
    refreshModeButtons();
}

void NowPlayingOverlay::updateStageClock()
{
    if (!isVisible() || !m_open) {
        m_stageTimer->stop();
        return;
    }
    m_stageTimer->setInterval(m_playing ? 16 : 33);
    if (!m_stageTimer->isActive()) {
        m_stageClock.restart();
        m_stageTimer->start();
    }
}

void NowPlayingOverlay::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateStageClock();
}

void NowPlayingOverlay::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_stageTimer->stop();
}

void NowPlayingOverlay::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    StyleDecorator::paintBackground(p, rect(), ThemeManager::instance().currentStyle(),
                                    event ? event->rect() : QRect());
}

void NowPlayingOverlay::openStage(bool showQueueTabFlag)
{
    if (!parentWidget()) {
        return;
    }
    showQueueTab(showQueueTabFlag);
    m_open = true;
    setGeometry(0, parentWidget()->height(), parentWidget()->width(), parentWidget()->height());
    raise();
    show();
    updateStageClock();
    m_slideAnim->stop();
    m_slideAnim->setStartValue(parentWidget()->height());
    m_slideAnim->setEndValue(0);
    m_slideAnim->start();
}

void NowPlayingOverlay::closeStage(bool instant)
{
    m_open = false;
    m_stageTimer->stop();
    m_slideAnim->stop();
    emit stageClosed();
    if (instant || !parentWidget()) {
        hide();
        return;
    }
    m_slideAnim->setStartValue(y());
    m_slideAnim->setEndValue(parentWidget()->height());
    m_slideAnim->start();
}

void NowPlayingOverlay::showQueueTab(bool showQueue)
{
    m_showQueue = showQueue;
    m_rightStack->setCurrentIndex(showQueue ? 1 : 0);
    refreshModeButtons();
}

void NowPlayingOverlay::refreshModeButtons()
{
    m_lyricTabBtn->setProperty("active", !m_showQueue);
    m_queueTabBtn->setProperty("active", m_showQueue);
    m_lyricTabBtn->style()->unpolish(m_lyricTabBtn);
    m_lyricTabBtn->style()->polish(m_lyricTabBtn);
    m_queueTabBtn->style()->unpolish(m_queueTabBtn);
    m_queueTabBtn->style()->polish(m_queueTabBtn);
}

void NowPlayingOverlay::refreshStylePills()
{
    for (const auto &pair : m_styleButtons) {
        const bool active = (pair.first == m_activeStyle);
        pair.second->setProperty("active", active);
        pair.second->style()->unpolish(pair.second);
        pair.second->style()->polish(pair.second);
    }
}

void NowPlayingOverlay::setActiveStyle(ArtStyle style)
{
    m_activeStyle = style;
    m_styleBadge->setText(ThemeManager::paletteFor(style).name);
    refreshStylePills();
    update();
}

void NowPlayingOverlay::setTrack(const Track &track, bool isFavorite)
{
    m_track = track;
    if (!track.isValid()) {
        m_trackTitleLbl->setText(QStringLiteral("暂未播放曲目"));
        m_trackMetaLbl->setText(QStringLiteral("从本地曲库双击曲目开始播放"));
        m_formatBadge->setText(QStringLiteral("LOCAL"));
        m_miniTitleLbl->setText(QStringLiteral("暂未播放"));
        m_miniArtistLbl->setText(QStringLiteral("—"));
        m_vinylCard->setArtwork(ThemeManager::instance().generateFallbackCover(QStringLiteral("Lele"), QStringLiteral("Pulse"), 420));
        m_favBtn->setText(QStringLiteral("♡"));
        return;
    }

    QPixmap cov;
    if (m_coverCache && !track.coverCachePath.isEmpty()) {
        cov = m_coverCache->pixmapForTrack(track.id, track.coverCachePath, 420);
    }
    if (cov.isNull()) {
        cov = ThemeManager::instance().generateFallbackCover(track.displayTitle(), track.displayArtist(), 420);
    }
    m_vinylCard->setArtwork(cov);
    m_mascot->setCurrentTrackTitle(track.displayTitle());
    m_trackTitleLbl->setText(track.displayTitle());
    m_trackMetaLbl->setText(QStringLiteral("%1 · %2").arg(track.displayArtist(), track.displayAlbum()));
    m_formatBadge->setText(QStringLiteral("%1 · 本地音频").arg(track.formatBadge()));
    m_miniTitleLbl->setText(QFontMetrics(m_miniTitleLbl->font()).elidedText(track.displayTitle(), Qt::ElideRight, 175));
    m_miniArtistLbl->setText(QFontMetrics(m_miniArtistLbl->font()).elidedText(track.displayArtist(), Qt::ElideRight, 175));
    m_favBtn->setText(isFavorite ? QStringLiteral("♥") : QStringLiteral("♡"));
    m_favBtn->setStyleSheet(isFavorite ? QStringLiteral("color: #FA2D48; font-size: 16px;") : QStringLiteral("font-size: 16px;"));
}

void NowPlayingOverlay::setPlaying(bool playing)
{
    m_playing = playing;
    m_vinylCard->setPlaying(playing);
    m_visualizer->setPlaying(playing);
    m_mascot->setPlaying(playing);
    m_playBtn->setText(playing ? QStringLiteral("❚❚") : QStringLiteral("▶"));
    updateStageClock();
}

void NowPlayingOverlay::setPosition(qint64 posMs, qint64 durationMs)
{
    m_durationMs = durationMs;
    const QString elapsedText = Track::formatMs(posMs);
    if (m_elapsedLbl->text() != elapsedText) {
        m_elapsedLbl->setText(elapsedText);
    }
    const QString totalText = Track::formatMs(durationMs);
    if (m_totalLbl->text() != totalText) {
        m_totalLbl->setText(totalText);
    }
    if (durationMs > 0) {
        const int targetVal = qBound(0, int((posMs * 1000) / durationMs), 1000);
        if (m_progressSlider->value() != targetVal) {
            m_progressSlider->setValue(targetVal);
        }
    } else if (m_progressSlider->value() != 0) {
        m_progressSlider->setValue(0);
    }
    m_lyricCanvas->setPositionMs(posMs);
}

void NowPlayingOverlay::setPlayMode(PlayMode mode)
{
    switch (mode) {
    case PlayMode::Sequential: m_modeBtn->setText(QStringLiteral("顺序")); break;
    case PlayMode::LoopAll: m_modeBtn->setText(QStringLiteral("循环")); break;
    case PlayMode::RepeatOne: m_modeBtn->setText(QStringLiteral("单曲")); break;
    case PlayMode::Shuffle: m_modeBtn->setText(QStringLiteral("随机")); break;
    }
}

void NowPlayingOverlay::setVolume(int percent, bool muted)
{
    m_volumeSlider->setValue(muted ? 0 : percent);
    m_muteBtn->setText(muted ? QStringLiteral("静音") : QStringLiteral("%1%").arg(percent));
}

void NowPlayingOverlay::setLyrics(const QVector<LyricLine> &lines, const QString &encoding,
                                  int offsetMs, const QString &hint)
{
    m_lyricCanvas->setLyrics(lines, hint);
    if (lines.isEmpty()) {
        m_lyricStatusLbl->setText(hint.isEmpty() ? QStringLiteral("未找到同名 .lrc 文件") : hint);
    } else {
        m_lyricStatusLbl->setText(QStringLiteral("自动识别 %1 · 偏移 %2ms · 共 %3 行")
                                      .arg(encoding.isEmpty() ? QStringLiteral("UTF-8") : encoding)
                                      .arg(offsetMs)
                                      .arg(lines.size()));
    }
}

void NowPlayingOverlay::setQueue(const QVector<Track> &tracks, int currentIndex)
{
    m_queueList->clear();
    const StylePalette &pal = ThemeManager::instance().palette();
    for (int i = 0; i < tracks.size(); ++i) {
        const Track &t = tracks[i];
        auto *item = new QListWidgetItem(m_queueList);
        item->setSizeHint(QSize(0, 48));
        auto *row = new QWidget(m_queueList);
        auto *rl = new QHBoxLayout(row);
        rl->setContentsMargins(8, 4, 6, 4);
        rl->setSpacing(8);
        const bool active = (i == currentIndex);
        auto *num = new QLabel(QStringLiteral("%1").arg(i + 1, 2, 10, QLatin1Char('0')), row);
        num->setStyleSheet(QStringLiteral("font-family:'Cascadia Mono','Consolas',monospace; color:%1; font-weight:%2;")
                               .arg(active ? pal.primaryHex : pal.textMutedHex, active ? QStringLiteral("700") : QStringLiteral("400")));
        auto *lbl = new QLabel(QStringLiteral("%1 — %2").arg(t.displayTitle(), t.displayArtist()), row);
        lbl->setStyleSheet(QStringLiteral("font-weight:%1; color:%2;")
                               .arg(active ? QStringLiteral("700") : QStringLiteral("500"),
                                    active ? pal.primaryHex : pal.textHex));
        auto *up = new QPushButton(QStringLiteral("↑"), row);
        up->setFixedSize(26, 24);
        up->setEnabled(i > 0);
        connect(up, &QPushButton::clicked, this, [this, i]() {
            QMetaObject::invokeMethod(this, [this, i]() {
                emit moveQueueItemRequested(i, i - 1);
            }, Qt::QueuedConnection);
        });
        auto *dn = new QPushButton(QStringLiteral("↓"), row);
        dn->setFixedSize(26, 24);
        dn->setEnabled(i + 1 < tracks.size());
        connect(dn, &QPushButton::clicked, this, [this, i]() {
            QMetaObject::invokeMethod(this, [this, i]() {
                emit moveQueueItemRequested(i, i + 1);
            }, Qt::QueuedConnection);
        });
        auto *rm = new QPushButton(QStringLiteral("×"), row);
        rm->setFixedSize(26, 24);
        connect(rm, &QPushButton::clicked, this, [this, i]() {
            QMetaObject::invokeMethod(this, [this, i]() {
                emit removeQueueItemRequested(i);
            }, Qt::QueuedConnection);
        });

        rl->addWidget(num);
        rl->addWidget(lbl, 1);
        rl->addWidget(up);
        rl->addWidget(dn);
        rl->addWidget(rm);
        m_queueList->setItemWidget(item, row);
    }
}
