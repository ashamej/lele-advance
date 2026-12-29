#include "core/storage/databasemanager.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

DatabaseManager::DatabaseManager(const QString &appDataDir)
    : m_appDataDir(appDataDir)
    , m_connectionName(QStringLiteral("lele_db_%1").arg(QUuid::createUuid().toString(QUuid::Id128)))
{
    if (m_appDataDir.isEmpty()) {
        m_appDataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    QDir().mkpath(m_appDataDir);
}

DatabaseManager::~DatabaseManager()
{
    close();
}

QSqlDatabase DatabaseManager::database() const
{
    return QSqlDatabase::database(m_connectionName, false);
}

bool DatabaseManager::isOpen() const
{
    QMutexLocker locker(&m_mutex);
    const QSqlDatabase db = database();
    return db.isValid() && db.isOpen();
}

bool DatabaseManager::isMySqlActive() const
{
    QMutexLocker locker(&m_mutex);
    return m_isMySql;
}

QString DatabaseManager::activeDriver() const
{
    QMutexLocker locker(&m_mutex);
    return m_activeDriver;
}

QString DatabaseManager::activeDatabasePath() const
{
    QMutexLocker locker(&m_mutex);
    return m_activeDbPath;
}

QString DatabaseManager::lastError() const
{
    QMutexLocker locker(&m_mutex);
    return m_lastError;
}

QString DatabaseManager::lastWarning() const
{
    QMutexLocker locker(&m_mutex);
    return m_lastWarning;
}

DbConfig DatabaseManager::loadDbConfig() const
{
    DbConfig cfg;
    cfg.sqlitePath = QDir(m_appDataDir).filePath(QStringLiteral("lelepulse.db"));
    const QString cfgPath = QDir(m_appDataDir).filePath(QStringLiteral("db_config.json"));
    QFile f(cfgPath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        return cfg;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        return cfg;
    }
    const QJsonObject obj = doc.object();
    cfg.driver = obj.value(QStringLiteral("driver")).toString(QStringLiteral("QSQLITE"));
    cfg.sqlitePath = obj.value(QStringLiteral("sqlitePath")).toString(cfg.sqlitePath);
    cfg.mysqlHost = obj.value(QStringLiteral("mysqlHost")).toString(cfg.mysqlHost);
    cfg.mysqlPort = obj.value(QStringLiteral("mysqlPort")).toInt(cfg.mysqlPort);
    cfg.mysqlDatabase = obj.value(QStringLiteral("mysqlDatabase")).toString(cfg.mysqlDatabase);
    cfg.mysqlUser = obj.value(QStringLiteral("mysqlUser")).toString(cfg.mysqlUser);
    cfg.mysqlPassword = obj.value(QStringLiteral("mysqlPassword")).toString(cfg.mysqlPassword);
    cfg.connectTimeoutSec = qBound(1, obj.value(QStringLiteral("connectTimeoutSec")).toInt(3), 15);
    return cfg;
}

bool DatabaseManager::saveDbConfig(const DbConfig &cfg)
{
    QDir().mkpath(m_appDataDir);
    const QString cfgPath = QDir(m_appDataDir).filePath(QStringLiteral("db_config.json"));
    QJsonObject obj;
    obj[QStringLiteral("driver")] = cfg.driver;
    obj[QStringLiteral("sqlitePath")] = cfg.sqlitePath.isEmpty()
        ? QDir(m_appDataDir).filePath(QStringLiteral("lelepulse.db"))
        : cfg.sqlitePath;
    obj[QStringLiteral("mysqlHost")] = cfg.mysqlHost;
    obj[QStringLiteral("mysqlPort")] = cfg.mysqlPort;
    obj[QStringLiteral("mysqlDatabase")] = cfg.mysqlDatabase;
    obj[QStringLiteral("mysqlUser")] = cfg.mysqlUser;
    obj[QStringLiteral("mysqlPassword")] = cfg.mysqlPassword;
    obj[QStringLiteral("connectTimeoutSec")] = qBound(1, cfg.connectTimeoutSec, 15);

    QSaveFile sf(cfgPath);
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    sf.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    return sf.commit();
}

bool DatabaseManager::testMySqlConnection(const DbConfig &cfg, QString &outError)
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QMYSQL"))) {
        outError = QStringLiteral("E4301：当前环境未安装 QMYSQL 驱动，建议保持 SQLite 本地模式");
        return false;
    }
    const QString tmpName = QStringLiteral("lele_mysql_test_%1").arg(QUuid::createUuid().toString(QUuid::Id128));
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QMYSQL"), tmpName);
        db.setHostName(cfg.mysqlHost);
        db.setPort(cfg.mysqlPort);
        db.setDatabaseName(cfg.mysqlDatabase);
        db.setUserName(cfg.mysqlUser);
        db.setPassword(cfg.mysqlPassword);
        db.setConnectOptions(QStringLiteral("MYSQL_OPT_CONNECT_TIMEOUT=%1").arg(qBound(1, cfg.connectTimeoutSec, 10)));
        if (db.open()) {
            ok = true;
            db.close();
        } else {
            outError = QStringLiteral("E4301：数据库连接失败：%1").arg(db.lastError().text());
        }
    }
    QSqlDatabase::removeDatabase(tmpName);
    return ok;
}

void DatabaseManager::close()
{
    QMutexLocker locker(&m_mutex);
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
    m_isMySql = false;
}

bool DatabaseManager::backupCorruptFile(const QString &filePath)
{
    if (!QFile::exists(filePath)) {
        return false;
    }
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    const QString backupPath = QStringLiteral("%1.corrupt.%2.bak").arg(filePath, stamp);
    return QFile::rename(filePath, backupPath);
}

bool DatabaseManager::openSqlite(const QString &path, QString &outError)
{
    QFileInfo fi(path);
    QDir().mkpath(fi.absolutePath());

    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(path);
    if (!db.open()) {
        outError = db.lastError().text();
        db.close();
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }

    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("PRAGMA foreign_keys = ON;"))) {
        outError = q.lastError().text();
    }
    q.exec(QStringLiteral("PRAGMA journal_mode = WAL;"));
    q.exec(QStringLiteral("PRAGMA synchronous = NORMAL;"));
    if (!q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' LIMIT 1;"))) {
        outError = q.lastError().text();
        db.close();
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }

    m_activeDriver = QStringLiteral("QSQLITE");
    m_activeDbPath = path;
    m_isMySql = false;
    return true;
}

bool DatabaseManager::openMySql(const DbConfig &cfg, QString &outError)
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QMYSQL"))) {
        outError = QStringLiteral("当前 Qt 环境未包含 QMYSQL 驱动插件");
        return false;
    }
    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QMYSQL"), m_connectionName);
    db.setHostName(cfg.mysqlHost);
    db.setPort(cfg.mysqlPort);
    db.setDatabaseName(cfg.mysqlDatabase);
    db.setUserName(cfg.mysqlUser);
    db.setPassword(cfg.mysqlPassword);
    db.setConnectOptions(QStringLiteral("MYSQL_OPT_CONNECT_TIMEOUT=%1").arg(qBound(1, cfg.connectTimeoutSec, 10)));
    if (!db.open()) {
        outError = db.lastError().text();
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }
    m_activeDriver = QStringLiteral("QMYSQL");
    m_activeDbPath = QStringLiteral("mysql://%1:%2/%3").arg(cfg.mysqlHost).arg(cfg.mysqlPort).arg(cfg.mysqlDatabase);
    m_isMySql = true;
    return true;
}

bool DatabaseManager::initialize(const DbConfig &configOverride, bool useOverride)
{
    close();

    DbConfig cfg = useOverride ? configOverride : loadDbConfig();
    if (cfg.sqlitePath.isEmpty()) {
        cfg.sqlitePath = QDir(m_appDataDir).filePath(QStringLiteral("lelepulse.db"));
    }

    QMutexLocker locker(&m_mutex);
    m_lastError.clear();
    m_lastWarning.clear();

    bool opened = false;
    if (cfg.isMySql()) {
        QString mysqlErr;
        if (openMySql(cfg, mysqlErr)) {
            opened = true;
        } else {
            m_lastWarning = QStringLiteral("E4301：数据库连接失败：%1，已自动回退至本地 SQLite 离线模式").arg(mysqlErr);
            qWarning() << m_lastWarning;
        }
    }

    if (!opened) {
        QString sqlErr;
        if (!openSqlite(cfg.sqlitePath, sqlErr)) {
            // Corrupt DB fallback: backup and recreate cleanly
            backupCorruptFile(cfg.sqlitePath);
            sqlErr.clear();
            if (!openSqlite(cfg.sqlitePath, sqlErr)) {
                m_lastError = QStringLiteral("E4301：数据库连接失败：%1").arg(sqlErr);
                return false;
            }
            m_lastWarning = QStringLiteral("检测到损坏数据库文件，已自动备份并重建空曲库");
        }
    }

    locker.unlock();

    if (!ensureSchema()) {
        return false;
    }
    migrateLegacyJsonIfNeeded();
    return true;
}

bool DatabaseManager::execStatement(const QString &sql, QString *outError)
{
    QSqlQuery q(database());
    if (!q.exec(sql)) {
        const QString err = q.lastError().text();
        if (outError) {
            *outError = err;
        }
        m_lastError = err;
        qWarning() << "SQL error:" << err << "Query:" << sql;
        return false;
    }
    return true;
}

QString DatabaseManager::autoIncClause() const
{
    return m_isMySql
        ? QStringLiteral("INTEGER PRIMARY KEY AUTO_INCREMENT")
        : QStringLiteral("INTEGER PRIMARY KEY AUTOINCREMENT");
}

bool DatabaseManager::ensureSchema()
{
    QMutexLocker locker(&m_mutex);
    const QString pkAuto = autoIncClause();
    const QString boolDefaultTrue = m_isMySql ? QStringLiteral("TINYINT(1) NOT NULL DEFAULT 1") : QStringLiteral("BOOLEAN NOT NULL DEFAULT 1");
    const QString boolDefaultFalse = m_isMySql ? QStringLiteral("TINYINT(1) NOT NULL DEFAULT 0") : QStringLiteral("BOOLEAN NOT NULL DEFAULT 0");

    const QStringList ddl = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS scan_folders ("
            "  id %1,"
            "  folder_path VARCHAR(512) NOT NULL UNIQUE,"
            "  recursive %2,"
            "  enabled %2,"
            "  last_scan_at BIGINT"
            ")").arg(pkAuto, boolDefaultTrue),

        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS tracks ("
            "  id VARCHAR(512) PRIMARY KEY,"
            "  folder_id INTEGER,"
            "  source_type VARCHAR(16) NOT NULL DEFAULT 'local',"
            "  title VARCHAR(256) NOT NULL,"
            "  artist VARCHAR(256),"
            "  album VARCHAR(256),"
            "  duration_ms INTEGER NOT NULL DEFAULT 0,"
            "  file_path VARCHAR(512),"
            "  cover_cache_path VARCHAR(512),"
            "  has_embedded_cover %1,"
            "  is_missing %1,"
            "  added_at BIGINT NOT NULL,"
            "  FOREIGN KEY (folder_id) REFERENCES scan_folders(id) ON DELETE SET NULL"
            ")").arg(boolDefaultFalse),

        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS playlists ("
            "  id VARCHAR(64) PRIMARY KEY,"
            "  name VARCHAR(128) NOT NULL,"
            "  description TEXT,"
            "  accent_color_hex VARCHAR(16),"
            "  is_system %1,"
            "  created_at BIGINT NOT NULL"
            ")").arg(boolDefaultFalse),

        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS playlist_tracks ("
            "  id %1,"
            "  playlist_id VARCHAR(64) NOT NULL,"
            "  track_id VARCHAR(512) NOT NULL,"
            "  prev_item_id INTEGER,"
            "  next_item_id INTEGER,"
            "  sort_order INTEGER NOT NULL,"
            "  added_at BIGINT NOT NULL,"
            "  FOREIGN KEY (playlist_id) REFERENCES playlists(id) ON DELETE CASCADE,"
            "  FOREIGN KEY (track_id) REFERENCES tracks(id) ON DELETE CASCADE"
            ")").arg(pkAuto),

        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS play_queue_items ("
            "  id %1,"
            "  track_id VARCHAR(512) NOT NULL,"
            "  prev_item_id INTEGER,"
            "  next_item_id INTEGER,"
            "  is_current %2,"
            "  sort_order INTEGER NOT NULL,"
            "  FOREIGN KEY (track_id) REFERENCES tracks(id) ON DELETE CASCADE"
            ")").arg(pkAuto, boolDefaultFalse),

        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS play_history ("
            "  id %1,"
            "  track_id VARCHAR(512) NOT NULL,"
            "  played_at BIGINT NOT NULL,"
            "  last_position_ms INTEGER NOT NULL DEFAULT 0,"
            "  FOREIGN KEY (track_id) REFERENCES tracks(id) ON DELETE CASCADE"
            ")").arg(pkAuto),

        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS lyric_cache ("
            "  id %1,"
            "  track_id VARCHAR(512) NOT NULL UNIQUE,"
            "  lrc_path VARCHAR(512),"
            "  encoding VARCHAR(32),"
            "  offset_ms INTEGER NOT NULL DEFAULT 0,"
            "  updated_at BIGINT NOT NULL,"
            "  FOREIGN KEY (track_id) REFERENCES tracks(id) ON DELETE CASCADE"
            ")").arg(pkAuto),

        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS app_settings ("
            "  setting_key VARCHAR(64) PRIMARY KEY,"
            "  setting_value TEXT,"
            "  updated_at BIGINT NOT NULL"
            ")")
    };

    for (const QString &stmt : ddl) {
        if (!execStatement(stmt)) {
            return false;
        }
    }
    return true;
}

int DatabaseManager::migrateLegacyJsonIfNeeded()
{
    int totalMigrated = 0;
    int skipped = 0;

    const QString libJson = QDir(m_appDataDir).filePath(QStringLiteral("local_library.json"));
    const QString plJson = QDir(m_appDataDir).filePath(QStringLiteral("playlists.json"));

    if (QFile::exists(libJson) && loadAllTracks().isEmpty()) {
        totalMigrated += migrateLegacyLibraryJson(libJson, skipped);
    }
    if (QFile::exists(plJson)) {
        const QVector<Playlist> existing = loadAllPlaylists();
        bool hasCustom = false;
        for (const Playlist &p : existing) {
            if (!p.isSystem) {
                hasCustom = true;
                break;
            }
        }
        if (!hasCustom) {
            totalMigrated += migrateLegacyPlaylistsJson(plJson, skipped);
        }
    }

    if (skipped > 0) {
        QMutexLocker locker(&m_mutex);
        m_lastWarning = QStringLiteral("E4302：历史数据迁移部分跳过（跳过 %1 条损坏记录）").arg(skipped);
    }
    return totalMigrated;
}

int DatabaseManager::migrateLegacyLibraryJson(const QString &jsonPath, int &outSkipped)
{
    QFile f(jsonPath);
    if (!f.open(QIODevice::ReadOnly)) {
        return 0;
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError) {
        ++outSkipped;
        qWarning() << "E4302: Corrupt local_library.json:" << err.errorString();
        return 0;
    }

    QJsonArray arr;
    if (doc.isArray()) {
        arr = doc.array();
    } else if (doc.isObject()) {
        const QJsonObject root = doc.object();
        arr = root.value(QStringLiteral("tracks")).toArray();
        const QJsonArray folders = root.value(QStringLiteral("folders")).toArray();
        for (const QJsonValue &fv : folders) {
            const QString fp = fv.isString() ? fv.toString() : fv.toObject().value(QStringLiteral("path")).toString();
            if (!fp.isEmpty()) {
                upsertScanFolder(fp, true);
            }
        }
    }

    QVector<Track> batch;
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) {
            ++outSkipped;
            continue;
        }
        Track t = Track::fromJson(v.toObject());
        if (!t.isValid()) {
            ++outSkipped;
            continue;
        }
        if (t.addedAt <= 0) {
            t.addedAt = QDateTime::currentMSecsSinceEpoch();
        }
        batch.append(t);
    }

    if (!batch.isEmpty() && upsertTracksBatch(batch)) {
        const QString bakPath = jsonPath + QStringLiteral(".bak");
        QFile::remove(bakPath);
        QFile::rename(jsonPath, bakPath);
        return batch.size();
    }
    return 0;
}

int DatabaseManager::migrateLegacyPlaylistsJson(const QString &jsonPath, int &outSkipped)
{
    QFile f(jsonPath);
    if (!f.open(QIODevice::ReadOnly)) {
        return 0;
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError) {
        ++outSkipped;
        qWarning() << "E4302: Corrupt playlists.json:" << err.errorString();
        return 0;
    }

    QJsonArray arr;
    if (doc.isArray()) {
        arr = doc.array();
    } else if (doc.isObject()) {
        arr = doc.object().value(QStringLiteral("playlists")).toArray();
    }

    int migrated = 0;
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) {
            ++outSkipped;
            continue;
        }
        const QJsonObject obj = v.toObject();
        Playlist p;
        p.id = obj.value(QStringLiteral("id")).toString();
        p.name = obj.value(QStringLiteral("name")).toString().trimmed();
        if (p.id.isEmpty() || p.name.isEmpty()) {
            ++outSkipped;
            continue;
        }
        p.description = obj.value(QStringLiteral("description")).toString();
        p.accentColorHex = obj.value(QStringLiteral("accentColorHex")).toString(QStringLiteral("#18A89B"));
        p.isSystem = obj.value(QStringLiteral("isSystem")).toBool(
            p.id == QLatin1String(Playlist::kFavoritesId) || p.id == QLatin1String(Playlist::kRecentId));
        p.createdAt = static_cast<qint64>(obj.value(QStringLiteral("createdAt")).toDouble(QDateTime::currentMSecsSinceEpoch()));
        const QJsonArray tids = obj.value(QStringLiteral("trackIds")).toArray();
        for (const QJsonValue &tv : tids) {
            const QString tid = tv.toString();
            if (!tid.isEmpty()) {
                p.trackIds.append(tid);
            }
        }
        if (upsertPlaylist(p)) {
            savePlaylistTracksOrder(p.id, p.trackIds);
            ++migrated;
        }
    }

    if (migrated > 0) {
        const QString bakPath = jsonPath + QStringLiteral(".bak");
        QFile::remove(bakPath);
        QFile::rename(jsonPath, bakPath);
    }
    return migrated;
}

int DatabaseManager::upsertScanFolder(const QString &folderPath, bool recursive)
{
    QMutexLocker locker(&m_mutex);
    const QString norm = QDir::cleanPath(QFileInfo(folderPath).canonicalFilePath().isEmpty()
                                             ? QFileInfo(folderPath).absoluteFilePath()
                                             : QFileInfo(folderPath).canonicalFilePath());
    QSqlDatabase db = database();
    QSqlQuery find(db);
    find.prepare(QStringLiteral("SELECT id FROM scan_folders WHERE folder_path = ?"));
    find.addBindValue(norm);
    if (find.exec() && find.next()) {
        return find.value(0).toInt();
    }

    QSqlQuery ins(db);
    ins.prepare(QStringLiteral(
        "INSERT INTO scan_folders (folder_path, recursive, enabled, last_scan_at) "
        "VALUES (?, ?, 1, ?)"));
    ins.addBindValue(norm);
    ins.addBindValue(recursive ? 1 : 0);
    ins.addBindValue(QDateTime::currentMSecsSinceEpoch());
    if (!ins.exec()) {
        m_lastError = ins.lastError().text();
        return -1;
    }
    return ins.lastInsertId().toInt();
}

bool DatabaseManager::removeScanFolder(int folderId)
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral("DELETE FROM scan_folders WHERE id = ?"));
    q.addBindValue(folderId);
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return false;
    }
    return true;
}

QVector<ScanFolder> DatabaseManager::loadScanFolders() const
{
    QMutexLocker locker(&m_mutex);
    QVector<ScanFolder> out;
    QSqlQuery q(database());
    if (!q.exec(QStringLiteral("SELECT id, folder_path, recursive, enabled, last_scan_at FROM scan_folders ORDER BY id ASC"))) {
        return out;
    }
    while (q.next()) {
        ScanFolder f;
        f.id = q.value(0).toInt();
        f.folderPath = q.value(1).toString();
        f.recursive = q.value(2).toBool();
        f.enabled = q.value(3).toBool();
        f.lastScanAt = q.value(4).toLongLong();
        out.append(f);
    }
    return out;
}

bool DatabaseManager::updateScanFolderTimestamp(int folderId, qint64 timestampMs)
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral("UPDATE scan_folders SET last_scan_at = ? WHERE id = ?"));
    q.addBindValue(timestampMs);
    q.addBindValue(folderId);
    return q.exec();
}

QString DatabaseManager::upsertSql(const QString &table, const QStringList &cols, const QString &keyCol) const
{
    QStringList placeholders;
    for (int i = 0; i < cols.size(); ++i) {
        placeholders.append(QStringLiteral("?"));
    }
    if (m_isMySql) {
        QStringList updates;
        for (const QString &c : cols) {
            if (c != keyCol) {
                updates.append(QStringLiteral("%1 = VALUES(%1)").arg(c));
            }
        }
        return QStringLiteral("INSERT INTO %1 (%2) VALUES (%3) ON DUPLICATE KEY UPDATE %4")
            .arg(table, cols.join(','), placeholders.join(','), updates.join(','));
    }
    return QStringLiteral("INSERT OR REPLACE INTO %1 (%2) VALUES (%3)")
        .arg(table, cols.join(','), placeholders.join(','));
}

bool DatabaseManager::upsertTrack(const Track &track)
{
    return upsertTracksBatch({track});
}

bool DatabaseManager::upsertTracksBatch(const QVector<Track> &tracks)
{
    if (tracks.isEmpty()) {
        return true;
    }
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = database();
    if (!db.isOpen()) {
        m_lastError = QStringLiteral("E1301：曲库数据保存失败，数据库未打开");
        return false;
    }
    const bool inTx = db.transaction();
    const QStringList cols = {
        QStringLiteral("id"), QStringLiteral("folder_id"), QStringLiteral("source_type"),
        QStringLiteral("title"), QStringLiteral("artist"), QStringLiteral("album"),
        QStringLiteral("duration_ms"), QStringLiteral("file_path"), QStringLiteral("cover_cache_path"),
        QStringLiteral("has_embedded_cover"), QStringLiteral("is_missing"), QStringLiteral("added_at")
    };
    QSqlQuery q(db);
    q.prepare(upsertSql(QStringLiteral("tracks"), cols, QStringLiteral("id")));

    for (const Track &t : tracks) {
        if (!t.isValid()) {
            continue;
        }
        q.bindValue(0, t.id);
        q.bindValue(1, t.folderId > 0 ? QVariant(t.folderId) : QVariant(QMetaType::fromType<int>()));
        q.bindValue(2, t.sourceType.isEmpty() ? QStringLiteral("local") : t.sourceType);
        q.bindValue(3, t.displayTitle());
        q.bindValue(4, t.artist);
        q.bindValue(5, t.album);
        q.bindValue(6, t.durationMs);
        q.bindValue(7, t.filePath);
        q.bindValue(8, t.coverCachePath);
        q.bindValue(9, t.hasEmbeddedCover ? 1 : 0);
        q.bindValue(10, t.isMissing ? 1 : 0);
        q.bindValue(11, t.addedAt > 0 ? t.addedAt : QDateTime::currentMSecsSinceEpoch());
        if (!q.exec()) {
            m_lastError = QStringLiteral("E1301：曲库数据保存失败：%1").arg(q.lastError().text());
            if (inTx) {
                db.rollback();
            }
            return false;
        }
    }

    if (inTx && !db.commit()) {
        m_lastError = QStringLiteral("E1301：曲库数据保存失败：%1").arg(db.lastError().text());
        db.rollback();
        return false;
    }
    return true;
}

bool DatabaseManager::removeTrack(const QString &trackId)
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral("DELETE FROM tracks WHERE id = ?"));
    q.addBindValue(trackId);
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::removeTracksByFolder(int folderId)
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral("DELETE FROM tracks WHERE folder_id = ?"));
    q.addBindValue(folderId);
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::clearTracks()
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = database();
    const bool inTx = db.transaction();
    QSqlQuery q(db);
    bool ok = q.exec(QStringLiteral("DELETE FROM play_queue_items"))
        && q.exec(QStringLiteral("DELETE FROM playlist_tracks"))
        && q.exec(QStringLiteral("DELETE FROM play_history"))
        && q.exec(QStringLiteral("DELETE FROM lyric_cache"))
        && q.exec(QStringLiteral("DELETE FROM tracks"));
    if (!ok) {
        m_lastError = q.lastError().text();
        if (inTx) {
            db.rollback();
        }
        return false;
    }
    return inTx ? db.commit() : true;
}

QVector<Track> DatabaseManager::loadAllTracks() const
{
    QMutexLocker locker(&m_mutex);
    QVector<Track> result;
    QSqlQuery q(database());
    if (!q.exec(QStringLiteral(
            "SELECT id, folder_id, source_type, title, artist, album, duration_ms, "
            "       file_path, cover_cache_path, has_embedded_cover, is_missing, added_at "
            "FROM tracks ORDER BY added_at ASC, title ASC"))) {
        return result;
    }
    while (q.next()) {
        Track t;
        t.id = q.value(0).toString();
        t.folderId = q.value(1).isNull() ? -1 : q.value(1).toInt();
        t.sourceType = q.value(2).toString();
        t.title = q.value(3).toString();
        t.artist = q.value(4).toString();
        t.album = q.value(5).toString();
        t.durationMs = q.value(6).toInt();
        t.filePath = q.value(7).toString();
        t.coverCachePath = q.value(8).toString();
        t.hasEmbeddedCover = q.value(9).toBool();
        t.isMissing = q.value(10).toBool();
        t.addedAt = q.value(11).toLongLong();
        result.append(t);
    }
    return result;
}

bool DatabaseManager::setTrackMissing(const QString &trackId, bool missing)
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral("UPDATE tracks SET is_missing = ? WHERE id = ?"));
    q.addBindValue(missing ? 1 : 0);
    q.addBindValue(trackId);
    return q.exec();
}

bool DatabaseManager::updateTrackDuration(const QString &trackId, int durationMs)
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral("UPDATE tracks SET duration_ms = ? WHERE id = ?"));
    q.addBindValue(durationMs);
    q.addBindValue(trackId);
    return q.exec();
}

bool DatabaseManager::updateTrackCoverCache(const QString &trackId, const QString &coverPath, bool hasEmbedded)
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral("UPDATE tracks SET cover_cache_path = ?, has_embedded_cover = ? WHERE id = ?"));
    q.addBindValue(coverPath);
    q.addBindValue(hasEmbedded ? 1 : 0);
    q.addBindValue(trackId);
    return q.exec();
}

bool DatabaseManager::upsertPlaylist(const Playlist &playlist)
{
    QMutexLocker locker(&m_mutex);
    const QStringList cols = {
        QStringLiteral("id"), QStringLiteral("name"), QStringLiteral("description"),
        QStringLiteral("accent_color_hex"), QStringLiteral("is_system"), QStringLiteral("created_at")
    };
    QSqlQuery q(database());
    q.prepare(upsertSql(QStringLiteral("playlists"), cols, QStringLiteral("id")));
    q.bindValue(0, playlist.id);
    q.bindValue(1, playlist.name);
    q.bindValue(2, playlist.description);
    q.bindValue(3, playlist.accentColorHex);
    q.bindValue(4, playlist.isSystem ? 1 : 0);
    q.bindValue(5, playlist.createdAt > 0 ? playlist.createdAt : QDateTime::currentMSecsSinceEpoch());
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::deletePlaylist(const QString &playlistId)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = database();
    const bool inTx = db.transaction();
    QSqlQuery q1(db);
    q1.prepare(QStringLiteral("DELETE FROM playlist_tracks WHERE playlist_id = ?"));
    q1.addBindValue(playlistId);
    bool ok = q1.exec();
    QSqlQuery q2(db);
    q2.prepare(QStringLiteral("DELETE FROM playlists WHERE id = ? AND is_system = 0"));
    q2.addBindValue(playlistId);
    ok = ok && q2.exec();
    if (!ok) {
        m_lastError = q2.lastError().text();
        if (inTx) {
            db.rollback();
        }
        return false;
    }
    return inTx ? db.commit() : true;
}

bool DatabaseManager::savePlaylistTracksOrder(const QString &playlistId, const QStringList &trackIds)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = database();
    const bool inTx = db.transaction();

    QSqlQuery del(db);
    del.prepare(QStringLiteral("DELETE FROM playlist_tracks WHERE playlist_id = ?"));
    del.addBindValue(playlistId);
    if (!del.exec()) {
        m_lastError = del.lastError().text();
        if (inTx) {
            db.rollback();
        }
        return false;
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QVector<qint64> insertedIds;
    insertedIds.reserve(trackIds.size());

    QSqlQuery ins(db);
    ins.prepare(QStringLiteral(
        "INSERT INTO playlist_tracks (playlist_id, track_id, prev_item_id, next_item_id, sort_order, added_at) "
        "VALUES (?, ?, NULL, NULL, ?, ?)"));

    int order = 0;
    for (const QString &tid : trackIds) {
        ins.bindValue(0, playlistId);
        ins.bindValue(1, tid);
        ins.bindValue(2, order++);
        ins.bindValue(3, now);
        if (ins.exec()) {
            insertedIds.append(ins.lastInsertId().toLongLong());
        }
    }

    // Persist explicit doubly linked list pointers (prev_item_id / next_item_id)
    QSqlQuery upd(db);
    upd.prepare(QStringLiteral("UPDATE playlist_tracks SET prev_item_id = ?, next_item_id = ? WHERE id = ?"));
    for (int i = 0; i < insertedIds.size(); ++i) {
        const QVariant prevVal = (i > 0) ? QVariant(insertedIds[i - 1]) : QVariant(QMetaType::fromType<qlonglong>());
        const QVariant nextVal = (i + 1 < insertedIds.size()) ? QVariant(insertedIds[i + 1]) : QVariant(QMetaType::fromType<qlonglong>());
        upd.bindValue(0, prevVal);
        upd.bindValue(1, nextVal);
        upd.bindValue(2, insertedIds[i]);
        upd.exec();
    }

    return inTx ? db.commit() : true;
}

QVector<Playlist> DatabaseManager::loadAllPlaylists() const
{
    QMutexLocker locker(&m_mutex);
    QVector<Playlist> result;
    QSqlDatabase db = database();
    QSqlQuery pq(db);
    if (!pq.exec(QStringLiteral(
            "SELECT id, name, description, accent_color_hex, is_system, created_at "
            "FROM playlists ORDER BY is_system DESC, created_at ASC"))) {
        return result;
    }

    while (pq.next()) {
        Playlist p;
        p.id = pq.value(0).toString();
        p.name = pq.value(1).toString();
        p.description = pq.value(2).toString();
        p.accentColorHex = pq.value(3).toString();
        p.isSystem = pq.value(4).toBool();
        p.createdAt = pq.value(5).toLongLong();

        QSqlQuery tq(db);
        tq.prepare(QStringLiteral(
            "SELECT track_id FROM playlist_tracks "
            "WHERE playlist_id = ? ORDER BY sort_order ASC, id ASC"));
        tq.addBindValue(p.id);
        if (tq.exec()) {
            while (tq.next()) {
                p.trackIds.append(tq.value(0).toString());
            }
        }
        result.append(p);
    }
    return result;
}

bool DatabaseManager::savePlayQueue(const QStringList &trackIds, int currentIndex)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = database();
    const bool inTx = db.transaction();

    QSqlQuery del(db);
    if (!del.exec(QStringLiteral("DELETE FROM play_queue_items"))) {
        m_lastError = del.lastError().text();
        if (inTx) {
            db.rollback();
        }
        return false;
    }

    QVector<qint64> insertedIds;
    insertedIds.reserve(trackIds.size());

    QSqlQuery ins(db);
    ins.prepare(QStringLiteral(
        "INSERT INTO play_queue_items (track_id, prev_item_id, next_item_id, is_current, sort_order) "
        "VALUES (?, NULL, NULL, ?, ?)"));
    for (int i = 0; i < trackIds.size(); ++i) {
        ins.bindValue(0, trackIds[i]);
        ins.bindValue(1, i == currentIndex ? 1 : 0);
        ins.bindValue(2, i);
        if (ins.exec()) {
            insertedIds.append(ins.lastInsertId().toLongLong());
        }
    }

    QSqlQuery upd(db);
    upd.prepare(QStringLiteral("UPDATE play_queue_items SET prev_item_id = ?, next_item_id = ? WHERE id = ?"));
    for (int i = 0; i < insertedIds.size(); ++i) {
        const QVariant prevVal = (i > 0) ? QVariant(insertedIds[i - 1]) : QVariant(QMetaType::fromType<qlonglong>());
        const QVariant nextVal = (i + 1 < insertedIds.size()) ? QVariant(insertedIds[i + 1]) : QVariant(QMetaType::fromType<qlonglong>());
        upd.bindValue(0, prevVal);
        upd.bindValue(1, nextVal);
        upd.bindValue(2, insertedIds[i]);
        upd.exec();
    }

    return inTx ? db.commit() : true;
}

QStringList DatabaseManager::loadPlayQueue(int &outCurrentIndex) const
{
    QMutexLocker locker(&m_mutex);
    outCurrentIndex = -1;
    QStringList ids;
    QSqlQuery q(database());
    if (!q.exec(QStringLiteral(
            "SELECT track_id, is_current FROM play_queue_items ORDER BY sort_order ASC, id ASC"))) {
        return ids;
    }
    int idx = 0;
    while (q.next()) {
        ids.append(q.value(0).toString());
        if (q.value(1).toBool()) {
            outCurrentIndex = idx;
        }
        ++idx;
    }
    return ids;
}

bool DatabaseManager::recordPlayHistory(const QString &trackId, qint64 playedAtMs, int lastPositionMs)
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral(
        "INSERT INTO play_history (track_id, played_at, last_position_ms) VALUES (?, ?, ?)"));
    q.addBindValue(trackId);
    q.addBindValue(playedAtMs > 0 ? playedAtMs : QDateTime::currentMSecsSinceEpoch());
    q.addBindValue(lastPositionMs);
    return q.exec();
}

int DatabaseManager::playHistoryCount() const
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM play_history")) && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

bool DatabaseManager::saveLyricCache(const LyricCacheEntry &entry)
{
    QMutexLocker locker(&m_mutex);
    const QStringList cols = {
        QStringLiteral("track_id"), QStringLiteral("lrc_path"),
        QStringLiteral("encoding"), QStringLiteral("offset_ms"), QStringLiteral("updated_at")
    };
    QSqlQuery q(database());
    q.prepare(upsertSql(QStringLiteral("lyric_cache"), cols, QStringLiteral("track_id")));
    q.bindValue(0, entry.trackId);
    q.bindValue(1, entry.lrcPath);
    q.bindValue(2, entry.encoding);
    q.bindValue(3, entry.offsetMs);
    q.bindValue(4, entry.updatedAt > 0 ? entry.updatedAt : QDateTime::currentMSecsSinceEpoch());
    return q.exec();
}

bool DatabaseManager::loadLyricCache(const QString &trackId, LyricCacheEntry &outEntry) const
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral(
        "SELECT track_id, lrc_path, encoding, offset_ms, updated_at FROM lyric_cache WHERE track_id = ?"));
    q.addBindValue(trackId);
    if (q.exec() && q.next()) {
        outEntry.trackId = q.value(0).toString();
        outEntry.lrcPath = q.value(1).toString();
        outEntry.encoding = q.value(2).toString();
        outEntry.offsetMs = q.value(3).toInt();
        outEntry.updatedAt = q.value(4).toLongLong();
        return true;
    }
    return false;
}

bool DatabaseManager::setSetting(const QString &key, const QString &value)
{
    QMutexLocker locker(&m_mutex);
    const QStringList cols = {
        QStringLiteral("setting_key"), QStringLiteral("setting_value"), QStringLiteral("updated_at")
    };
    QSqlQuery q(database());
    q.prepare(upsertSql(QStringLiteral("app_settings"), cols, QStringLiteral("setting_key")));
    q.bindValue(0, key);
    q.bindValue(1, value);
    q.bindValue(2, QDateTime::currentMSecsSinceEpoch());
    return q.exec();
}

QString DatabaseManager::getSetting(const QString &key, const QString &defaultValue) const
{
    QMutexLocker locker(&m_mutex);
    QSqlQuery q(database());
    q.prepare(QStringLiteral("SELECT setting_value FROM app_settings WHERE setting_key = ?"));
    q.addBindValue(key);
    if (q.exec() && q.next() && !q.value(0).isNull()) {
        return q.value(0).toString();
    }
    return defaultValue;
}
