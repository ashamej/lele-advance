#pragma once

#include "core/models/track.h"
#include "core/playback/playqueue.h"
#include "ui/widgets/clickablebarslider.h"

#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QWidget>

class PlayerDockWidget : public QWidget {
    Q_OBJECT
public:
    explicit PlayerDockWidget(QWidget *parent = nullptr);

    void setTrackInfo(const Track &track, const QPixmap &cover, bool isFavorite);
    void setPlaying(bool playing);
    void setPosition(qint64 posMs, qint64 durationMs);
    void setPlayMode(PlayMode mode);
    void setVolume(int percent, bool muted);
    void setQueueCount(int count);

signals:
    void togglePlayPauseRequested();
    void previousRequested();
    void nextRequested();
    void seekRequested(qint64 positionMs);
    void cycleModeRequested();
    void volumeChangedRequested(int percent);
    void toggleMuteRequested();
    void toggleFavoriteRequested();
    void openStageRequested(bool showQueueTab);

private:
    void refreshSliderTheme();

    QFrame *m_card = nullptr;
    QPushButton *m_coverBtn = nullptr;
    QLabel *m_titleLbl = nullptr;
    QLabel *m_artistLbl = nullptr;
    QPushButton *m_favBtn = nullptr;

    QPushButton *m_modeBtn = nullptr;
    QPushButton *m_prevBtn = nullptr;
    QPushButton *m_playBtn = nullptr;
    QPushButton *m_nextBtn = nullptr;
    QLabel *m_elapsedLbl = nullptr;
    QLabel *m_totalLbl = nullptr;
    ClickableBarSlider *m_progressSlider = nullptr;

    QPushButton *m_muteBtn = nullptr;
    ClickableBarSlider *m_volumeSlider = nullptr;
    QPushButton *m_queueBtn = nullptr;
    QPushButton *m_stageBtn = nullptr;

    qint64 m_durationMs = 0;
    bool m_hasTrack = false;
    bool m_isFav = false;
};
