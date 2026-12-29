#pragma once

#include <QColor>
#include <QPixmap>
#include <QPoint>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

class BaeMotionLibrary {
public:
    static BaeMotionLibrary &instance();

    void ensureLoaded();
    bool hasSplashFrames() const { return !m_splashFrames.isEmpty(); }
    int splashFrameCount() const { return m_splashFrames.size(); }
    QPixmap splashFrame(int index) const;

    bool hasPulseFrames() const { return !m_pulseFrames.isEmpty(); }
    int pulseFrameCount() const { return m_pulseFrames.size(); }
    QPixmap pulseFrameTinted(int index, const QColor &tint) const;

    bool hasSparkFrames() const { return !m_sparkFrames.isEmpty(); }
    int sparkFrameCount() const { return m_sparkFrames.size(); }
    QPixmap sparkFrameTinted(int index, const QColor &tint) const;

    static QPixmap tintPixmap(const QPixmap &src, const QColor &color);

private:
    BaeMotionLibrary() = default;
    QVector<QPixmap> loadSequence(const QString &prefix, const QString &ext, int count, int digits = 4);

    bool m_loaded = false;
    QVector<QPixmap> m_splashFrames;
    QVector<QPixmap> m_pulseFrames;
    QVector<QPixmap> m_sparkFrames;
    mutable QRgb m_cachedPulseRgb = 0;
    mutable QVector<QPixmap> m_tintedPulseFrames;
    mutable QRgb m_cachedSparkRgb = 0;
    mutable QVector<QPixmap> m_tintedSparkFrames;
};

class SparkBurstOverlay : public QWidget {
    Q_OBJECT
public:
    explicit SparkBurstOverlay(QWidget *parent = nullptr);

    void triggerAtGlobal(const QPoint &globalPos, const QColor &tint, int displaySize = 112);
    void triggerAtLocal(const QPoint &localPos, const QColor &tint, int displaySize = 112);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Burst {
        QPoint center;
        QColor tint;
        int size = 112;
        int frame = 0;
    };

    QVector<Burst> m_bursts;
    QTimer *m_timer = nullptr;
};
