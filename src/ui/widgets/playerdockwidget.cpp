#include "ui/widgets/playerdockwidget.h"
#include "ui/theme/thememanager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

namespace {

QString modeLabel(PlayMode mode)
{
    switch (mode) {
    case PlayMode::Sequential: return QStringLiteral("顺序");
    case PlayMode::LoopAll: return QStringLiteral("循环");
    case PlayMode::RepeatOne: return QStringLiteral("单曲");
    case PlayMode::Shuffle: return QStringLiteral("随机");
    }
    return QStringLiteral("循环");
}

} // namespace

PlayerDockWidget::PlayerDockWidget(QWidget *parent)
    : QWidget(parent)
{
    // Button row (44 px) + 4 px gap + slider hit area (22 px) + card margins
    // (20 px) + outer margins (18 px) require at least 108 px.  Keeping a
    // fixed 112 px reserves breathing room so the seek bar can never overlap
    // the transport buttons.
    setFixedHeight(112);
    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(16, 8, 16, 10);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("PlayerDockCard"));
    outer->addWidget(m_card);

    auto *lay = new QHBoxLayout(m_card);
    lay->setContentsMargins(14, 10, 14, 10);
    lay->setSpacing(12);

    // Z-Bottom-Left: Cover + Title/Artist + Favorite
    m_coverBtn = new QPushButton(m_card);
    m_coverBtn->setFixedSize(48, 48);
    m_coverBtn->setIconSize(QSize(44, 44));
    m_coverBtn->setCursor(Qt::PointingHandCursor);
    m_coverBtn->setToolTip(QStringLiteral("展开沉浸黑胶舞台"));
    connect(m_coverBtn, &QPushButton::clicked, this, [this]() {
        emit openStageRequested(false);
    });
    lay->addWidget(m_coverBtn);

    auto *metaCol = new QVBoxLayout();
    metaCol->setSpacing(2);
    m_titleLbl = new QLabel(QStringLiteral("暂未播放曲目"), m_card);
    QFont tf = m_titleLbl->font();
    tf.setPointSize(10);
    tf.setBold(true);
    m_titleLbl->setFont(tf);
    m_titleLbl->setFixedWidth(185);
    m_artistLbl = new QLabel(QStringLiteral("导入本地音频开始聆听"), m_card);
    m_artistLbl->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 11px;"));
    m_artistLbl->setFixedWidth(185);
    metaCol->addWidget(m_titleLbl);
    metaCol->addWidget(m_artistLbl);
    lay->addLayout(metaCol);

    m_favBtn = new QPushButton(QStringLiteral("♡"), m_card);
    m_favBtn->setObjectName(QStringLiteral("IconButton"));
    m_favBtn->setFixedSize(32, 32);
    m_favBtn->setCursor(Qt::PointingHandCursor);
    m_favBtn->setToolTip(QStringLiteral("收藏至「我喜欢的音乐」"));
    connect(m_favBtn, &QPushButton::clicked, this, &PlayerDockWidget::toggleFavoriteRequested);
    lay->addWidget(m_favBtn);

    // Z-Bottom-Center: Transport controls + Clickable seek bar
    auto *centerCol = new QVBoxLayout();
    centerCol->setSpacing(4);

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(10);
    btnRow->addStretch();

    m_modeBtn = new QPushButton(QStringLiteral("循环"), m_card);
    m_modeBtn->setObjectName(QStringLiteral("GhostButton"));
    m_modeBtn->setFixedSize(52, 32);
    m_modeBtn->setCursor(Qt::PointingHandCursor);
    m_modeBtn->setToolTip(QStringLiteral("切换播放模式（顺序 / 列表循环 / 单曲循环 / 随机）"));
    connect(m_modeBtn, &QPushButton::clicked, this, &PlayerDockWidget::cycleModeRequested);
    btnRow->addWidget(m_modeBtn);

    m_prevBtn = new QPushButton(QStringLiteral("|◀"), m_card);
    m_prevBtn->setObjectName(QStringLiteral("IconButton"));
    m_prevBtn->setFixedSize(34, 34);
    m_prevBtn->setCursor(Qt::PointingHandCursor);
    m_prevBtn->setToolTip(QStringLiteral("上一曲（进度 > 4s 回零重播 · Ctrl+Left）"));
    connect(m_prevBtn, &QPushButton::clicked, this, &PlayerDockWidget::previousRequested);
    btnRow->addWidget(m_prevBtn);

    m_playBtn = new QPushButton(QStringLiteral("▶"), m_card);
    m_playBtn->setObjectName(QStringLiteral("PlayCircleButton"));
    m_playBtn->setFixedSize(44, 44);
    m_playBtn->setCursor(Qt::PointingHandCursor);
    m_playBtn->setToolTip(QStringLiteral("播放 / 暂停（Space）"));
    connect(m_playBtn, &QPushButton::clicked, this, &PlayerDockWidget::togglePlayPauseRequested);
    btnRow->addWidget(m_playBtn);

    m_nextBtn = new QPushButton(QStringLiteral("▶|"), m_card);
    m_nextBtn->setObjectName(QStringLiteral("IconButton"));
    m_nextBtn->setFixedSize(34, 34);
    m_nextBtn->setCursor(Qt::PointingHandCursor);
    m_nextBtn->setToolTip(QStringLiteral("下一曲（Ctrl+Right）"));
    connect(m_nextBtn, &QPushButton::clicked, this, &PlayerDockWidget::nextRequested);
    btnRow->addWidget(m_nextBtn);

    btnRow->addStretch();
    centerCol->addLayout(btnRow);

    auto *seekRow = new QHBoxLayout();
    seekRow->setSpacing(8);
    m_elapsedLbl = new QLabel(QStringLiteral("00:00"), m_card);
    m_elapsedLbl->setStyleSheet(QStringLiteral(
        "font-family: 'Cascadia Mono','Consolas',monospace; font-size: 11px; color: #6B7280;"));
    m_elapsedLbl->setFixedWidth(44);
    m_elapsedLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_progressSlider = new ClickableBarSlider(Qt::Horizontal, m_card);
    m_progressSlider->setObjectName(QStringLiteral("ProgressSlider"));
    m_progressSlider->setRange(0, 1000);
    connect(m_progressSlider, &ClickableBarSlider::seekRequested, this, [this](int val) {
        if (m_durationMs > 0) {
            emit seekRequested((qint64(val) * m_durationMs) / 1000);
        }
    });

    m_totalLbl = new QLabel(QStringLiteral("00:00"), m_card);
    m_totalLbl->setStyleSheet(QStringLiteral(
        "font-family: 'Cascadia Mono','Consolas',monospace; font-size: 11px; color: #6B7280;"));
    m_totalLbl->setFixedWidth(44);

    seekRow->addWidget(m_elapsedLbl);
    seekRow->addWidget(m_progressSlider, 1);
    seekRow->addWidget(m_totalLbl);
    centerCol->addLayout(seekRow);

    lay->addLayout(centerCol, 1);

    // Z-Bottom-Right: Volume + Queue + Expand Vinyl Stage
    m_muteBtn = new QPushButton(QStringLiteral("音量"), m_card);
    m_muteBtn->setObjectName(QStringLiteral("GhostButton"));
    m_muteBtn->setFixedSize(46, 32);
    m_muteBtn->setCursor(Qt::PointingHandCursor);
    connect(m_muteBtn, &QPushButton::clicked, this, &PlayerDockWidget::toggleMuteRequested);
    lay->addWidget(m_muteBtn);

    m_volumeSlider = new ClickableBarSlider(Qt::Horizontal, m_card);
    m_volumeSlider->setObjectName(QStringLiteral("VolumeSlider"));
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(80);
    m_volumeSlider->setFixedWidth(92);
    connect(m_volumeSlider, &ClickableBarSlider::seekRequested, this, &PlayerDockWidget::volumeChangedRequested);
    lay->addWidget(m_volumeSlider);

    m_queueBtn = new QPushButton(QStringLiteral("队列 0"), m_card);
    m_queueBtn->setFixedSize(72, 32);
    m_queueBtn->setCursor(Qt::PointingHandCursor);
    m_queueBtn->setToolTip(QStringLiteral("查看双向链表播放队列"));
    connect(m_queueBtn, &QPushButton::clicked, this, [this]() {
        emit openStageRequested(true);
    });
    lay->addWidget(m_queueBtn);

    m_stageBtn = new QPushButton(QStringLiteral("黑胶舞台"), m_card);
    m_stageBtn->setFixedSize(82, 32);
    m_stageBtn->setCursor(Qt::PointingHandCursor);
    m_stageBtn->setToolTip(QStringLiteral("展开沉浸黑胶与同步歌词舞台"));
    connect(m_stageBtn, &QPushButton::clicked, this, [this]() {
        emit openStageRequested(false);
    });
    lay->addWidget(m_stageBtn);

    refreshSliderTheme();
    connect(&ThemeManager::instance(), &ThemeManager::styleChanged, this, [this]() {
        refreshSliderTheme();
        if (!m_hasTrack) {
            m_coverBtn->setIcon(QIcon(ThemeManager::instance().generateFallbackCover(QStringLiteral("Lele"), QStringLiteral("Pulse"), 96)));
        }
    });
    m_coverBtn->setIcon(QIcon(ThemeManager::instance().generateFallbackCover(QStringLiteral("Lele"), QStringLiteral("Pulse"), 96)));
}

void PlayerDockWidget::refreshSliderTheme()
{
    const StylePalette &p = ThemeManager::instance().palette();
    m_progressSlider->setTrackColors(p.surfaceAlt(), p.primary(), QColor(255, 255, 255), p.border());
    m_volumeSlider->setTrackColors(p.surfaceAlt(), p.secondary(), QColor(255, 255, 255), p.border());
}

void PlayerDockWidget::setTrackInfo(const Track &track, const QPixmap &cover, bool isFavorite)
{
    m_hasTrack = track.isValid();
    m_isFav = isFavorite;
    if (!m_hasTrack) {
        m_titleLbl->setText(QStringLiteral("暂未播放曲目"));
        m_artistLbl->setText(QStringLiteral("导入本地音频开始聆听"));
        m_coverBtn->setIcon(QIcon(ThemeManager::instance().generateFallbackCover(QStringLiteral("Lele"), QStringLiteral("Pulse"), 96)));
        m_favBtn->setText(QStringLiteral("♡"));
        return;
    }
    const QFontMetrics fm(m_titleLbl->font());
    m_titleLbl->setText(fm.elidedText(track.displayTitle(), Qt::ElideRight, 180));
    m_titleLbl->setToolTip(track.displayTitle());
    const QFontMetrics afm(m_artistLbl->font());
    m_artistLbl->setText(afm.elidedText(track.displayArtist(), Qt::ElideRight, 180));
    m_coverBtn->setIcon(QIcon(cover.isNull()
                                  ? ThemeManager::instance().generateFallbackCover(track.displayTitle(), track.displayArtist(), 96)
                                  : cover));
    m_favBtn->setText(isFavorite ? QStringLiteral("♥") : QStringLiteral("♡"));
    m_favBtn->setStyleSheet(isFavorite ? QStringLiteral("color: #FA2D48; font-size: 16px;") : QStringLiteral("font-size: 16px;"));
}

void PlayerDockWidget::setPlaying(bool playing)
{
    m_playBtn->setText(playing ? QStringLiteral("❚❚") : QStringLiteral("▶"));
}

void PlayerDockWidget::setPosition(qint64 posMs, qint64 durationMs)
{
    m_durationMs = durationMs;
    const QString elapsedText = Track::formatMs(posMs);
    if (m_elapsedLbl->text() != elapsedText) {
        m_elapsedLbl->setText(elapsedText);
    }
    const QString totalText = Track::formatMs(durationMs);
    if (m_totalLbl->text() != totalText) {
        m_totalLbl->setText(totalText);
    }
    if (durationMs > 0) {
        const int targetVal = qBound(0, int((posMs * 1000) / durationMs), 1000);
        if (m_progressSlider->value() != targetVal) {
            m_progressSlider->setValue(targetVal);
        }
    } else if (m_progressSlider->value() != 0) {
        m_progressSlider->setValue(0);
    }
}

void PlayerDockWidget::setPlayMode(PlayMode mode)
{
    m_modeBtn->setText(modeLabel(mode));
}

void PlayerDockWidget::setVolume(int percent, bool muted)
{
    m_volumeSlider->setValue(muted ? 0 : percent);
    m_muteBtn->setText(muted ? QStringLiteral("静音") : QStringLiteral("%1%").arg(percent));
}

void PlayerDockWidget::setQueueCount(int count)
{
    m_queueBtn->setText(QStringLiteral("队列 %1").arg(count));
}
