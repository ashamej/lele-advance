#include "core/models/track.h"
#include "ui/theme/thememanager.h"

#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QCryptographicHash>
#include <QRegularExpression>

QColor StylePalette::parseColor(const QString &css)
{
    const QString s = css.trimmed();
    if (s.startsWith(QLatin1String("rgba("), Qt::CaseInsensitive) && s.endsWith(QLatin1Char(')'))) {
        const QString inner = s.mid(5, s.length() - 6);
        const QStringList parts = inner.split(QLatin1Char(','));
        if (parts.size() == 4) {
            const int r = qBound(0, parts[0].trimmed().toInt(), 255);
            const int g = qBound(0, parts[1].trimmed().toInt(), 255);
            const int b = qBound(0, parts[2].trimmed().toInt(), 255);
            const double rawA = parts[3].trimmed().toDouble();
            const int a = (rawA <= 1.0 && parts[3].contains(QLatin1Char('.')))
                ? qBound(0, qRound(rawA * 255.0), 255)
                : qBound(0, qRound(rawA), 255);
            return QColor(r, g, b, a);
        }
    }
    QColor c(s);
    return c.isValid() ? c : QColor(255, 255, 255);
}

namespace {

QVector<StylePalette> buildPalettes()
{
    QVector<StylePalette> list;
    list.reserve(5);

    // 0: 孟菲斯风格 (Memphis Pop Studio)
    StylePalette memphis;
    memphis.style = ArtStyle::Memphis;
    memphis.id = QStringLiteral("memphis");
    memphis.name = QStringLiteral("孟菲斯风");
    memphis.shortName = QStringLiteral("孟菲斯");
    memphis.canvasHex = QStringLiteral("#FFF9EE");
    memphis.surfaceHex = QStringLiteral("#FFFFFF");
    memphis.surfaceAltHex = QStringLiteral("#FFF1DE");
    memphis.sidebarHex = QStringLiteral("#FCF5E8");
    memphis.textHex = QStringLiteral("#1E1B24");
    memphis.textMutedHex = QStringLiteral("#5C5568");
    memphis.borderHex = QStringLiteral("#1E1B24");
    memphis.primaryHex = QStringLiteral("#FF5D5D");
    memphis.secondaryHex = QStringLiteral("#18A89B");
    memphis.tertiaryHex = QStringLiteral("#F5C438");
    memphis.badgeBgHex = QStringLiteral("#FFE8C8");
    memphis.borderWidth = 2;
    memphis.radiusCard = 16;
    memphis.radiusButton = 10;
    memphis.radiusInput = 12;
    memphis.hardGraphicShadow = true;
    memphis.fontFamily = QStringLiteral("'Microsoft YaHei UI', 'Segoe UI', sans-serif");
    memphis.textureResource = QStringLiteral(":/images/memphis_pattern.png");
    list.append(memphis);

    // 1: 瑞士国际风 (Swiss International)
    StylePalette swiss;
    swiss.style = ArtStyle::SwissInternational;
    swiss.id = QStringLiteral("swiss");
    swiss.name = QStringLiteral("瑞士国际风");
    swiss.shortName = QStringLiteral("瑞士");
    swiss.canvasHex = QStringLiteral("#F4F4F2");
    swiss.surfaceHex = QStringLiteral("#FFFFFF");
    swiss.surfaceAltHex = QStringLiteral("#EAEAE6");
    swiss.sidebarHex = QStringLiteral("#EFEFED");
    swiss.textHex = QStringLiteral("#141414");
    swiss.textMutedHex = QStringLiteral("#595959");
    swiss.borderHex = QStringLiteral("#141414");
    swiss.primaryHex = QStringLiteral("#D62828");
    swiss.secondaryHex = QStringLiteral("#1F2933");
    swiss.tertiaryHex = QStringLiteral("#D4D4CE");
    swiss.badgeBgHex = QStringLiteral("#EAEAE6");
    // Geometry is shared by every style so switching themes never moves or
    // reshapes controls. Styles differ through palette, texture and artwork.
    swiss.borderWidth = 2;
    swiss.radiusCard = 16;
    swiss.radiusButton = 10;
    swiss.radiusInput = 12;
    swiss.hardGraphicShadow = false;
    swiss.fontFamily = QStringLiteral("'Microsoft YaHei UI', 'Helvetica Neue', 'Arial', sans-serif");
    swiss.textureResource.clear();
    list.append(swiss);

    // 2: 几何大胆风 (Bold Geometric / Bauhaus)
    StylePalette geo;
    geo.style = ArtStyle::BoldGeometric;
    geo.id = QStringLiteral("geometric");
    geo.name = QStringLiteral("几何大胆风");
    geo.shortName = QStringLiteral("几何");
    geo.canvasHex = QStringLiteral("#F2ECE1");
    geo.surfaceHex = QStringLiteral("#FBF8F3");
    geo.surfaceAltHex = QStringLiteral("#E7DFCE");
    geo.sidebarHex = QStringLiteral("#ECE4D5");
    geo.textHex = QStringLiteral("#1A1D23");
    geo.textMutedHex = QStringLiteral("#4E5663");
    geo.borderHex = QStringLiteral("#1A1D23");
    geo.primaryHex = QStringLiteral("#1D54C8");
    geo.secondaryHex = QStringLiteral("#C84232");
    geo.tertiaryHex = QStringLiteral("#E09F1F");
    geo.badgeBgHex = QStringLiteral("#E1E8F7");
    geo.borderWidth = 2;
    geo.radiusCard = 16;
    geo.radiusButton = 10;
    geo.radiusInput = 12;
    geo.hardGraphicShadow = true;
    geo.fontFamily = QStringLiteral("'Bahnschrift', 'Microsoft YaHei UI', 'Segoe UI', sans-serif");
    geo.textureResource.clear();
    list.append(geo);

    // 3: 侘寂风 (Wabi-Sabi)
    StylePalette wabi;
    wabi.style = ArtStyle::WabiSabi;
    wabi.id = QStringLiteral("wabisabi");
    wabi.name = QStringLiteral("侘寂风");
    wabi.shortName = QStringLiteral("侘寂");
    wabi.canvasHex = QStringLiteral("#EFEAE1");
    wabi.surfaceHex = QStringLiteral("#F7F3EC");
    wabi.surfaceAltHex = QStringLiteral("#E7E0D4");
    wabi.sidebarHex = QStringLiteral("#EAE3D7");
    wabi.textHex = QStringLiteral("#2D2926");
    wabi.textMutedHex = QStringLiteral("#6F675E");
    wabi.borderHex = QStringLiteral("#CFC5B6");
    wabi.primaryHex = QStringLiteral("#9C5E44");
    wabi.secondaryHex = QStringLiteral("#6D7869");
    wabi.tertiaryHex = QStringLiteral("#C7B8A1");
    wabi.badgeBgHex = QStringLiteral("#E6DDD0");
    wabi.borderWidth = 2;
    wabi.radiusCard = 16;
    wabi.radiusButton = 10;
    wabi.radiusInput = 12;
    wabi.hardGraphicShadow = false;
    wabi.fontFamily = QStringLiteral("'Microsoft YaHei UI', 'Segoe UI', sans-serif");
    wabi.textureResource = QStringLiteral(":/images/wabisabi_paper.png");
    list.append(wabi);

    // 4: 水彩艺术风 (Watercolor Art)
    StylePalette water;
    water.style = ArtStyle::Watercolor;
    water.id = QStringLiteral("watercolor");
    water.name = QStringLiteral("水彩艺术风");
    water.shortName = QStringLiteral("水彩");
    water.canvasHex = QStringLiteral("#F8F6F2");
    water.surfaceHex = QStringLiteral("rgba(255, 255, 255, 0.84)");
    water.surfaceAltHex = QStringLiteral("rgba(231, 241, 246, 0.82)");
    water.sidebarHex = QStringLiteral("rgba(248, 250, 251, 0.78)");
    water.textHex = QStringLiteral("#24313D");
    water.textMutedHex = QStringLiteral("#5C6D7B");
    water.borderHex = QStringLiteral("rgba(45, 125, 154, 0.28)");
    water.primaryHex = QStringLiteral("#2D7D9A");
    water.secondaryHex = QStringLiteral("#C96D76");
    water.tertiaryHex = QStringLiteral("#9CC3C9");
    water.badgeBgHex = QStringLiteral("rgba(45, 125, 154, 0.14)");
    water.borderWidth = 2;
    water.radiusCard = 16;
    water.radiusButton = 10;
    water.radiusInput = 12;
    water.hardGraphicShadow = false;
    water.fontFamily = QStringLiteral("'Microsoft YaHei UI', 'Segoe UI', sans-serif");
    water.textureResource = QStringLiteral(":/images/watercolor_bg.png");
    list.append(water);

    return list;
}

} // namespace

ThemeManager &ThemeManager::instance()
{
    static ThemeManager inst;
    return inst;
}

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
{
}

const StylePalette &ThemeManager::paletteFor(ArtStyle style)
{
    static const QVector<StylePalette> kPalettes = buildPalettes();
    const int idx = qBound(0, static_cast<int>(style), kPalettes.size() - 1);
    return kPalettes[idx];
}

const StylePalette &ThemeManager::palette() const
{
    return paletteFor(m_currentStyle);
}

QVector<ArtStyle> ThemeManager::allStyles()
{
    return {
        ArtStyle::Memphis,
        ArtStyle::SwissInternational,
        ArtStyle::BoldGeometric,
        ArtStyle::WabiSabi,
        ArtStyle::Watercolor
    };
}

ArtStyle ThemeManager::styleFromId(const QString &id)
{
    const QString key = id.trimmed().toLower();
    for (ArtStyle s : allStyles()) {
        if (paletteFor(s).id == key) {
            return s;
        }
    }
    return ArtStyle::Memphis;
}

void ThemeManager::setStyle(ArtStyle style)
{
    if (m_currentStyle == style) {
        return;
    }
    m_currentStyle = style;
    emit styleChanged(style);
}

QString ThemeManager::buildStyleSheet() const
{
    const StylePalette &p = palette();
    const QString bw = QString::number(p.borderWidth);
    const QString rCard = QString::number(p.radiusCard);
    const QString rBtn = QString::number(p.radiusButton);
    const QString rInput = QString::number(p.radiusInput);

    return QStringLiteral(R"(
        QWidget {
            color: %1;
            font-family: %2;
            font-size: 13px;
        }
        QDialog {
            background-color: %3;
        }
        QLabel {
            background: transparent;
        }
        #TopBarWidget {
            background-color: %4;
            border-bottom: %5px solid %6;
        }
        #SidebarWidget {
            background-color: %7;
            border-right: %5px solid %6;
        }
        #ContentCard, #HeroCard, #PlayerDockCard, #VinylCard, #QueuePanel, #LyricPanel {
            background-color: %4;
            border: %5px solid %6;
            border-radius: %8px;
        }
        #ZShowcaseCard {
            background-color: %4;
            border: %5px solid %6;
            border-radius: %8px;
        }
        #ZShowcaseHero {
            background-color: %9;
            border: %5px solid %6;
            border-radius: %8px;
        }
        #SearchInput {
            background-color: %4;
            border: %5px solid %6;
            border-radius: %10px;
            padding: 6px 12px;
            color: %1;
            selection-background-color: %11;
            selection-color: #FFFFFF;
        }
        #SearchInput:focus {
            border-color: %12;
        }
        QLineEdit, QTextEdit, QSpinBox {
            background-color: %4;
            border: %5px solid %6;
            border-radius: %10px;
            padding: 6px 10px;
            color: %1;
        }
        QLineEdit:focus, QTextEdit:focus, QSpinBox:focus {
            border-color: %12;
        }
        QPushButton {
            background-color: %4;
            border: %5px solid %6;
            border-radius: %13px;
            padding: 6px 12px;
            color: %1;
            font-weight: 600;
        }
        QPushButton:hover {
            background-color: %9;
        }
        QPushButton:pressed {
            background-color: %14;
        }
        QPushButton:disabled {
            color: %15;
            border-color: %14;
        }
        QPushButton#PrimaryButton {
            background-color: %11;
            color: #FFFFFF;
            border: %5px solid %6;
            border-radius: %13px;
            padding: 6px 10px;
            font-weight: 700;
        }
        QPushButton#PrimaryButton:hover {
            background-color: %12;
        }
        #TopBarWidget QPushButton {
            padding: 4px 6px;
        }
        #TopBarWidget QPushButton#PrimaryButton {
            padding: 4px 8px;
        }
        QPushButton#PlayCircleButton {
            background-color: %11;
            color: #FFFFFF;
            border: %5px solid %6;
            border-radius: 22px;
            font-size: 16px;
            font-weight: 700;
            padding: 0px;
        }
        QPushButton#PlayCircleButton:hover {
            background-color: %12;
        }
        QPushButton#GhostButton {
            background-color: transparent;
            border: 1px solid transparent;
            border-radius: %13px;
            color: %15;
            padding: 4px 6px;
            font-weight: 500;
        }
        QPushButton#GhostButton:hover {
            background-color: %9;
            color: %1;
            border: 1px solid %6;
        }
        QPushButton#IconButton {
            background-color: transparent;
            border: 1px solid transparent;
            border-radius: %13px;
            color: %1;
            padding: 4px 6px;
            font-weight: 600;
        }
        QPushButton#IconButton:hover {
            background-color: %9;
            border: 1px solid %6;
        }
        QPushButton#SmallSquareBtn {
            background-color: %4;
            border: 1px solid %6;
            border-radius: 6px;
            color: %1;
            padding: 0px;
            font-size: 13px;
            font-weight: 700;
        }
        QPushButton#SmallSquareBtn:hover {
            background-color: %9;
        }
        QPushButton#SmallSquareBtn:disabled {
            color: %14;
            border-color: %14;
            background-color: transparent;
        }
        QPushButton#StylePill {
            background-color: transparent;
            border: 1px solid transparent;
            border-radius: 12px;
            padding: 4px 6px;
            color: %15;
            font-size: 11px;
            font-weight: 600;
        }
        QPushButton#StylePill:hover {
            background-color: %9;
            color: %1;
        }
        QPushButton#StylePill[active="true"] {
            background-color: %1;
            color: #FFFFFF;
            border: 1px solid %1;
        }
        QPushButton#SegmentBtn {
            background-color: transparent;
            border: none;
            border-radius: %13px;
            padding: 4px 5px;
            color: %15;
            font-size: 11px;
            font-weight: 600;
        }
        QPushButton#SegmentBtn[active="true"] {
            background-color: %12;
            color: #FFFFFF;
        }
        QFrame#SegmentGroup {
            background-color: %4;
            border: %5px solid %6;
            border-radius: %13px;
        }
        QPushButton#NavItem {
            background-color: transparent;
            border: %5px solid transparent;
            border-radius: %13px;
            text-align: left;
            padding: 8px 12px;
            color: %1;
            font-weight: 500;
        }
        QPushButton#NavItem:hover {
            background-color: %9;
        }
        QPushButton#NavItem[active="true"] {
            background-color: %4;
            border: %5px solid %6;
            color: %1;
            font-weight: 700;
        }
        #HitBadge {
            background-color: %14;
            color: %1;
            border: 1px solid %6;
            border-radius: 10px;
            padding: 2px 8px;
            font-size: 11px;
            font-weight: 700;
        }
        #MissingBadge {
            background-color: #FCE8E6;
            color: #B42318;
            border: 1px solid #B42318;
            border-radius: 10px;
            padding: 2px 10px;
            font-size: 11px;
            font-weight: 600;
        }
        #FormatBadge {
            background-color: %16;
            color: %1;
            border: 1px solid %6;
            border-radius: 6px;
            padding: 2px 7px;
            font-family: 'Cascadia Mono', 'Consolas', monospace;
            font-size: 11px;
            font-weight: 700;
        }
        QTableWidget {
            background-color: transparent;
            border: none;
            gridline-color: transparent;
            selection-background-color: %9;
            selection-color: %1;
            outline: none;
        }
        QTableWidget::item {
            border-bottom: 1px solid rgba(120, 120, 120, 40);
            padding: 4px 8px;
        }
        QTableWidget::item:selected {
            background-color: %9;
            color: %1;
        }
        QHeaderView::section {
            background-color: transparent;
            color: %15;
            border: none;
            border-bottom: %5px solid %6;
            padding: 8px 8px;
            font-size: 12px;
            font-weight: 700;
            text-align: left;
        }
        QListWidget {
            background-color: transparent;
            border: none;
            outline: none;
        }
        QListWidget::item {
            border-radius: %13px;
            padding: 6px 8px;
            margin: 2px 0px;
        }
        QListWidget::item:selected {
            background-color: %9;
            color: %1;
        }
        QProgressBar {
            background-color: %9;
            border: 1px solid %6;
            border-radius: 4px;
            height: 7px;
            text-align: center;
        }
        QProgressBar::chunk {
            background-color: %12;
            border-radius: 3px;
        }
        QScrollArea {
            background: transparent;
            border: none;
        }
        QScrollArea::viewport {
            background: transparent;
        }
        QWidget#ScrollContent {
            background: transparent;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 8px;
            margin: 2px;
        }
        QScrollBar::handle:vertical {
            background: %14;
            border-radius: 4px;
            min-height: 28px;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0px;
        }
        QScrollBar:horizontal {
            background: transparent;
            height: 8px;
        }
        QScrollBar::handle:horizontal {
            background: %14;
            border-radius: 4px;
            min-width: 28px;
        }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
            width: 0px;
        }
        QMenu {
            background-color: %4;
            border: %5px solid %6;
            border-radius: 10px;
            padding: 6px;
        }
        QMenu::item {
            padding: 6px 18px;
            border-radius: 6px;
            color: %1;
        }
        QMenu::item:selected {
            background-color: %11;
            color: #FFFFFF;
        }
    )")
        .arg(p.textHex,        // %1
             p.fontFamily,     // %2
             p.canvasHex,      // %3
             p.surfaceHex,     // %4
             bw,               // %5
             p.borderHex,      // %6
             p.sidebarHex,     // %7
             rCard,            // %8
             p.surfaceAltHex,  // %9
             rInput,           // %10
             p.primaryHex,     // %11
             p.secondaryHex,   // %12
             rBtn,             // %13
             p.tertiaryHex,    // %14
             p.textMutedHex,   // %15
             p.badgeBgHex);    // %16
}

QPixmap ThemeManager::generateFallbackCover(const QString &title, const QString &artist, int size) const
{
    QPixmap pm(size, size);
    const StylePalette &p = palette();
    pm.fill(p.canvas());

    QPainter painter(&pm);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QByteArray h = QCryptographicHash::hash((title + artist).toUtf8(), QCryptographicHash::Md5);
    const quint8 v0 = static_cast<quint8>(h[0]);
    const quint8 v1 = static_cast<quint8>(h[1]);
    const qreal s = size;

    if (p.style == ArtStyle::Memphis) {
        QPixmap art(QStringLiteral(":/images/default_cover_art.png"));
        if (!art.isNull()) {
            painter.drawPixmap(0, 0, art.scaled(size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
            return pm;
        }
    }

    // Style-specific geometric vinyl cover fallback
    QColor bg = p.canvas();
    if (v0 % 3 == 0) {
        bg = p.surfaceAlt();
    } else if (v0 % 3 == 1) {
        bg = p.canvas();
    }
    painter.fillRect(pm.rect(), bg);

    // Concentric vinyl arcs
    painter.setPen(QPen(p.text(), qMax(1.0, s * 0.008)));
    painter.setBrush(Qt::NoBrush);
    for (int i = 0; i < 6; ++i) {
        const qreal r = s * (0.20 + i * 0.048);
        painter.drawEllipse(QPointF(s * 0.5, s * 0.5), r, r);
    }

    // Color blocks according to style
    painter.setPen(Qt::NoPen);
    painter.setBrush(p.primary());
    const qreal cx = s * (0.28 + (v0 % 35) / 100.0);
    const qreal cy = s * (0.30 + (v1 % 35) / 100.0);
    painter.drawEllipse(QPointF(cx, cy), s * 0.16, s * 0.16);

    painter.setBrush(p.secondary());
    if (p.style == ArtStyle::SwissInternational || p.style == ArtStyle::BoldGeometric) {
        painter.drawRect(QRectF(s * 0.52, s * 0.52, s * 0.30, s * 0.30));
    } else {
        painter.drawPie(QRectF(s * 0.44, s * 0.44, s * 0.38, s * 0.38), 0, 180 * 16);
    }

    painter.setBrush(p.tertiary());
    painter.drawEllipse(QPointF(s * 0.28, s * 0.72), s * 0.06, s * 0.06);

    if (p.borderWidth > 0) {
        painter.setPen(QPen(p.border(), qMax(1.0, s * 0.015)));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(QRectF(0, 0, s, s));
    }

    return pm;
}
