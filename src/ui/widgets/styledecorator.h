#pragma once

#include "ui/theme/thememanager.h"

#include <QHash>
#include <QPixmap>
#include <QWidget>

class StyleDecorator {
public:
    static void paintBackground(QPainter &painter, const QRect &rect, ArtStyle style);

private:
    static QPixmap loadTexture(const QString &resourcePath);
};
