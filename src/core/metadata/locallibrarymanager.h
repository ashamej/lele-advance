#pragma once

#include "core/metadata/covercache.h"
#include "core/models/track.h"
#include "core/storage/databasemanager.h"
#include "core/structures/tracktrieindex.h"

#include <QHash>
#include <QObject>
#include <QThreadPool>
#include <QVector>
#include <atomic>

class LocalLibraryManager : public QObject {
    Q_OBJECT
public:
    explicit LocalLibraryManager(DatabaseManager *db, CoverCache *coverCache, QObject *parent = nullptr);
    ~LocalLibraryManager() override;

    void loadFromDatabase();
    void importFolder(const QString &folderPath, bool recursive = true);
    void importFiles(const QStringList &filePaths);
    void rescanAllFolders();
    void abortScan();
    bool waitForScanFinished(int timeoutMs = 15000);
    bool isScanning() const { return m_scanning.load(); }

    int verifyFilesExistence();
    int cleanMissingTracks();
    bool removeTrack(const QString &trackId);
    bool removeFolder(int folderId);
    bool clearLibrary();
    void updateTrackDuration(const QString &trackId, int durationMs);

    QVector<Track> allTracks() const { return m_tracks; }
    bool findTrack(const QString &trackId, Track &outTrack) const;
    QVector<Track> search(const QString &keyword) const;
    QVector<ScanFolder> scanFolders() const;
    int missingCount() const;
    qint64 totalDurationMs() const;

    const TrackTrieIndex &trieIndex() const { return m_trie; }

signals:
    void scanStarted(int estimatedTotal);
    void scanProgress(int current, int total, const QString &currentFile);
    void scanFinished(int addedCount, int skippedCount);
    void libraryChanged();
    void statusMessage(const QString &message, bool isError);

private:
    void startScanTask(const QVector<QPair<int, QString>> &folderTargets, const QStringList &explicitFiles);
    void commitScannedBatch(const QVector<Track> &newTracks, int skippedCount);

    DatabaseManager *m_db = nullptr;
    CoverCache *m_coverCache = nullptr;
    QVector<Track> m_tracks;
    QHash<QString, int> m_indexById;
    TrackTrieIndex m_trie;
    QThreadPool m_pool;
    std::atomic<bool> m_abortFlag{false};
    std::atomic<bool> m_scanning{false};
};
