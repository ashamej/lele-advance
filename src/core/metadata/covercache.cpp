#include "core/metadata/covercache.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QStandardPaths>

CoverCache::CoverCache(const QString &cacheDir)
    : m_cacheDir(cacheDir)
{
    if (m_cacheDir.isEmpty()) {
        m_cacheDir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                         .filePath(QStringLiteral("covers"));
    }
    QDir().mkpath(m_cacheDir);
    m_cache.setMaxCost(220);
}

QString CoverCache::diskPathForId(const QString &trackId) const
{
    const QByteArray hash = QCryptographicHash::hash(trackId.toUtf8(), QCryptographicHash::Sha1).toHex();
    return QDir(m_cacheDir).filePath(QString::fromLatin1(hash) + QStringLiteral(".png"));
}

QString CoverCache::saveCoverImage(const QString &trackId, const QImage &image)
{
    if (trackId.isEmpty() || image.isNull()) {
        return {};
    }
    QDir().mkpath(m_cacheDir);
    const QString path = diskPathForId(trackId);
    const QImage scaled = image.width() > 512 || image.height() > 512
        ? image.scaled(512, 512, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
        : image;
    if (!scaled.save(path, "PNG")) {
        return {};
    }
    return path;
}

QPixmap CoverCache::pixmapForTrack(const QString &trackId, const QString &coverCachePath, int targetSize)
{
    if (coverCachePath.isEmpty() || !QFileInfo::exists(coverCachePath)) {
        return {};
    }
    const QString key = QStringLiteral("%1@%2").arg(trackId).arg(targetSize);
    {
        QMutexLocker locker(&m_mutex);
        if (QPixmap *hit = m_cache.object(key)) {
            return *hit;
        }
    }
    QPixmap raw;
    if (!raw.load(coverCachePath) || raw.isNull()) {
        return {};
    }
    QPixmap scaled = raw.scaled(targetSize, targetSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    if (scaled.width() > targetSize || scaled.height() > targetSize) {
        const int x = (scaled.width() - targetSize) / 2;
        const int y = (scaled.height() - targetSize) / 2;
        scaled = scaled.copy(x, y, targetSize, targetSize);
    }
    {
        QMutexLocker locker(&m_mutex);
        m_cache.insert(key, new QPixmap(scaled));
    }
    return scaled;
}

void CoverCache::clearMemory()
{
    QMutexLocker locker(&m_mutex);
    m_cache.clear();
}
