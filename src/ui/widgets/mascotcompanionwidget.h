#pragma once

#include <QElapsedTimer>
#include <QPixmap>
#include <QTimer>
#include <QVector>
#include <QWidget>

class MascotCompanionWidget : public QWidget {
    Q_OBJECT
public:
    explicit MascotCompanionWidget(int avatarSize = 112, QWidget *parent = nullptr);

    void setPlaying(bool playing);
    void setCurrentTrackTitle(const QString &title);
    void say(const QString &line, int durationMs = 2600);
    void setCompactMode(bool compact);
    void triggerHappyBounce();
    void setExternalClock(bool enabled);
    void stepFrame(qreal dt);

signals:
    void hideRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    struct NoteParticle {
        qreal x = 0.0;
        qreal y = 0.0;
        qreal vy = 0.0;
        qreal life = 0.0;
        qreal maxLife = 1.0;
        bool doubleNote = false;
    };

    void spawnNote();
    void updateTimerState();
    void ensureScaledSprites(qreal dpr);
    QString randomChatter() const;

    QPixmap m_playingImg;
    QPixmap m_idleImg;
    QPixmap m_playingScaled;
    QPixmap m_idleScaled;
    qreal m_cachedDpr = 0.0;
    bool m_playing = false;
    bool m_compact = false;
    bool m_externalClock = false;
    int m_avatarSize = 112;
    QString m_trackTitle;
    QString m_bubbleText;
    qreal m_bubbleRemaining = 0.0;
    qreal m_phase = 0.0;
    qreal m_bounceVel = 0.0;
    qreal m_bounceY = 0.0;
    qreal m_noteTimer = 0.0;
    QVector<NoteParticle> m_notes;
    QTimer *m_timer = nullptr;
    QElapsedTimer m_elapsed;
};
