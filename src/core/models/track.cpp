#include "core/models/track.h"

#include <QFileInfo>

bool Track::isValid() const
{
    return !id.trimmed().isEmpty() && !filePath.trimmed().isEmpty();
}

QString Track::displayTitle() const
{
    const QString t = title.trimmed();
    if (!t.isEmpty()) {
        return t;
    }
    const QString base = QFileInfo(filePath).completeBaseName().trimmed();
    return base.isEmpty() ? QStringLiteral("未命名音频") : base;
}

QString Track::displayArtist() const
{
    const QString a = artist.trimmed();
    return a.isEmpty() ? QStringLiteral("未知艺术家") : a;
}

QString Track::displayAlbum() const
{
    const QString al = album.trimmed();
    return al.isEmpty() ? QStringLiteral("本地音乐") : al;
}

QString Track::formatBadge() const
{
    const QString ext = QFileInfo(filePath).suffix().trimmed().toUpper();
    return ext.isEmpty() ? QStringLiteral("AUDIO") : ext;
}

QString Track::formattedDuration() const
{
    return formatMs(durationMs);
}

QJsonObject Track::toJson() const
{
    QJsonObject obj;
    obj[QStringLiteral("id")] = id;
    obj[QStringLiteral("folderId")] = folderId;
    obj[QStringLiteral("sourceType")] = sourceType;
    obj[QStringLiteral("title")] = title;
    obj[QStringLiteral("artist")] = artist;
    obj[QStringLiteral("album")] = album;
    obj[QStringLiteral("durationMs")] = durationMs;
    obj[QStringLiteral("filePath")] = filePath;
    obj[QStringLiteral("coverCachePath")] = coverCachePath;
    obj[QStringLiteral("hasEmbeddedCover")] = hasEmbeddedCover;
    obj[QStringLiteral("isMissing")] = isMissing;
    obj[QStringLiteral("addedAt")] = addedAt;
    return obj;
}

Track Track::fromJson(const QJsonObject &obj)
{
    Track t;
    t.filePath = obj.value(QStringLiteral("filePath")).toString();
    if (t.filePath.isEmpty()) {
        t.filePath = obj.value(QStringLiteral("file_path")).toString();
    }
    t.id = obj.value(QStringLiteral("id")).toString();
    if (t.id.isEmpty() && !t.filePath.isEmpty()) {
        const QFileInfo fi(t.filePath);
        const QString canon = fi.exists() ? fi.canonicalFilePath() : fi.absoluteFilePath();
        t.id = makeLocalId(canon);
    }
    t.folderId = obj.value(QStringLiteral("folderId")).toInt(-1);
    t.sourceType = obj.value(QStringLiteral("sourceType")).toString(QStringLiteral("local"));
    t.title = obj.value(QStringLiteral("title")).toString();
    t.artist = obj.value(QStringLiteral("artist")).toString();
    t.album = obj.value(QStringLiteral("album")).toString();
    t.durationMs = obj.value(QStringLiteral("durationMs")).toInt(
        obj.value(QStringLiteral("duration_ms")).toInt(0));
    t.coverCachePath = obj.value(QStringLiteral("coverCachePath")).toString(
        obj.value(QStringLiteral("cover_cache_path")).toString());
    t.hasEmbeddedCover = obj.value(QStringLiteral("hasEmbeddedCover")).toBool(
        obj.value(QStringLiteral("has_embedded_cover")).toBool(false));
    t.isMissing = obj.value(QStringLiteral("isMissing")).toBool(
        obj.value(QStringLiteral("is_missing")).toBool(false));
    t.addedAt = static_cast<qint64>(obj.value(QStringLiteral("addedAt")).toDouble(0));
    return t;
}

QString Track::makeLocalId(const QString &canonicalPath)
{
    return QStringLiteral("local:") + canonicalPath;
}

QString Track::formatMs(qint64 ms)
{
    if (ms <= 0) {
        return QStringLiteral("00:00");
    }
    const qint64 totalSec = ms / 1000;
    const qint64 hours = totalSec / 3600;
    const qint64 minutes = (totalSec % 3600) / 60;
    const qint64 seconds = totalSec % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}
