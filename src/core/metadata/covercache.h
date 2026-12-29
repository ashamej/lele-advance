#pragma once

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QPixmap>
#include <QString>

class CoverCache {
public:
    explicit CoverCache(const QString &cacheDir = QString());

    QString saveCoverImage(const QString &trackId, const QImage &image);
    QPixmap pixmapForTrack(const QString &trackId, const QString &coverCachePath, int targetSize = 128);
    void clearMemory();

private:
    QString diskPathForId(const QString &trackId) const;

    QString m_cacheDir;
    QCache<QString, QPixmap> m_cache;
    QMutex m_mutex;
};
