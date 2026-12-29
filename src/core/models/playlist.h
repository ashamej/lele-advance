#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>

struct Playlist {
    QString id;
    QString name;
    QString description;
    QString accentColorHex = QStringLiteral("#18A89B");
    bool isSystem = false;
    qint64 createdAt = 0;
    QStringList trackIds;

    static constexpr const char *kFavoritesId = "favorites";
    static constexpr const char *kRecentId = "recent";
    static constexpr int kMaxRecentTracks = 50;
};

struct ScanFolder {
    int id = -1;
    QString folderPath;
    bool recursive = true;
    bool enabled = true;
    qint64 lastScanAt = 0;
};

Q_DECLARE_METATYPE(Playlist)
Q_DECLARE_METATYPE(ScanFolder)
