#pragma once

#include <QColor>
#include <QObject>
#include <QPixmap>
#include <QString>
#include <QVector>

enum class ArtStyle {
    Memphis = 0,
    SwissInternational = 1,
    BoldGeometric = 2,
    WabiSabi = 3,
    Watercolor = 4
};

struct StylePalette {
    ArtStyle style = ArtStyle::Memphis;
    QString id;
    QString name;
    QString shortName;
    QString canvasHex;
    QString surfaceHex;
    QString surfaceAltHex;
    QString sidebarHex;
    QString textHex;
    QString textMutedHex;
    QString borderHex;
    QString primaryHex;
    QString secondaryHex;
    QString tertiaryHex;
    QString badgeBgHex;
    int borderWidth = 2;
    int radiusCard = 14;
    int radiusButton = 10;
    int radiusInput = 12;
    bool hardGraphicShadow = false;
    QString fontFamily;
    QString textureResource;
    static QColor parseColor(const QString &css);
    QColor canvas() const { return parseColor(canvasHex); }
    QColor surface() const { return parseColor(surfaceHex); }
    QColor text() const { return parseColor(textHex); }
    QColor textMuted() const { return parseColor(textMutedHex); }
    QColor border() const { return parseColor(borderHex); }
    QColor primary() const { return parseColor(primaryHex); }
    QColor secondary() const { return parseColor(secondaryHex); }
    QColor tertiary() const { return parseColor(tertiaryHex); }
    QColor surfaceAlt() const { return parseColor(surfaceAltHex); }
};

class ThemeManager : public QObject {
    Q_OBJECT
public:
    static ThemeManager &instance();

    ArtStyle currentStyle() const { return m_currentStyle; }
    const StylePalette &palette() const;
    static const StylePalette &paletteFor(ArtStyle style);
    static QVector<ArtStyle> allStyles();
    static ArtStyle styleFromId(const QString &id);

    void setStyle(ArtStyle style);
    QString buildStyleSheet() const;
    QPixmap generateFallbackCover(const QString &title, const QString &artist, int size = 256) const;

signals:
    void styleChanged(ArtStyle style);

private:
    explicit ThemeManager(QObject *parent = nullptr);
    ArtStyle m_currentStyle = ArtStyle::Memphis;
};
