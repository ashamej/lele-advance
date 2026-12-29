#pragma once

#include <QJsonObject>
#include <QMetaType>
#include <QString>

struct Track {
    QString id;
    int folderId = -1;
    QString sourceType = QStringLiteral("local");
    QString title;
    QString artist;
    QString album;
    int durationMs = 0;
    QString filePath;
    QString coverCachePath;
    bool hasEmbeddedCover = false;
    bool isMissing = false;
    qint64 addedAt = 0;

    bool isValid() const;
    QString displayTitle() const;
    QString displayArtist() const;
    QString displayAlbum() const;
    QString formatBadge() const;
    QString formattedDuration() const;
    QJsonObject toJson() const;
    static Track fromJson(const QJsonObject &obj);
    static QString makeLocalId(const QString &canonicalPath);
    static QString formatMs(qint64 ms);
};

Q_DECLARE_METATYPE(Track)
