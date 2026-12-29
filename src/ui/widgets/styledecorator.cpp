#include "ui/widgets/styledecorator.h"

#include <QPainter>
#include <QPainterPath>

QPixmap StyleDecorator::loadTexture(const QString &resourcePath)
{
    static QHash<QString, QPixmap> cache;
    if (resourcePath.isEmpty()) {
        return {};
    }
    auto it = cache.constFind(resourcePath);
    if (it != cache.constEnd()) {
        return it.value();
    }
    QPixmap pm(resourcePath);
    cache.insert(resourcePath, pm);
    return pm;
}

void StyleDecorator::paintBackground(QPainter &painter, const QRect &rect, ArtStyle style)
{
    const StylePalette &p = ThemeManager::paletteFor(style);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect, p.canvas());

    if (!p.textureResource.isEmpty()) {
        const QPixmap tex = loadTexture(p.textureResource);
        if (!tex.isNull()) {
            const qreal sx = qreal(rect.width()) / tex.width();
            const qreal sy = qreal(rect.height()) / tex.height();
            const qreal scale = qMax(sx, sy);
            const int drawW = qRound(tex.width() * scale);
            const int drawH = qRound(tex.height() * scale);
            const int dx = rect.x() + (rect.width() - drawW) / 2;
            const int dy = rect.y() + (rect.height() - drawH) / 2;
            painter.setOpacity(style == ArtStyle::Memphis ? 0.90 : 0.96);
            painter.drawPixmap(QRect(dx, dy, drawW, drawH), tex);
            painter.setOpacity(1.0);
        }
    }

    const int w = rect.width();
    const int h = rect.height();

    if (style == ArtStyle::SwissInternational) {
        // Subtle architectural Swiss grid lines + top vermilion bar
        QColor gridCol(20, 20, 20, 14);
        painter.setPen(QPen(gridCol, 1));
        for (int x = 0; x < w; x += 64) {
            painter.drawLine(x, 0, x, h);
        }
        for (int y = 0; y < h; y += 64) {
            painter.drawLine(0, y, w, y);
        }
        painter.fillRect(QRect(0, 0, w, 4), p.primary());
    } else if (style == ArtStyle::BoldGeometric) {
        // Bauhaus bold architectural accents near corners
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(29, 84, 200, 26));
        painter.drawPie(QRect(w - 220, -110, 260, 260), 180 * 16, 180 * 16);
        painter.setBrush(QColor(224, 159, 31, 32));
        painter.drawRect(QRect(0, h - 120, 18, 120));
        painter.setBrush(QColor(200, 66, 50, 28));
        painter.drawEllipse(QPoint(w - 48, h - 48), 96, 96);
        painter.setPen(QPen(QColor(26, 29, 35, 22), 2));
        painter.drawLine(w - 260, 0, w, 260);
    } else if (style == ArtStyle::Memphis) {
        // Extra crisp Memphis vector accents strictly in far outer margins
        painter.setPen(QPen(p.border(), 1.5));
        painter.setBrush(p.tertiary());
        painter.drawEllipse(QPointF(w - 14, h * 0.42), 6, 6);
        painter.setBrush(p.secondary());
        QPainterPath tri;
        tri.moveTo(w - 28, h - 18);
        tri.lineTo(w - 16, h - 38);
        tri.lineTo(w - 4, h - 18);
        tri.closeSubpath();
        painter.drawPath(tri);
    }

    painter.restore();
}
