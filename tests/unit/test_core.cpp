#include "core/diagnostics/crashlogger.h"
#include "core/lyrics/lyricparser.h"
#include "core/metadata/covercache.h"
#include "core/metadata/locallibrarymanager.h"
#include "core/metadata/localmetadatareader.h"
#include "core/playback/playqueue.h"
#include "core/playlist/playlistmanager.h"
#include "core/storage/databasemanager.h"
#include "core/structures/doublylinkedlist.h"
#include "core/structures/tracktrieindex.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

void writeBE32(QByteArray &buf, quint32 v)
{
    buf.append(char((v >> 24) & 0xFF));
    buf.append(char((v >> 16) & 0xFF));
    buf.append(char((v >> 8) & 0xFF));
    buf.append(char(v & 0xFF));
}

void writeLE32(QByteArray &buf, quint32 v)
{
    buf.append(char(v & 0xFF));
    buf.append(char((v >> 8) & 0xFF));
    buf.append(char((v >> 16) & 0xFF));
    buf.append(char((v >> 24) & 0xFF));
}

void writeLE16(QByteArray &buf, quint16 v)
{
    buf.append(char(v & 0xFF));
    buf.append(char((v >> 8) & 0xFF));
}

QByteArray makeSynchsafe(quint32 v)
{
    QByteArray out(4, '\0');
    out[0] = char((v >> 21) & 0x7F);
    out[1] = char((v >> 14) & 0x7F);
    out[2] = char((v >> 7) & 0x7F);
    out[3] = char(v & 0x7F);
    return out;
}

QByteArray makeId3Frame(const char id[4], const QByteArray &payload)
{
    QByteArray f;
    f.append(id, 4);
    writeBE32(f, quint32(payload.size()));
    f.append('\0');
    f.append('\0');
    f.append(payload);
    return f;
}

bool createSyntheticMp3WithApic(const QString &path, const QString &title, const QString &artist, const QString &album)
{
    QByteArray frames;
    frames += makeId3Frame("TIT2", QByteArray(1, char(3)) + title.toUtf8());
    frames += makeId3Frame("TPE1", QByteArray(1, char(3)) + artist.toUtf8());
    frames += makeId3Frame("TALB", QByteArray(1, char(3)) + album.toUtf8());
    frames += makeId3Frame("TLEN", QByteArray(1, char(3)) + QByteArray("123000"));

    // Embedded 8x8 PNG cover via APIC
    QImage img(8, 8, QImage::Format_RGB32);
    img.fill(QColor("#FF5D5D"));
    QByteArray pngBytes;
    QBuffer pngBuf(&pngBytes);
    pngBuf.open(QIODevice::WriteOnly);
    img.save(&pngBuf, "PNG");
    pngBuf.close();

    QByteArray apicPayload;
    apicPayload.append(char(0)); // encoding latin1
    apicPayload.append("image/png");
    apicPayload.append(char(0));
    apicPayload.append(char(3)); // front cover
    apicPayload.append(char(0)); // empty desc
    apicPayload.append(pngBytes);
    frames += makeId3Frame("APIC", apicPayload);

    QByteArray fileData;
    fileData.append("ID3");
    fileData.append(char(3)); // v2.3
    fileData.append(char(0));
    fileData.append(char(0)); // flags
    fileData.append(makeSynchsafe(quint32(frames.size())));
    fileData.append(frames);
    fileData.append(QByteArray(256, char(0)));

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    f.write(fileData);
    return true;
}

bool createSyntheticWav(const QString &path, int durationSec)
{
    const quint32 sampleRate = 8000;
    const quint16 channels = 1;
    const quint16 bitsPerSample = 16;
    const quint32 byteRate = sampleRate * channels * (bitsPerSample / 8);
    const quint32 dataBytes = byteRate * quint32(durationSec);

    QByteArray wav;
    wav.append("RIFF");
    writeLE32(wav, 36 + dataBytes);
    wav.append("WAVEfmt ");
    writeLE32(wav, 16);
    writeLE16(wav, 1); // PCM
    writeLE16(wav, channels);
    writeLE32(wav, sampleRate);
    writeLE32(wav, byteRate);
    writeLE16(wav, channels * (bitsPerSample / 8));
    writeLE16(wav, bitsPerSample);
    wav.append("data");
    writeLE32(wav, dataBytes);
    wav.append(QByteArray(int(dataBytes), char(0)));

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    f.write(wav);
    return true;
}

bool createSyntheticFlac(const QString &path, const QString &title, const QString &artist, const QString &album)
{
    QByteArray data;
    data.append("fLaC");

    // STREAMINFO block (type 0, length 34)
    data.append(char(0x00));
    data.append(char(0));
    data.append(char(0));
    data.append(char(34));
    QByteArray si(34, '\0');
    const quint32 sampleRate = 44100;
    const quint64 totalSamples = 44100ULL * 15ULL; // 15s
    si[10] = char((sampleRate >> 12) & 0xFF);
    si[11] = char((sampleRate >> 4) & 0xFF);
    si[12] = char((sampleRate & 0x0F) << 4);
    si[13] = char((totalSamples >> 32) & 0x0F);
    si[14] = char((totalSamples >> 24) & 0xFF);
    si[15] = char((totalSamples >> 16) & 0xFF);
    si[16] = char((totalSamples >> 8) & 0xFF);
    si[17] = char(totalSamples & 0xFF);
    data.append(si);

    // VORBIS_COMMENT block (type 4, last = 0x84)
    QByteArray vc;
    const QByteArray vendor("LeleTest");
    writeLE32(vc, quint32(vendor.size()));
    vc.append(vendor);
    const QList<QByteArray> comments = {
        QByteArray("TITLE=") + title.toUtf8(),
        QByteArray("ARTIST=") + artist.toUtf8(),
        QByteArray("ALBUM=") + album.toUtf8()
    };
    writeLE32(vc, quint32(comments.size()));
    for (const QByteArray &c : comments) {
        writeLE32(vc, quint32(c.size()));
        vc.append(c);
    }
    data.append(char(0x84));
    data.append(char((vc.size() >> 16) & 0xFF));
    data.append(char((vc.size() >> 8) & 0xFF));
    data.append(char(vc.size() & 0xFF));
    data.append(vc);

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    f.write(data);
    return true;
}

Track makeTrack(const QString &id, const QString &title, const QString &artist, const QString &album)
{
    Track t;
    t.id = id;
    t.title = title;
    t.artist = artist;
    t.album = album;
    t.filePath = QStringLiteral("C:/fake/%1.flac").arg(id);
    t.durationMs = 180000;
    return t;
}

} // namespace

class TestCore : public QObject {
    Q_OBJECT
private slots:
    void testDoublyLinkedListInvariants();
    void testPlayQueueOperationsAndModes();
    void testTrieIndexUnicodeAndFallback();
    void testMetadataReaderMp3FlacWav();
    void testLyricParserMultiTimestampAndOffset();
    void testDatabaseSchemaMigrationAndMySqlFallback();
    void testPlaylistLifecycleAndReorder();
    void testLocalLibraryAsyncScanAndSafeRemove();
    void testCrashLoggerAndExport();
};

void TestCore::testDoublyLinkedListInvariants()
{
    DoublyLinkedList<int> list;
    QVERIFY(list.isEmpty());
    QVERIFY(list.verifyInvariants());

    auto *a = list.pushBack(1);
    auto *b = list.pushBack(2);
    auto *c = list.pushBack(3);
    QCOMPARE(list.size(), 3);
    QVERIFY(list.verifyInvariants());

    auto *x = list.insertAfter(a, 10);
    QCOMPARE(list.toVector(), (QVector<int>{1, 10, 2, 3}));
    QVERIFY(list.verifyInvariants());

    QVERIFY(list.moveNodeBefore(c, a));
    QCOMPARE(list.toVector(), (QVector<int>{3, 1, 10, 2}));
    QVERIFY(list.verifyInvariants());

    QVERIFY(list.moveNodeAfter(x, b));
    QCOMPARE(list.toVector(), (QVector<int>{3, 1, 2, 10}));
    QVERIFY(list.verifyInvariants());

    QVERIFY(list.removeNode(b));
    QCOMPARE(list.toVector(), (QVector<int>{3, 1, 10}));
    QVERIFY(list.verifyInvariants());

    list.clear();
    QVERIFY(list.isEmpty());
    QVERIFY(list.verifyInvariants());
}

void TestCore::testPlayQueueOperationsAndModes()
{
    PlayQueue q;
    const Track t1 = makeTrack(QStringLiteral("1"), QStringLiteral("Alpha"), QStringLiteral("A"), QStringLiteral("Al"));
    const Track t2 = makeTrack(QStringLiteral("2"), QStringLiteral("Beta"), QStringLiteral("B"), QStringLiteral("Al"));
    const Track t3 = makeTrack(QStringLiteral("3"), QStringLiteral("Gamma"), QStringLiteral("C"), QStringLiteral("Al"));
    const Track t4 = makeTrack(QStringLiteral("4"), QStringLiteral("Delta"), QStringLiteral("D"), QStringLiteral("Al"));

    q.setTracks({t1, t2, t3}, 0);
    QVERIFY(q.verifyInvariants());
    QCOMPARE(q.currentTrack().id, QStringLiteral("1"));

    // O(1) enqueueNext inserts right after current (index 1)
    q.enqueueNext(t4);
    QCOMPARE(q.trackIds(), (QStringList{QStringLiteral("1"), QStringLiteral("4"), QStringLiteral("2"), QStringLiteral("3")}));
    QCOMPARE(q.currentTrack().id, QStringLiteral("1"));
    QVERIFY(q.verifyInvariants());

    // Removing non-current does not disrupt current
    bool curChanged = false;
    QVERIFY(q.removeAt(2, curChanged));
    QVERIFY(!curChanged);
    QCOMPARE(q.currentTrack().id, QStringLiteral("1"));
    QVERIFY(q.verifyInvariants());

    // Removing current safely moves cursor to next node ("4")
    QVERIFY(q.removeAt(0, curChanged));
    QVERIFY(curChanged);
    QCOMPARE(q.currentTrack().id, QStringLiteral("4"));
    QVERIFY(q.verifyInvariants());

    // Sequential mode stops at tail; LoopAll wraps to head
    QVERIFY(q.moveNext(PlayMode::Sequential, false)); // -> "3"
    QCOMPARE(q.currentTrack().id, QStringLiteral("3"));
    QVERIFY(!q.moveNext(PlayMode::Sequential, false));
    QVERIFY(q.moveNext(PlayMode::LoopAll, false));
    QCOMPARE(q.currentTrack().id, QStringLiteral("4"));

    // RepeatOne stays on same track when auto-advancing
    QVERIFY(q.moveNext(PlayMode::RepeatOne, false));
    QCOMPARE(q.currentTrack().id, QStringLiteral("4"));

    // Deleting last remaining tracks leaves empty state cleanly
    q.clear();
    QVERIFY(q.isEmpty());
    QVERIFY(!q.hasCurrent());
}

void TestCore::testTrieIndexUnicodeAndFallback()
{
    TrackTrieIndex trie;
    trie.insertTrack(makeTrack(QStringLiteral("a"), QStringLiteral("晴天"), QStringLiteral("周杰伦"), QStringLiteral("叶惠美")));
    trie.insertTrack(makeTrack(QStringLiteral("b"), QStringLiteral("Merry Christmas Mr. Lawrence"), QStringLiteral("坂本龙一"), QStringLiteral("1996")));
    trie.insertTrack(makeTrack(QStringLiteral("c"), QStringLiteral("晴空万里"), QStringLiteral("林俊杰"), QStringLiteral("夏日")));

    // Chinese prefix
    QCOMPARE(trie.searchIds(QStringLiteral("晴")).size(), 2);
    // Case-insensitive English prefix token
    QCOMPARE(trie.searchIds(QStringLiteral("lawr")).size(), 1);
    QCOMPARE(trie.searchIds(QStringLiteral("lawr")).first(), QStringLiteral("b"));
    // Substring fallback (length >= 2)
    const QStringList sub = trie.searchIds(QStringLiteral("万里"));
    QCOMPARE(sub.size(), 1);
    QCOMPARE(sub.first(), QStringLiteral("c"));

    // Incremental update & remove
    trie.removeTrack(QStringLiteral("c"));
    QCOMPARE(trie.searchIds(QStringLiteral("晴")).size(), 1);
    trie.updateTrack(makeTrack(QStringLiteral("a"), QStringLiteral("稻香"), QStringLiteral("周杰伦"), QStringLiteral("魔杰座")));
    QCOMPARE(trie.searchIds(QStringLiteral("晴")).size(), 0);
    QCOMPARE(trie.searchIds(QStringLiteral("稻")).size(), 1);
}

void TestCore::testMetadataReaderMp3FlacWav()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString mp3Path = dir.filePath(QStringLiteral("sample_cn.mp3"));
    QVERIFY(createSyntheticMp3WithApic(mp3Path, QStringLiteral("夜曲"), QStringLiteral("周杰伦"), QStringLiteral("十一月的萧邦")));
    const MetadataResult mp3Res = LocalMetadataReader::read(mp3Path);
    QVERIFY(mp3Res.ok);
    QCOMPARE(mp3Res.track.title, QStringLiteral("夜曲"));
    QCOMPARE(mp3Res.track.artist, QStringLiteral("周杰伦"));
    QCOMPARE(mp3Res.track.album, QStringLiteral("十一月的萧邦"));
    QCOMPARE(mp3Res.track.durationMs, 123000);
    QVERIFY(mp3Res.track.hasEmbeddedCover);
    QVERIFY(!mp3Res.coverImage.isNull());

    const QString flacPath = dir.filePath(QStringLiteral("sakamoto.flac"));
    QVERIFY(createSyntheticFlac(flacPath, QStringLiteral("Rain"), QStringLiteral("坂本龙一"), QStringLiteral("1996")));
    const MetadataResult flacRes = LocalMetadataReader::read(flacPath);
    QVERIFY(flacRes.ok);
    QCOMPARE(flacRes.track.title, QStringLiteral("Rain"));
    QCOMPARE(flacRes.track.artist, QStringLiteral("坂本龙一"));
    QCOMPARE(flacRes.track.durationMs, 15000);

    const QString wavPath = dir.filePath(QStringLiteral("summer.wav"));
    QVERIFY(createSyntheticWav(wavPath, 3));
    const MetadataResult wavRes = LocalMetadataReader::read(wavPath);
    QVERIFY(wavRes.ok);
    QCOMPARE(wavRes.track.title, QStringLiteral("summer"));
    QCOMPARE(wavRes.track.durationMs, 3000);
}

void TestCore::testLyricParserMultiTimestampAndOffset()
{
    const QString raw = QStringLiteral(
        "[offset:-500]\n"
        "[00:00.20]开头钳制为0\n"
        "[00:10.00][00:30.50]重复副歌行\n"
        "[00:20.00]主歌第二句\n"
        "[bad]忽略非法标签\n");
    const LyricParseResult res = LyricParser::parseText(raw);
    QVERIFY(res.found);
    QCOMPARE(res.lines.size(), 4);
    QCOMPARE(res.lines[0].timeMs, 0);      // clamped >= 0
    QCOMPARE(res.lines[1].timeMs, 9500);   // 10000 - 500
    QCOMPARE(res.lines[2].timeMs, 19500);  // 20000 - 500
    QCOMPARE(res.lines[3].timeMs, 30000);  // 30500 - 500
    QCOMPARE(LyricParser::findActiveLineIndex(res.lines, 15000), 1);
    QCOMPARE(LyricParser::findActiveLineIndex(res.lines, 32000), 3);
}

void TestCore::testDatabaseSchemaMigrationAndMySqlFallback()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // Prepare legacy JSON files for migration test
    QJsonArray tracksArr;
    tracksArr.append(makeTrack(QStringLiteral("legacy1"), QStringLiteral("旧曲目"), QStringLiteral("测试歌手"), QStringLiteral("旧专辑")).toJson());
    tracksArr.append(QStringLiteral("corrupt_entry_to_skip"));
    QFile libFile(dir.filePath(QStringLiteral("local_library.json")));
    QVERIFY(libFile.open(QIODevice::WriteOnly));
    libFile.write(QJsonDocument(tracksArr).toJson());
    libFile.close();

    // Test MySQL unavailable fallback to SQLite gracefully
    DatabaseManager db(dir.path());
    DbConfig cfg;
    cfg.driver = QStringLiteral("QMYSQL");
    cfg.sqlitePath = dir.filePath(QStringLiteral("lelepulse.db"));
    cfg.mysqlHost = QStringLiteral("127.0.0.1");
    cfg.mysqlPort = 33999;
    cfg.connectTimeoutSec = 1;
    QVERIFY(db.initialize(cfg, true));
    QVERIFY(db.isOpen());
    QCOMPARE(db.activeDriver(), QStringLiteral("QSQLITE"));

    // Verify migration backed up legacy JSON
    QVERIFY(QFile::exists(dir.filePath(QStringLiteral("local_library.json.bak"))));
    const auto loaded = db.loadAllTracks();
    QCOMPARE(loaded.size(), 1);
    QCOMPARE(loaded.first().title, QStringLiteral("旧曲目"));

    // Settings persistence
    QVERIFY(db.setSetting(QStringLiteral("theme/style"), QStringLiteral("wabisabi")));
    QCOMPARE(db.getSetting(QStringLiteral("theme/style")), QStringLiteral("wabisabi"));
}

void TestCore::testPlaylistLifecycleAndReorder()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    DatabaseManager db(dir.path());
    QVERIFY(db.initialize());

    const Track t1 = makeTrack(QStringLiteral("p1"), QStringLiteral("T1"), QStringLiteral("A1"), QStringLiteral("Al"));
    const Track t2 = makeTrack(QStringLiteral("p2"), QStringLiteral("T2"), QStringLiteral("A2"), QStringLiteral("Al"));
    const Track t3 = makeTrack(QStringLiteral("p3"), QStringLiteral("T3"), QStringLiteral("A3"), QStringLiteral("Al"));
    QVERIFY(db.upsertTracksBatch({t1, t2, t3}));

    PlaylistManager pm(&db);
    pm.loadFromDatabase();

    // Protected system playlists cannot be deleted or renamed
    QVERIFY(!pm.deletePlaylist(QLatin1String(Playlist::kFavoritesId)));
    QVERIFY(!pm.updatePlaylist(QLatin1String(Playlist::kRecentId), QStringLiteral("Hack"), QString(), QString()));

    // Custom playlist CRUD + doubly linked list reorder + dedup
    const QString pid = pm.createPlaylist(QStringLiteral("测试歌单"), QStringLiteral("简介"), QStringLiteral("#FF5D5D"));
    QVERIFY(!pid.isEmpty());
    QVERIFY(pm.addTrack(pid, t1.id));
    QVERIFY(!pm.addTrack(pid, t1.id)); // dedup
    QVERIFY(pm.addTrack(pid, t2.id));
    QVERIFY(pm.addTrack(pid, t3.id));

    // Move t3 (index 2) to head (index 0)
    QVERIFY(pm.moveTrack(pid, 2, 0));
    Playlist out;
    QVERIFY(pm.findPlaylist(pid, out));
    QCOMPARE(out.trackIds, (QStringList{t3.id, t1.id, t2.id}));

    // Verify recent playlist cap of 50
    for (int i = 0; i < 60; ++i) {
        const QString id = QStringLiteral("rec_%1").arg(i);
        db.upsertTrack(makeTrack(id, id, QStringLiteral("A"), QStringLiteral("Al")));
        pm.recordRecentPlay(id);
    }
    Playlist recent;
    QVERIFY(pm.findPlaylist(QLatin1String(Playlist::kRecentId), recent));
    QCOMPARE(recent.trackIds.size(), Playlist::kMaxRecentTracks);
    QCOMPARE(recent.trackIds.first(), QStringLiteral("rec_59"));
}

void TestCore::testLocalLibraryAsyncScanAndSafeRemove()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString musicDir = dir.filePath(QStringLiteral("music"));
    QDir().mkpath(musicDir + QStringLiteral("/sub"));
    const QString wav1 = musicDir + QStringLiteral("/one.wav");
    const QString mp32 = musicDir + QStringLiteral("/sub/two.mp3");
    QVERIFY(createSyntheticWav(wav1, 2));
    QVERIFY(createSyntheticMp3WithApic(mp32, QStringLiteral("第二首"), QStringLiteral("歌手B"), QStringLiteral("专辑B")));

    DatabaseManager db(dir.filePath(QStringLiteral("data")));
    QVERIFY(db.initialize());
    CoverCache cache(dir.filePath(QStringLiteral("covers")));
    LocalLibraryManager lib(&db, &cache);
    QSignalSpy finishSpy(&lib, &LocalLibraryManager::scanFinished);

    lib.importFolder(musicDir, true);
    QVERIFY(finishSpy.wait(10000));
    QCOMPARE(lib.allTracks().size(), 2);

    // Trie search reflects newly scanned tracks immediately
    QCOMPARE(lib.search(QStringLiteral("第二首")).size(), 1);

    // Remove track from index MUST NOT delete original audio file on disk
    const QString firstId = lib.allTracks().first().id;
    QVERIFY(lib.removeTrack(firstId));
    QCOMPARE(lib.allTracks().size(), 1);
    QVERIFY(QFileInfo::exists(wav1));
    QVERIFY(QFileInfo::exists(mp32));
}

void TestCore::testCrashLoggerAndExport()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    auto &logger = CrashLogger::instance();
    logger.install(dir.path());
    logger.recordMessage(QStringLiteral("INFO "), QStringLiteral("CrashLogger unit test line"));

    const QString crashPath = logger.generateTestCrashReport(QStringLiteral("UnitTest simulated crash"));
    QVERIFY(!crashPath.isEmpty());
    QVERIFY(QFileInfo::exists(crashPath));
    QVERIFY(!logger.listCrashFiles().isEmpty());

    const QString exportPath = dir.filePath(QStringLiteral("exported_diag.log"));
    QString err;
    QVERIFY(logger.exportDiagnosticReport(exportPath, QStringLiteral("Tracks=42\nStyle=Memphis"), &err));
    QVERIFY(QFileInfo::exists(exportPath));

    QFile ef(exportPath);
    QVERIFY(ef.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString body = QString::fromUtf8(ef.readAll());
    QVERIFY(body.contains(QStringLiteral("DIAGNOSTIC_TEST_CRASH")));
    QVERIFY(body.contains(QStringLiteral("Tracks=42")));
    QVERIFY(body.contains(QStringLiteral("CrashLogger unit test line")));
}

QTEST_MAIN(TestCore)
#include "test_core.moc"
