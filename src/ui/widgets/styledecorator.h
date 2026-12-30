#pragma once

#include "ui/theme/thememanager.h"

#include <QHash>
#include <QPixmap>
#include <QWidget>

class StyleDecorator {
public:
    static void paintBackground(QPainter &painter, const QRect &rect, ArtStyle style,
                                const QRect &dirtyRect = QRect());

private:
    static QPixmap loadTexture(const QString &resourcePath);
    static QPixmap renderCachedBackground(const QSize &logicalSize, qreal dpr, ArtStyle style);
};
