#pragma once

#include "core/lyrics/lyricparser.h"
#include "core/metadata/locallibrarymanager.h"
#include "core/models/track.h"
#include "core/playback/playqueue.h"
#include "core/storage/databasemanager.h"

#include <QAudioOutput>
#include <QMediaPlayer>
#include <QObject>
#include <QVector>

class PlaybackController : public QObject {
    Q_OBJECT
public:
    static constexpr qint64 kRewindThresholdMs = 4000;
    static constexpr qint64 kSeekStepMs = 5000;

    explicit PlaybackController(DatabaseManager *db, LocalLibraryManager *library, QObject *parent = nullptr);
    ~PlaybackController() override = default;

    void restoreQueueFromDatabase();

    // Queue actions (F5)
    void playTrackList(const QVector<Track> &tracks, int startIndex = 0);
    void playSingle(const Track &track);
    void enqueueNext(const Track &track);
    void removeQueueItem(int index);
    void moveQueueItem(int fromIndex, int toIndex);
    void playQueueIndex(int index);
    void clearQueue();

    // Playback actions (F4 & F6)
    void togglePlayPause();
    void play();
    void pause();
    void stop();
    void next(bool userInitiated = true);
    void previous();
    void seekTo(qint64 positionMs);
    void seekRelative(qint64 deltaMs);
    void setVolume(int percent);
    void toggleMute();
    void setPlayMode(PlayMode mode);
    void cyclePlayMode();

    // Lyrics actions (F7)
    bool loadExternalLyricFile(const QString &lrcPath);
    void adjustLyricOffset(int deltaMs);
    void reloadLyricsForCurrent();

    // State getters
    bool isPlaying() const { return m_player->playbackState() == QMediaPlayer::PlayingState; }
    bool hasCurrent() const { return m_queue.hasCurrent(); }
    Track currentTrack() const { return m_queue.currentTrack(); }
    int currentQueueIndex() const { return m_queue.currentIndex(); }
    QVector<Track> queueTracks() const { return m_queue.toVector(); }
    PlayMode playMode() const { return m_mode; }
    qint64 positionMs() const { return m_player->position(); }
    qint64 durationMs() const { return m_effectiveDurationMs; }
    int volumePercent() const { return m_volumePercent; }
    bool isMuted() const { return m_muted; }

    QVector<LyricLine> lyrics() const { return m_lyrics; }
    QString lyricEncoding() const { return m_lyricEncoding; }
    QString lyricSourcePath() const { return m_lyricSourcePath; }
    int lyricOffsetMs() const { return m_lyricOffsetMs; }
    QString lyricHint() const { return m_lyricHint; }

signals:
    void playbackStateChanged(bool playing);
    void currentTrackChanged(const Track &track);
    void positionChanged(qint64 positionMs);
    void durationChanged(qint64 durationMs);
    void volumeChanged(int percent, bool muted);
    void playModeChanged(PlayMode mode);
    void queueChanged();
    void lyricsChanged();
    void trackStartedForHistory(const QString &trackId);
    void statusMessage(const QString &message, bool isError);

private:
    void startCurrentTrack(bool autoPlay = true);
    void persistQueue();
    void loadLyricsForTrack(const Track &track);
    void onMediaStatusChanged(QMediaPlayer::MediaStatus status);
    void onPlayerError(QMediaPlayer::Error error, const QString &errorString);
    void onPlayerDurationChanged(qint64 duration);

    DatabaseManager *m_db = nullptr;
    LocalLibraryManager *m_library = nullptr;
    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audioOutput = nullptr;
    PlayQueue m_queue;
    PlayMode m_mode = PlayMode::LoopAll;

    int m_volumePercent = 80;
    int m_volumeBeforeMute = 80;
    bool m_muted = false;
    qint64 m_effectiveDurationMs = 0;

    QString m_lastActivateId;
    qint64 m_lastActivateAt = 0;

    QVector<LyricLine> m_lyrics;
    QString m_lyricEncoding;
    QString m_lyricSourcePath;
    int m_lyricOffsetMs = 0;
    QString m_lyricHint;
};
