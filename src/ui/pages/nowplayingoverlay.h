#pragma once

#include "core/lyrics/lyricparser.h"
#include "core/metadata/covercache.h"
#include "core/models/track.h"
#include "core/playback/playqueue.h"
#include "ui/theme/thememanager.h"
#include "ui/widgets/clickablebarslider.h"

#include <QLabel>
#include <QListWidget>
#include <QPoint>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QVariantAnimation>
#include <QVector>
#include <QWidget>

class VinylArtworkCard : public QWidget {
    Q_OBJECT
public:
    explicit VinylArtworkCard(QWidget *parent = nullptr);
    void setArtwork(const QPixmap &cover);
    void setPlaying(bool playing);
    void setAngle(qreal deg) { m_angle = deg; update(); }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QPixmap m_cover;
    QTimer *m_timer = nullptr;
    qreal m_angle = 0.0;
    bool m_playing = false;
};

class LyricStageCanvas : public QWidget {
    Q_OBJECT
public:
    explicit LyricStageCanvas(QWidget *parent = nullptr);
    void setLyrics(const QVector<LyricLine> &lines, const QString &hint);
    void setPositionMs(qint64 posMs);
    int activeIndex() const { return m_activeIdx; }

signals:
    void seekRequested(qint64 timeMs);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    QVector<LyricLine> m_lines;
    QString m_hint = QStringLiteral("暂无歌词，可点击右上角导入外挂 .lrc");
    int m_activeIdx = -1;
    qreal m_scrollOffset = 0.0;
    qreal m_targetOffset = 0.0;
    bool m_userScrolling = false;
    QTimer *m_smoothTimer = nullptr;
    QVector<QPair<QRectF, int>> m_lineRects;
};

class NowPlayingOverlay : public QWidget {
    Q_OBJECT
public:
    explicit NowPlayingOverlay(CoverCache *coverCache, QWidget *parent = nullptr);

    void openStage(bool showQueueTab = false);
    void closeStage(bool instant = false);
    void showQueueTab(bool showQueue);
    bool isOpen() const { return m_open; }

    void setTrack(const Track &track, bool isFavorite);
    void setPlaying(bool playing);
    void setPosition(qint64 posMs, qint64 durationMs);
    void setPlayMode(PlayMode mode);
    void setVolume(int percent, bool muted);
    void setLyrics(const QVector<LyricLine> &lines, const QString &encoding, int offsetMs, const QString &hint);
    void setQueue(const QVector<Track> &tracks, int currentIndex);
    void setActiveStyle(ArtStyle style);

signals:
    void styleSelected(ArtStyle style, const QPoint &globalOrigin);
    void importLyricRequested();
    void adjustOffsetRequested(int deltaMs);
    void toggleFavoriteRequested();
    void togglePlayPauseRequested();
    void previousRequested();
    void nextRequested();
    void seekRequested(qint64 positionMs);
    void cycleModeRequested();
    void volumeChangedRequested(int percent);
    void toggleMuteRequested();
    void playQueueIndexRequested(int index);
    void removeQueueItemRequested(int index);
    void moveQueueItemRequested(int fromIndex, int toIndex);
    void clearQueueRequested();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void refreshModeButtons();
    void refreshStylePills();

    CoverCache *m_coverCache = nullptr;
    bool m_open = false;
    bool m_showQueue = false;
    qint64 m_durationMs = 0;
    Track m_track;
    ArtStyle m_activeStyle = ArtStyle::Memphis;
    QVariantAnimation *m_slideAnim = nullptr;

    QLabel *m_styleBadge = nullptr;
    QVector<QPair<ArtStyle, QPushButton *>> m_styleButtons;
    QPushButton *m_favBtn = nullptr;
    QPushButton *m_lyricTabBtn = nullptr;
    QPushButton *m_queueTabBtn = nullptr;

    VinylArtworkCard *m_vinylCard = nullptr;
    QLabel *m_trackTitleLbl = nullptr;
    QLabel *m_trackMetaLbl = nullptr;
    QLabel *m_formatBadge = nullptr;

    QStackedWidget *m_rightStack = nullptr;
    LyricStageCanvas *m_lyricCanvas = nullptr;
    QLabel *m_lyricStatusLbl = nullptr;
    QListWidget *m_queueList = nullptr;

    QLabel *m_miniTitleLbl = nullptr;
    QLabel *m_miniArtistLbl = nullptr;
    QLabel *m_elapsedLbl = nullptr;
    QLabel *m_totalLbl = nullptr;
    ClickableBarSlider *m_progressSlider = nullptr;
    QPushButton *m_modeBtn = nullptr;
    QPushButton *m_playBtn = nullptr;
    QPushButton *m_muteBtn = nullptr;
    ClickableBarSlider *m_volumeSlider = nullptr;
};
