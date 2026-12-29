#include "core/metadata/locallibrarymanager.h"

#include "core/metadata/localmetadatareader.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMetaObject>
#include <QRunnable>
#include <QSet>
#include <algorithm>
#include <thread>

LocalLibraryManager::LocalLibraryManager(DatabaseManager *db, CoverCache *coverCache, QObject *parent)
    : QObject(parent)
    , m_db(db)
    , m_coverCache(coverCache)
{
    const int threads = std::max(1, std::min(QThread::idealThreadCount(), 4));
    m_pool.setMaxThreadCount(threads);
}

LocalLibraryManager::~LocalLibraryManager()
{
    abortScan();
    m_pool.waitForDone(5000);
}

void LocalLibraryManager::loadFromDatabase()
{
    m_tracks = m_db ? m_db->loadAllTracks() : QVector<Track>{};
    m_indexById.clear();
    m_indexById.reserve(m_tracks.size());
    for (int i = 0; i < m_tracks.size(); ++i) {
        m_indexById.insert(m_tracks[i].id, i);
    }
    m_trie.rebuild(m_tracks);
    emit libraryChanged();
}

void LocalLibraryManager::importFolder(const QString &folderPath, bool recursive)
{
    const QFileInfo fi(folderPath);
    if (!fi.exists() || !fi.isDir()) {
        emit statusMessage(QStringLiteral("E1101：所选目录不存在或无法读取"), true);
        return;
    }
    const int folderId = m_db ? m_db->upsertScanFolder(fi.canonicalFilePath().isEmpty()
                                                           ? fi.absoluteFilePath()
                                                           : fi.canonicalFilePath(),
                                                       recursive)
                              : -1;
    startScanTask({qMakePair(folderId, fi.canonicalFilePath())}, {});
}

void LocalLibraryManager::importFiles(const QStringList &filePaths)
{
    if (filePaths.isEmpty()) {
        return;
    }
    startScanTask({}, filePaths);
}

void LocalLibraryManager::rescanAllFolders()
{
    if (!m_db) {
        return;
    }
    const QVector<ScanFolder> folders = m_db->loadScanFolders();
    if (folders.isEmpty()) {
        emit statusMessage(QStringLiteral("尚未登记本地扫描目录，请先导入文件夹"), false);
        return;
    }
    QVector<QPair<int, QString>> targets;
    for (const ScanFolder &f : folders) {
        if (f.enabled) {
            targets.append(qMakePair(f.id, f.folderPath));
        }
    }
    startScanTask(targets, {});
}

void LocalLibraryManager::abortScan()
{
    m_abortFlag.store(true);
}

bool LocalLibraryManager::waitForScanFinished(int timeoutMs)
{
    return m_pool.waitForDone(timeoutMs);
}

void LocalLibraryManager::startScanTask(const QVector<QPair<int, QString>> &folderTargets,
                                        const QStringList &explicitFiles)
{
    if (m_scanning.exchange(true)) {
        emit statusMessage(QStringLiteral("后台扫描正在进行中，请稍候"), false);
        return;
    }
    m_abortFlag.store(false);

    // Snapshot existing IDs on main thread for idempotent deduplication
    QSet<QString> existingIds;
    existingIds.reserve(m_tracks.size());
    for (const Track &t : m_tracks) {
        existingIds.insert(t.id);
    }

    auto *task = QRunnable::create([this, folderTargets, explicitFiles, existingIds]() mutable {
        struct PendingFile {
            int folderId = -1;
            QString path;
        };

        QVector<PendingFile> candidates;
        int skipped = 0;

        for (const auto &ft : folderTargets) {
            if (m_abortFlag.load()) {
                break;
            }
            const QFileInfo dirInfo(ft.second);
            if (!dirInfo.exists() || !dirInfo.isDir()) {
                ++skipped;
                QMetaObject::invokeMethod(this, [this, path = ft.second]() {
                    emit statusMessage(QStringLiteral("E1101：目录不可访问，已跳过：%1").arg(path), true);
                }, Qt::QueuedConnection);
                continue;
            }
            QDirIterator it(dirInfo.absoluteFilePath(),
                            QDir::Files | QDir::Readable,
                            QDirIterator::Subdirectories);
            while (it.hasNext() && !m_abortFlag.load()) {
                const QString fp = it.next();
                if (!LocalMetadataReader::isSupportedAudioFile(fp)) {
                    continue;
                }
                const QFileInfo fi(fp);
                const QString canon = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();
                const QString id = Track::makeLocalId(canon);
                if (existingIds.contains(id)) {
                    continue;
                }
                existingIds.insert(id);
                candidates.append({ft.first, canon});
            }
        }

        for (const QString &fp : explicitFiles) {
            if (m_abortFlag.load()) {
                break;
            }
            if (!LocalMetadataReader::isSupportedAudioFile(fp)) {
                ++skipped;
                continue;
            }
            const QFileInfo fi(fp);
            if (!fi.exists() || !fi.isFile()) {
                ++skipped;
                continue;
            }
            const QString canon = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();
            const QString id = Track::makeLocalId(canon);
            if (existingIds.contains(id)) {
                continue;
            }
            existingIds.insert(id);
            candidates.append({-1, canon});
        }

        const int total = candidates.size();
        QMetaObject::invokeMethod(this, [this, total]() {
            emit scanStarted(total);
        }, Qt::QueuedConnection);

        QVector<Track> parsedTracks;
        parsedTracks.reserve(total);
        QElapsedTimer throttle;
        throttle.start();

        for (int i = 0; i < total; ++i) {
            if (m_abortFlag.load()) {
                break;
            }
            const PendingFile &pf = candidates[i];
            MetadataResult mr = LocalMetadataReader::read(pf.path, pf.folderId);
            if (!mr.ok) {
                ++skipped;
            } else {
                if (!mr.coverImage.isNull() && m_coverCache) {
                    mr.track.coverCachePath = m_coverCache->saveCoverImage(mr.track.id, mr.coverImage);
                }
                parsedTracks.append(mr.track);
            }

            if ((i + 1) % 10 == 0 || throttle.elapsed() >= 100 || i + 1 == total) {
                throttle.restart();
                const int cur = i + 1;
                const QString name = QFileInfo(pf.path).fileName();
                QMetaObject::invokeMethod(this, [this, cur, total, name]() {
                    emit scanProgress(cur, total, name);
                }, Qt::QueuedConnection);
            }
        }

        QVector<int> scannedFolderIds;
        for (const auto &ft : folderTargets) {
            if (ft.first > 0) {
                scannedFolderIds.append(ft.first);
            }
        }

        QMetaObject::invokeMethod(this, [this, parsedTracks, skipped, scannedFolderIds]() {
            if (m_db) {
                const qint64 now = QDateTime::currentMSecsSinceEpoch();
                for (int fid : scannedFolderIds) {
                    m_db->updateScanFolderTimestamp(fid, now);
                }
            }
            commitScannedBatch(parsedTracks, skipped);
            m_scanning.store(false);
        }, Qt::QueuedConnection);
    });

    m_pool.start(task);
}

void LocalLibraryManager::commitScannedBatch(const QVector<Track> &newTracks, int skippedCount)
{
    int added = 0;
    if (!newTracks.isEmpty()) {
        if (m_db && !m_db->upsertTracksBatch(newTracks)) {
            emit statusMessage(m_db->lastError(), true);
        }
        for (const Track &t : newTracks) {
            if (!m_indexById.contains(t.id)) {
                m_indexById.insert(t.id, m_tracks.size());
                m_tracks.append(t);
                m_trie.insertTrack(t);
                ++added;
            } else {
                const int idx = m_indexById.value(t.id);
                m_tracks[idx] = t;
                m_trie.updateTrack(t);
            }
        }
        emit libraryChanged();
    }

    if (skippedCount > 0) {
        emit statusMessage(QStringLiteral("E1102：发现 %1 个无法读取的文件，已自动跳过").arg(skippedCount), false);
    } else if (added > 0) {
        emit statusMessage(QStringLiteral("扫描完成，新增 %1 首本地曲目").arg(added), false);
    } else {
        emit statusMessage(QStringLiteral("扫描完成，暂无新增曲目"), false);
    }
    emit scanFinished(added, skippedCount);
}

int LocalLibraryManager::verifyFilesExistence()
{
    int missing = 0;
    bool changed = false;
    for (Track &t : m_tracks) {
        const bool nowMissing = !QFileInfo::exists(t.filePath);
        if (nowMissing) {
            ++missing;
        }
        if (t.isMissing != nowMissing) {
            t.isMissing = nowMissing;
            changed = true;
            if (m_db) {
                m_db->setTrackMissing(t.id, nowMissing);
            }
        }
    }
    if (changed) {
        emit libraryChanged();
    }
    return missing;
}

int LocalLibraryManager::cleanMissingTracks()
{
    // Safety red line: ONLY removes index records, NEVER deletes user audio files via QFile::remove()
    QVector<Track> kept;
    kept.reserve(m_tracks.size());
    int removed = 0;
    for (const Track &t : m_tracks) {
        if (t.isMissing || !QFileInfo::exists(t.filePath)) {
            if (m_db) {
                m_db->removeTrack(t.id);
            }
            m_trie.removeTrack(t.id);
            ++removed;
        } else {
            kept.append(t);
        }
    }
    if (removed > 0) {
        m_tracks = std::move(kept);
        m_indexById.clear();
        for (int i = 0; i < m_tracks.size(); ++i) {
            m_indexById.insert(m_tracks[i].id, i);
        }
        emit libraryChanged();
        emit statusMessage(QStringLiteral("已清理 %1 条缺失曲目索引（原磁盘文件未受影响）").arg(removed), false);
    }
    return removed;
}

bool LocalLibraryManager::removeTrack(const QString &trackId)
{
    // Safety red line: ONLY removes database/index record, NEVER calls QFile::remove()
    auto it = m_indexById.find(trackId);
    if (it == m_indexById.end()) {
        return false;
    }
    if (m_db && !m_db->removeTrack(trackId)) {
        emit statusMessage(m_db->lastError(), true);
        return false;
    }
    m_tracks.removeAt(it.value());
    m_trie.removeTrack(trackId);
    m_indexById.clear();
    for (int i = 0; i < m_tracks.size(); ++i) {
        m_indexById.insert(m_tracks[i].id, i);
    }
    emit libraryChanged();
    return true;
}

bool LocalLibraryManager::removeFolder(int folderId)
{
    if (!m_db) {
        return false;
    }
    if (!m_db->removeTracksByFolder(folderId) || !m_db->removeScanFolder(folderId)) {
        emit statusMessage(m_db->lastError(), true);
        return false;
    }
    loadFromDatabase();
    return true;
}

bool LocalLibraryManager::clearLibrary()
{
    // Safety red line: ONLY clears database index records, NEVER deletes user audio files
    if (m_db && !m_db->clearTracks()) {
        emit statusMessage(m_db->lastError(), true);
        return false;
    }
    m_tracks.clear();
    m_indexById.clear();
    m_trie.clear();
    emit libraryChanged();
    return true;
}

void LocalLibraryManager::updateTrackDuration(const QString &trackId, int durationMs)
{
    if (durationMs <= 0) {
        return;
    }
    auto it = m_indexById.find(trackId);
    if (it == m_indexById.end()) {
        return;
    }
    if (m_tracks[it.value()].durationMs != durationMs) {
        m_tracks[it.value()].durationMs = durationMs;
        if (m_db) {
            m_db->updateTrackDuration(trackId, durationMs);
        }
        emit libraryChanged();
    }
}

bool LocalLibraryManager::findTrack(const QString &trackId, Track &outTrack) const
{
    auto it = m_indexById.constFind(trackId);
    if (it == m_indexById.constEnd()) {
        return false;
    }
    outTrack = m_tracks[it.value()];
    return true;
}

QVector<Track> LocalLibraryManager::search(const QString &keyword) const
{
    if (keyword.trimmed().isEmpty()) {
        return m_tracks;
    }
    const QStringList ids = m_trie.searchIds(keyword);
    QSet<QString> idSet(ids.begin(), ids.end());
    QVector<Track> ordered;
    ordered.reserve(idSet.size());
    for (const Track &t : m_tracks) {
        if (idSet.contains(t.id)) {
            ordered.append(t);
        }
    }
    return ordered;
}

QVector<ScanFolder> LocalLibraryManager::scanFolders() const
{
    return m_db ? m_db->loadScanFolders() : QVector<ScanFolder>{};
}

int LocalLibraryManager::missingCount() const
{
    int count = 0;
    for (const Track &t : m_tracks) {
        if (t.isMissing) {
            ++count;
        }
    }
    return count;
}

qint64 LocalLibraryManager::totalDurationMs() const
{
    qint64 total = 0;
    for (const Track &t : m_tracks) {
        if (t.durationMs > 0) {
            total += t.durationMs;
        }
    }
    return total;
}
