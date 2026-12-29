#include "ui/widgets/splashintrowidget.h"
#include "ui/widgets/baemotionsprite.h"

#include <QEasingCurve>
#include <QFont>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

SplashIntroWidget::SplashIntroWidget(QWidget *parent)
    : QWidget(parent)
    , m_anim(new QVariantAnimation(this))
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_NoSystemBackground, false);
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    BaeMotionLibrary::instance().ensureLoaded();

    m_anim->setEasingCurve(QEasingCurve::Linear);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_progress = v.toReal();
        update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, [this]() {
        if (!m_finished) {
            m_finished = true;
            hide();
            emit finished();
        }
    });
}

void SplashIntroWidget::start(int durationMs)
{
    if (parentWidget()) {
        setGeometry(parentWidget()->rect());
    }
    m_finished = false;
    m_progress = 0.0;
    m_anim->stop();
    m_anim->setDuration(durationMs);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    raise();
    show();
    setFocus();
    m_anim->start();
}

void SplashIntroWidget::skip()
{
    if (m_finished) {
        return;
    }
    m_anim->stop();
    m_finished = true;
    hide();
    emit finished();
}

void SplashIntroWidget::renderAtProgress(qreal progress)
{
    m_progress = std::clamp(progress, 0.0, 1.0);
    update();
}

void SplashIntroWidget::mousePressEvent(QMouseEvent *)
{
    skip();
}

void SplashIntroWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Space || event->key() == Qt::Key_Return) {
        skip();
        return;
    }
    QWidget::keyPressEvent(event);
}

void SplashIntroWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal w = width();
    const qreal h = height();
    const qreal cx = w * 0.5;
    const qreal cy = h * 0.5;
    const qreal p = m_progress;

    // Prefer GPU-rendered BAE sequence frames for refined glow, trim paths & sparkles
    const auto &motionLib = BaeMotionLibrary::instance();
    if (motionLib.hasSplashFrames()) {
        qreal curtainAlpha = 1.0;
        if (p > 0.80) {
            const qreal t = (p - 0.80) / 0.20;
            curtainAlpha = 1.0 - (t * t * (3.0 - 2.0 * t));
        }
        painter.save();
        painter.setOpacity(curtainAlpha);
        painter.fillRect(rect(), QColor(9, 9, 11));

        const int totalFrames = motionLib.splashFrameCount();
        const int frameIdx = std::clamp(int(std::round(p * (totalFrames - 1))), 0, totalFrames - 1);
        const QPixmap frame = motionLib.splashFrame(frameIdx);
        if (!frame.isNull()) {
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            const qreal scale = std::max(w / frame.width(), h / frame.height());
            const qreal drawW = frame.width() * scale;
            const qreal drawH = frame.height() * scale;
            const QRectF dst((w - drawW) * 0.5, (h - drawH) * 0.5, drawW, drawH);
            painter.drawPixmap(dst.toRect(), frame);
        }
        painter.restore();
        return;
    }

    // Fallback vector rendering if BAE sequence assets are unavailable

    // Phase timings:
    // 0.00 - 0.42: Two white lines sweep inward from left/right midpoints to center
    // 0.42 - 0.78: Lines fuse into minimalist white smiling face line-art + brand wordmark
    // 0.78 - 1.00: Black curtain fades out smoothly while main workspace appears underneath
    qreal curtainAlpha = 1.0;
    if (p > 0.78) {
        const qreal t = (p - 0.78) / 0.22;
        curtainAlpha = 1.0 - (t * t * (3.0 - 2.0 * t));
    }

    painter.fillRect(rect(), QColor(9, 9, 11, qRound(255.0 * curtainAlpha)));

    qreal contentAlpha = 1.0;
    if (p > 0.80) {
        contentAlpha = std::max(0.0, 1.0 - (p - 0.80) / 0.18);
    }

    const qreal faceR = std::min(w, h) * 0.125;
    const qreal scaleOut = p > 0.78 ? (1.0 + 0.08 * ((p - 0.78) / 0.22)) : 1.0;

    painter.save();
    painter.translate(cx, cy);
    painter.scale(scaleOut, scaleOut);
    painter.translate(-cx, -cy);

    // Phase 1: Left & right white lines converging to center
    if (p <= 0.52) {
        const qreal raw = std::clamp(p / 0.42, 0.0, 1.0);
        const qreal ease = 1.0 - std::pow(1.0 - raw, 3.0);
        const qreal halfReach = ease * cx;
        const qreal fadeAfterMerge = p <= 0.42 ? 1.0 : std::max(0.0, 1.0 - (p - 0.42) / 0.10);

        // Retract outer tails slightly as lines morph into the smile
        const qreal tailRetract = p <= 0.42 ? 0.0 : ((p - 0.42) / 0.10) * (cx - faceR * 0.72);
        const qreal leftStart = tailRetract;
        const qreal leftEnd = std::min(cx, halfReach);
        const qreal rightStart = w - tailRetract;
        const qreal rightEnd = std::max(cx, w - halfReach);

        QColor lineCol(255, 255, 255, qRound(255.0 * fadeAfterMerge * contentAlpha));
        QColor glowCol(255, 255, 255, qRound(75.0 * fadeAfterMerge * contentAlpha));

        // Soft glow behind white beam lines
        painter.setPen(QPen(glowCol, 8.0, Qt::SolidLine, Qt::RoundCap));
        if (leftEnd > leftStart) {
            painter.drawLine(QPointF(leftStart, cy), QPointF(leftEnd, cy));
        }
        if (rightStart > rightEnd) {
            painter.drawLine(QPointF(rightStart, cy), QPointF(rightEnd, cy));
        }

        // Crisp pure white core lines
        painter.setPen(QPen(lineCol, 2.8, Qt::SolidLine, Qt::RoundCap));
        if (leftEnd > leftStart) {
            painter.drawLine(QPointF(leftStart, cy), QPointF(leftEnd, cy));
        }
        if (rightStart > rightEnd) {
            painter.drawLine(QPointF(rightStart, cy), QPointF(rightEnd, cy));
        }

        // Bright leading tips before merge
        if (p < 0.42) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(255, 255, 255, 240));
            painter.drawEllipse(QPointF(leftEnd, cy), 4.0, 4.0);
            painter.drawEllipse(QPointF(rightEnd, cy), 4.0, 4.0);
        }
    }

    // Center convergence bloom
    if (p >= 0.36 && p <= 0.62) {
        const qreal bt = (p - 0.36) / 0.26;
        const qreal bloomAlpha = std::sin(bt * 3.14159265) * 0.65 * contentAlpha;
        const qreal bloomR = faceR * (0.25 + bt * 1.15);
        QRadialGradient rg(QPointF(cx, cy), bloomR);
        rg.setColorAt(0.0, QColor(255, 255, 255, qRound(180.0 * bloomAlpha)));
        rg.setColorAt(0.5, QColor(255, 255, 255, qRound(45.0 * bloomAlpha)));
        rg.setColorAt(1.0, QColor(255, 255, 255, 0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(rg);
        painter.drawEllipse(QPointF(cx, cy), bloomR, bloomR);
    }

    // Phase 2: White line-art smiling face morphing seamlessly out of the merged lines
    if (p >= 0.40) {
        const qreal mt = std::clamp((p - 0.40) / 0.30, 0.0, 1.0);
        const qreal ease = 1.0 - std::pow(1.0 - mt, 3.0);

        const qreal strokeW = 3.2;
        QColor white(255, 255, 255, qRound(255.0 * std::min(1.0, ease * 1.35) * contentAlpha));
        QColor softGlow(255, 255, 255, qRound(48.0 * std::min(1.0, ease * 1.35) * contentAlpha));

        // 1. Minimalist outer circular contour drawing smoothly from center sides
        const qreal arcSpan = 360.0 * ease;
        const QRectF faceRect(cx - faceR, cy - faceR, faceR * 2.0, faceR * 2.0);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(softGlow, strokeW + 5.0, Qt::SolidLine, Qt::RoundCap));
        painter.drawArc(faceRect, qRound(180.0 * 16), qRound(-arcSpan * 16));
        painter.setPen(QPen(white, strokeW, Qt::SolidLine, Qt::RoundCap));
        painter.drawArc(faceRect, qRound(180.0 * 16), qRound(-arcSpan * 16));

        // 2. Curved smiling eyes (white monoline arcs)
        const qreal eyeProgress = std::clamp((p - 0.46) / 0.18, 0.0, 1.0);
        if (eyeProgress > 0.0) {
            const qreal eyeW = faceR * 0.30;
            const qreal eyeH = faceR * 0.24 * eyeProgress;
            const qreal eyeY = cy - faceR * 0.26;
            const QRectF leftEye(cx - faceR * 0.48, eyeY - eyeH * 0.5, eyeW, eyeH);
            const QRectF rightEye(cx + faceR * 0.18, eyeY - eyeH * 0.5, eyeW, eyeH);
            painter.setPen(QPen(white, strokeW, Qt::SolidLine, Qt::RoundCap));
            painter.drawArc(leftEye, 10 * 16, 160 * 16);
            painter.drawArc(rightEye, 10 * 16, 160 * 16);
        }

        // 3. Mouth curving downward from the fused center horizontal line into a warm smile
        const qreal mouthHalfW = faceR * 0.50;
        const qreal curveDepth = faceR * 0.52 * ease;
        QPainterPath smilePath;
        smilePath.moveTo(cx - mouthHalfW, cy + faceR * 0.12 * ease);
        smilePath.quadTo(cx, cy + faceR * 0.12 * ease + curveDepth, cx + mouthHalfW, cy + faceR * 0.12 * ease);

        // Subtle pulse line wings connecting back to the horizontal motif
        const qreal wingLen = faceR * 0.22 * (1.0 - ease * 0.25);
        QPainterPath leftWing;
        leftWing.moveTo(cx - mouthHalfW - wingLen, cy + faceR * 0.12 * ease);
        leftWing.lineTo(cx - mouthHalfW, cy + faceR * 0.12 * ease);
        QPainterPath rightWing;
        rightWing.moveTo(cx + mouthHalfW, cy + faceR * 0.12 * ease);
        rightWing.lineTo(cx + mouthHalfW + wingLen, cy + faceR * 0.12 * ease);

        painter.setPen(QPen(softGlow, strokeW + 4.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(smilePath);
        painter.setPen(QPen(white, strokeW + 0.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(smilePath);
        painter.setPen(QPen(QColor(255, 255, 255, qRound(180.0 * (1.0 - ease * 0.5) * contentAlpha)),
                            strokeW * 0.75, Qt::SolidLine, Qt::RoundCap));
        painter.drawPath(leftWing);
        painter.drawPath(rightWing);

        // 4. Brand wordmark fading gently below the smiling face
        const qreal textProgress = std::clamp((p - 0.54) / 0.20, 0.0, 1.0);
        if (textProgress > 0.0) {
            QColor titleCol(255, 255, 255, qRound(235.0 * textProgress * contentAlpha));
            QColor subCol(212, 212, 216, qRound(180.0 * textProgress * contentAlpha));
            QFont titleFont(QStringLiteral("Microsoft YaHei UI"), 18, QFont::Bold);
            titleFont.setLetterSpacing(QFont::AbsoluteSpacing, 6.0);
            painter.setFont(titleFont);
            painter.setPen(titleCol);
            painter.drawText(QRectF(0, cy + faceR + 28, w, 34), Qt::AlignCenter, QStringLiteral("LELE PULSE"));

            QFont subFont(QStringLiteral("Microsoft YaHei UI"), 10, QFont::Normal);
            subFont.setLetterSpacing(QFont::AbsoluteSpacing, 4.0);
            painter.setFont(subFont);
            painter.setPen(subCol);
            painter.drawText(QRectF(0, cy + faceR + 62, w, 24), Qt::AlignCenter, QStringLiteral("乐 乐 声 场 · 本 地 音 乐 工 作 室"));
        }
    }

    painter.restore();
}
