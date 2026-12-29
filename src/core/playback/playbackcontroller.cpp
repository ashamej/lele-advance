#include "core/playback/playbackcontroller.h"

#include <QDateTime>
#include <QFileInfo>
#include <QUrl>
#include <algorithm>

PlaybackController::PlaybackController(DatabaseManager *db, LocalLibraryManager *library, QObject *parent)
    : QObject(parent)
    , m_db(db)
    , m_library(library)
    , m_player(new QMediaPlayer(this))
    , m_audioOutput(new QAudioOutput(this))
{
    m_player->setAudioOutput(m_audioOutput);

    if (m_db) {
        m_volumePercent = qBound(0, m_db->getSetting(QStringLiteral("player/volume"), QStringLiteral("80")).toInt(), 100);
        m_volumeBeforeMute = m_volumePercent > 0 ? m_volumePercent : 80;
        const int modeInt = m_db->getSetting(QStringLiteral("player/mode"), QStringLiteral("1")).toInt();
        m_mode = static_cast<PlayMode>(qBound(0, modeInt, 3));
    }
    m_audioOutput->setVolume(m_volumePercent / 100.0f);

    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState st) {
        emit playbackStateChanged(st == QMediaPlayer::PlayingState);
    });
    connect(m_player, &QMediaPlayer::positionChanged, this, &PlaybackController::positionChanged);
    connect(m_player, &QMediaPlayer::durationChanged, this, &PlaybackController::onPlayerDurationChanged);
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, &PlaybackController::onMediaStatusChanged);
    connect(m_player, &QMediaPlayer::errorOccurred, this, &PlaybackController::onPlayerError);
}

void PlaybackController::restoreQueueFromDatabase()
{
    if (!m_db || !m_library) {
        return;
    }
    int curIdx = -1;
    const QStringList ids = m_db->loadPlayQueue(curIdx);
    QVector<Track> tracks;
    tracks.reserve(ids.size());
    for (const QString &id : ids) {
        Track t;
        if (m_library->findTrack(id, t)) {
            tracks.append(t);
        }
    }
    if (!tracks.isEmpty()) {
        m_queue.setTracks(tracks, qBound(0, curIdx, tracks.size() - 1));
        emit queueChanged();
        const Track cur = m_queue.currentTrack();
        if (cur.isValid()) {
            m_effectiveDurationMs = cur.durationMs;
            loadLyricsForTrack(cur);
            emit currentTrackChanged(cur);
            emit durationChanged(m_effectiveDurationMs);
        }
    }
}

void PlaybackController::persistQueue()
{
    if (m_db) {
        m_db->savePlayQueue(m_queue.trackIds(), m_queue.currentIndex());
    }
}

void PlaybackController::playTrackList(const QVector<Track> &tracks, int startIndex)
{
    if (tracks.isEmpty()) {
        emit statusMessage(QStringLiteral("E2201：播放队列为空，请先添加曲目"), false);
        return;
    }
    m_queue.setTracks(tracks, startIndex);
    persistQueue();
    emit queueChanged();
    startCurrentTrack(true);
}

void PlaybackController::playSingle(const Track &track)
{
    if (!track.isValid()) {
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (track.id == m_lastActivateId && (now - m_lastActivateAt) < 180) {
        return; // debounce rapid double-click
    }
    m_lastActivateId = track.id;
    m_lastActivateAt = now;

    m_queue.playSingle(track);
    persistQueue();
    emit queueChanged();
    startCurrentTrack(true);
}

void PlaybackController::enqueueNext(const Track &track)
{
    if (!track.isValid()) {
        return;
    }
    const bool wasEmpty = m_queue.isEmpty();
    m_queue.enqueueNext(track);
    persistQueue();
    emit queueChanged();
    if (wasEmpty) {
        startCurrentTrack(true);
    } else {
        emit statusMessage(QStringLiteral("已插队到下一首播放：%1").arg(track.displayTitle()), false);
    }
}

void PlaybackController::removeQueueItem(int index)
{
    if (index < 0 || index >= m_queue.size()) {
        emit statusMessage(QStringLiteral("E2202：队列索引越界，操作已忽略"), false);
        return;
    }
    bool currentChanged = false;
    if (!m_queue.removeAt(index, currentChanged)) {
        return;
    }
    persistQueue();
    emit queueChanged();

    if (m_queue.isEmpty()) {
        stop();
        m_effectiveDurationMs = 0;
        m_lyrics.clear();
        m_lyricHint = QStringLiteral("播放队列为空");
        emit currentTrackChanged(Track{});
        emit durationChanged(0);
        emit lyricsChanged();
        return;
    }

    if (currentChanged) {
        startCurrentTrack(isPlaying());
    }
}

void PlaybackController::moveQueueItem(int fromIndex, int toIndex)
{
    if (m_queue.moveItem(fromIndex, toIndex)) {
        persistQueue();
        emit queueChanged();
    }
}

void PlaybackController::playQueueIndex(int index)
{
    if (!m_queue.setCurrentIndex(index)) {
        emit statusMessage(QStringLiteral("E2202：队列索引越界，操作已忽略"), false);
        return;
    }
    persistQueue();
    emit queueChanged();
    startCurrentTrack(true);
}

void PlaybackController::clearQueue()
{
    stop();
    m_queue.clear();
    m_effectiveDurationMs = 0;
    m_lyrics.clear();
    m_lyricHint = QStringLiteral("暂无播放曲目");
    persistQueue();
    emit queueChanged();
    emit currentTrackChanged(Track{});
    emit durationChanged(0);
    emit lyricsChanged();
}

void PlaybackController::startCurrentTrack(bool autoPlay)
{
    const Track cur = m_queue.currentTrack();
    if (!cur.isValid()) {
        return;
    }
    if (!QFileInfo::exists(cur.filePath)) {
        emit statusMessage(QStringLiteral("E1302：音源文件已移动或删除，无法播放：%1").arg(cur.displayTitle()), true);
        if (m_library) {
            m_library->verifyFilesExistence();
        }
        return;
    }

    m_effectiveDurationMs = cur.durationMs;
    m_player->setSource(QUrl::fromLocalFile(cur.filePath));
    loadLyricsForTrack(cur);
    emit currentTrackChanged(cur);
    emit durationChanged(m_effectiveDurationMs);
    emit positionChanged(0);

    if (autoPlay) {
        m_player->play();
        if (m_db) {
            m_db->recordPlayHistory(cur.id, QDateTime::currentMSecsSinceEpoch(), 0);
        }
        emit trackStartedForHistory(cur.id);
    }
}

void PlaybackController::togglePlayPause()
{
    if (!m_queue.hasCurrent()) {
        emit statusMessage(QStringLiteral("E2201：播放队列为空，请先添加曲目"), false);
        return;
    }
    if (isPlaying()) {
        m_player->pause();
    } else if (m_player->source().isEmpty()) {
        startCurrentTrack(true);
    } else {
        m_player->play();
    }
}

void PlaybackController::play()
{
    if (m_queue.hasCurrent()) {
        if (m_player->source().isEmpty()) {
            startCurrentTrack(true);
        } else {
            m_player->play();
        }
    }
}

void PlaybackController::pause()
{
    m_player->pause();
}

void PlaybackController::stop()
{
    m_player->stop();
    emit positionChanged(0);
}

void PlaybackController::next(bool userInitiated)
{
    if (m_queue.isEmpty()) {
        emit statusMessage(QStringLiteral("E2201：播放队列为空，请先添加曲目"), false);
        return;
    }
    if (!m_queue.moveNext(m_mode, userInitiated)) {
        stop();
        emit statusMessage(QStringLiteral("E2301：已到达顺序播放列表末尾，播放已停止"), false);
        return;
    }
    persistQueue();
    emit queueChanged();
    startCurrentTrack(true);
}

void PlaybackController::previous()
{
    if (m_queue.isEmpty()) {
        emit statusMessage(QStringLiteral("E2201：播放队列为空，请先添加曲目"), false);
        return;
    }
    // 4-second rewind rule (F6)
    if (m_player->position() > kRewindThresholdMs) {
        seekTo(0);
        return;
    }
    if (!m_queue.movePrevious(m_mode)) {
        seekTo(0);
        return;
    }
    persistQueue();
    emit queueChanged();
    startCurrentTrack(true);
}

void PlaybackController::seekTo(qint64 positionMs)
{
    if (!m_queue.hasCurrent()) {
        return;
    }
    const qint64 maxMs = std::max<qint64>(0, m_effectiveDurationMs);
    const qint64 target = maxMs > 0 ? qBound<qint64>(0, positionMs, maxMs) : std::max<qint64>(0, positionMs);
    m_player->setPosition(target);
    emit positionChanged(target);
}

void PlaybackController::seekRelative(qint64 deltaMs)
{
    seekTo(m_player->position() + deltaMs);
}

void PlaybackController::setVolume(int percent)
{
    const int clamped = qBound(0, percent, 100);
    m_volumePercent = clamped;
    if (clamped > 0 && m_muted) {
        m_muted = false;
        m_audioOutput->setMuted(false);
    }
    if (clamped > 0) {
        m_volumeBeforeMute = clamped;
    }
    m_audioOutput->setVolume(clamped / 100.0f);
    if (m_db) {
        m_db->setSetting(QStringLiteral("player/volume"), QString::number(clamped));
    }
    emit volumeChanged(m_volumePercent, m_muted);
}

void PlaybackController::toggleMute()
{
    if (m_muted) {
        m_muted = false;
        m_volumePercent = m_volumeBeforeMute > 0 ? m_volumeBeforeMute : 80;
        m_audioOutput->setMuted(false);
        m_audioOutput->setVolume(m_volumePercent / 100.0f);
    } else {
        m_volumeBeforeMute = m_volumePercent > 0 ? m_volumePercent : 80;
        m_muted = true;
        m_audioOutput->setMuted(true);
    }
    emit volumeChanged(m_volumePercent, m_muted);
}

void PlaybackController::setPlayMode(PlayMode mode)
{
    m_mode = mode;
    if (m_db) {
        m_db->setSetting(QStringLiteral("player/mode"), QString::number(static_cast<int>(mode)));
    }
    emit playModeChanged(m_mode);
}

void PlaybackController::cyclePlayMode()
{
    const int nextMode = (static_cast<int>(m_mode) + 1) % 4;
    setPlayMode(static_cast<PlayMode>(nextMode));
}

void PlaybackController::loadLyricsForTrack(const Track &track)
{
    m_lyrics.clear();
    m_lyricEncoding.clear();
    m_lyricSourcePath.clear();
    m_lyricOffsetMs = 0;
    m_lyricHint = QStringLiteral("暂无歌词，可点击右上角导入外挂 .lrc");

    LyricCacheEntry cached;
    QString preferredPath;
    int cachedOffset = 0;
    if (m_db && m_db->loadLyricCache(track.id, cached)) {
        cachedOffset = cached.offsetMs;
        if (!cached.lrcPath.isEmpty() && QFileInfo::exists(cached.lrcPath)) {
            preferredPath = cached.lrcPath;
        }
    }

    LyricParseResult res = !preferredPath.isEmpty()
        ? LyricParser::loadFromFile(preferredPath, cachedOffset)
        : LyricParser::loadForAudio(track.filePath, cachedOffset);

    if (res.found) {
        m_lyrics = std::move(res.lines);
        m_lyricEncoding = res.encoding;
        m_lyricSourcePath = res.sourcePath;
        m_lyricOffsetMs = res.offsetMs;
        m_lyricHint.clear();
        if (m_db) {
            LyricCacheEntry entry;
            entry.trackId = track.id;
            entry.lrcPath = m_lyricSourcePath;
            entry.encoding = m_lyricEncoding;
            entry.offsetMs = cachedOffset;
            m_db->saveLyricCache(entry);
        }
    } else if (!res.errorMessage.isEmpty()) {
        m_lyricHint = res.errorMessage;
    }
    emit lyricsChanged();
}

bool PlaybackController::loadExternalLyricFile(const QString &lrcPath)
{
    const Track cur = m_queue.currentTrack();
    if (!cur.isValid()) {
        emit statusMessage(QStringLiteral("E3201：当前未播放曲目，无法绑定歌词"), false);
        return false;
    }
    LyricParseResult res = LyricParser::loadFromFile(lrcPath, 0);
    if (!res.found) {
        emit statusMessage(res.errorMessage.isEmpty()
                               ? QStringLiteral("E3102：所选歌词文件为空或编码无法识别")
                               : res.errorMessage,
                           true);
        return false;
    }
    m_lyrics = std::move(res.lines);
    m_lyricEncoding = res.encoding;
    m_lyricSourcePath = res.sourcePath;
    m_lyricOffsetMs = res.offsetMs;
    m_lyricHint.clear();
    if (m_db) {
        LyricCacheEntry entry;
        entry.trackId = cur.id;
        entry.lrcPath = m_lyricSourcePath;
        entry.encoding = m_lyricEncoding;
        entry.offsetMs = 0;
        m_db->saveLyricCache(entry);
    }
    emit lyricsChanged();
    emit statusMessage(QStringLiteral("已导入外挂歌词（编码：%1）").arg(m_lyricEncoding), false);
    return true;
}

void PlaybackController::adjustLyricOffset(int deltaMs)
{
    const Track cur = m_queue.currentTrack();
    if (!cur.isValid() || m_lyricSourcePath.isEmpty()) {
        return;
    }
    int newExtraOffset = deltaMs;
    LyricCacheEntry cached;
    if (m_db && m_db->loadLyricCache(cur.id, cached)) {
        newExtraOffset = cached.offsetMs + deltaMs;
    }
    LyricParseResult res = LyricParser::loadFromFile(m_lyricSourcePath, newExtraOffset);
    if (res.found) {
        m_lyrics = std::move(res.lines);
        m_lyricOffsetMs = res.offsetMs;
        if (m_db) {
            LyricCacheEntry entry;
            entry.trackId = cur.id;
            entry.lrcPath = m_lyricSourcePath;
            entry.encoding = m_lyricEncoding;
            entry.offsetMs = newExtraOffset;
            m_db->saveLyricCache(entry);
        }
        emit lyricsChanged();
    }
}

void PlaybackController::reloadLyricsForCurrent()
{
    if (m_queue.hasCurrent()) {
        loadLyricsForTrack(m_queue.currentTrack());
    }
}

void PlaybackController::onMediaStatusChanged(QMediaPlayer::MediaStatus status)
{
    if (status == QMediaPlayer::EndOfMedia) {
        next(false);
    }
}

void PlaybackController::onPlayerError(QMediaPlayer::Error error, const QString &errorString)
{
    if (error == QMediaPlayer::NoError) {
        return;
    }
    emit statusMessage(QStringLiteral("E2101：播放失败：%1").arg(errorString), true);
}

void PlaybackController::onPlayerDurationChanged(qint64 duration)
{
    if (duration <= 0) {
        return;
    }
    m_effectiveDurationMs = duration;
    emit durationChanged(duration);
    const Track cur = m_queue.currentTrack();
    if (cur.isValid() && cur.durationMs <= 0 && m_library) {
        m_library->updateTrackDuration(cur.id, int(duration));
    }
}
