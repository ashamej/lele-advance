#pragma once

#include "core/models/playlist.h"
#include "core/models/track.h"
#include "core/storage/irepository.h"

#include <QMutex>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <QVector>

struct DbConfig {
    QString driver = QStringLiteral("QSQLITE");
    QString sqlitePath;
    QString mysqlHost = QStringLiteral("127.0.0.1");
    int mysqlPort = 3306;
    QString mysqlDatabase = QStringLiteral("lelepulse");
    QString mysqlUser = QStringLiteral("root");
    QString mysqlPassword;
    int connectTimeoutSec = 3;

    bool isMySql() const { return driver.compare(QStringLiteral("QMYSQL"), Qt::CaseInsensitive) == 0; }
};

struct LyricCacheEntry {
    QString trackId;
    QString lrcPath;
    QString encoding;
    int offsetMs = 0;
    qint64 updatedAt = 0;
};

class DatabaseManager : public ITrackRepository,
                        public IPlaylistRepository,
                        public IPlayQueueRepository {
public:
    explicit DatabaseManager(const QString &appDataDir = QString());
    ~DatabaseManager() override;

    bool initialize(const DbConfig &configOverride = DbConfig(), bool useOverride = false);
    void close();

    bool isOpen() const;
    bool isMySqlActive() const;
    QString activeDriver() const;
    QString activeDatabasePath() const;
    QString appDataDir() const { return m_appDataDir; }
    QString lastError() const;
    QString lastWarning() const;

    DbConfig loadDbConfig() const;
    bool saveDbConfig(const DbConfig &cfg);
    static bool testMySqlConnection(const DbConfig &cfg, QString &outError);

    // Schema & migration
    bool ensureSchema();
    int migrateLegacyJsonIfNeeded();

    // Scan folders
    int upsertScanFolder(const QString &folderPath, bool recursive = true);
    bool removeScanFolder(int folderId);
    QVector<ScanFolder> loadScanFolders() const;
    bool updateScanFolderTimestamp(int folderId, qint64 timestampMs);

    // ITrackRepository
    bool upsertTrack(const Track &track) override;
    bool upsertTracksBatch(const QVector<Track> &tracks) override;
    bool removeTrack(const QString &trackId) override;
    bool removeTracksByFolder(int folderId);
    bool clearTracks() override;
    QVector<Track> loadAllTracks() const override;
    bool setTrackMissing(const QString &trackId, bool missing);
    bool updateTrackDuration(const QString &trackId, int durationMs);
    bool updateTrackCoverCache(const QString &trackId, const QString &coverPath, bool hasEmbedded);

    // IPlaylistRepository
    bool upsertPlaylist(const Playlist &playlist) override;
    bool deletePlaylist(const QString &playlistId) override;
    bool savePlaylistTracksOrder(const QString &playlistId, const QStringList &trackIds) override;
    QVector<Playlist> loadAllPlaylists() const override;

    // IPlayQueueRepository
    bool savePlayQueue(const QStringList &trackIds, int currentIndex) override;
    QStringList loadPlayQueue(int &outCurrentIndex) const override;

    // Play history
    bool recordPlayHistory(const QString &trackId, qint64 playedAtMs, int lastPositionMs = 0);
    int playHistoryCount() const;

    // Lyric cache
    bool saveLyricCache(const LyricCacheEntry &entry);
    bool loadLyricCache(const QString &trackId, LyricCacheEntry &outEntry) const;

    // App settings
    bool setSetting(const QString &key, const QString &value);
    QString getSetting(const QString &key, const QString &defaultValue = QString()) const;

private:
    bool openSqlite(const QString &path, QString &outError);
    bool openMySql(const DbConfig &cfg, QString &outError);
    QString autoIncClause() const;
    QString upsertSql(const QString &table, const QStringList &cols, const QString &keyCol) const;
    QSqlDatabase database() const;
    bool execStatement(const QString &sql, QString *outError = nullptr);
    bool backupCorruptFile(const QString &filePath);
    int migrateLegacyLibraryJson(const QString &jsonPath, int &outSkipped);
    int migrateLegacyPlaylistsJson(const QString &jsonPath, int &outSkipped);

    QString m_appDataDir;
    QString m_connectionName;
    QString m_activeDriver;
    QString m_activeDbPath;
    QString m_lastError;
    QString m_lastWarning;
    bool m_isMySql = false;
    mutable QMutex m_mutex;
};
