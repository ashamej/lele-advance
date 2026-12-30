#include "ui/mainwindow.h"
#include "core/diagnostics/crashlogger.h"
#include "ui/dialogs/dbsettingsdialog.h"
#include "ui/dialogs/diagnosticsdialog.h"
#include "ui/dialogs/playlistdialog.h"
#include "ui/widgets/styledecorator.h"

#include <QApplication>
#include <QCursor>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPaintEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QShortcut>
#include <QStandardPaths>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

MainWindow::MainWindow(bool skipIntro, const QString &verifyOutDir, QWidget *parent)
    : QMainWindow(parent)
    , m_verifyOutDir(verifyOutDir)
{
    setWindowTitle(QStringLiteral("乐乐声场 · Lele Pulse"));
    setWindowIcon(QIcon(QStringLiteral(":/images/app_icon.png")));
    resize(1380, 860);
    setMinimumSize(1080, 680);

    // Core services
    m_db = new DatabaseManager();
    if (!m_verifyOutDir.isEmpty()) {
        const QString verifyData = QDir(m_verifyOutDir).filePath(QStringLiteral("_verify_data"));
        delete m_db;
        m_db = new DatabaseManager(verifyData);
    }
    m_db->initialize();
    m_coverCache = new CoverCache(QDir(m_db->appDataDir()).filePath(QStringLiteral("covers")));
    m_library = new LocalLibraryManager(m_db, m_coverCache, this);
    m_playlists = new PlaylistManager(m_db, this);
    m_playback = new PlaybackController(m_db, m_library, this);

    // Restore saved art style & mascot preference
    const QString savedStyle = m_db->getSetting(QStringLiteral("theme/style"), QStringLiteral("memphis"));
    ThemeManager::instance().setStyle(ThemeManager::styleFromId(savedStyle));
    m_mascotVisible = m_db->getSetting(QStringLiteral("ui/mascot_visible"), QStringLiteral("1")) != QLatin1String("0");

    setupUi();
    bindSignals();
    setStyleSheet(ThemeManager::instance().buildStyleSheet());

    m_library->loadFromDatabase();
    m_library->verifyFilesExistence();
    m_playlists->loadFromDatabase();
    m_playback->restoreQueueFromDatabase();

    // Sync initial dock/stage volume & mode
    m_dock->setPlayMode(m_playback->playMode());
    m_stage->setPlayMode(m_playback->playMode());
    m_dock->setVolume(m_playback->volumePercent(), m_playback->isMuted());
    m_stage->setVolume(m_playback->volumePercent(), m_playback->isMuted());

    if (!m_db->lastWarning().isEmpty()) {
        QTimer::singleShot(400, this, [this]() {
            showToast(m_db->lastWarning(), false);
        });
    }

    qApp->installEventFilter(this);

    if (!m_verifyOutDir.isEmpty()) {
        seedDemoDataForVerification();
        QTimer::singleShot(200, this, [this]() {
            exportVerificationScreenshots(m_verifyOutDir);
            qApp->quit();
        });
    } else if (!skipIntro) {
        m_splash = new SplashIntroWidget(this);
        m_splash->setGeometry(rect());
        m_splash->start(3000);
    }
}

MainWindow::~MainWindow()
{
    qApp->removeEventFilter(this);
    delete m_coverCache;
    delete m_db;
}

void MainWindow::setupUi()
{
    auto *central = new QWidget(this);
    setCentralWidget(central);

    auto *mainVBox = new QVBoxLayout(central);
    mainVBox->setContentsMargins(0, 0, 0, 0);
    mainVBox->setSpacing(0);

    // F-Pattern Top Bar
    m_topBar = new TopBarWidget(central);
    mainVBox->addWidget(m_topBar);

    // Body: Left F-Spine Sidebar + Center Content Stack
    auto *bodyRow = new QHBoxLayout();
    bodyRow->setContentsMargins(0, 0, 0, 0);
    bodyRow->setSpacing(0);

    m_sidebar = new SidebarWidget(central);
    bodyRow->addWidget(m_sidebar);

    m_pages = new QStackedWidget(central);
    m_libraryPage = new LibraryPage(m_coverCache, m_pages);
    m_playlistPage = new PlaylistPage(m_coverCache, m_pages);
    m_pages->addWidget(m_libraryPage);
    m_pages->addWidget(m_playlistPage);
    bodyRow->addWidget(m_pages, 1);

    mainVBox->addLayout(bodyRow, 1);

    // Z-Pattern Bottom Floating Playback Dock
    m_dock = new PlayerDockWidget(central);
    mainVBox->addWidget(m_dock);

    // Overlays
    m_stage = new NowPlayingOverlay(m_coverCache, this);
    m_ripple = new RippleTransitionOverlay(this);
    m_sparkOverlay = new SparkBurstOverlay(this);
    m_mascot = new MascotCompanionWidget(92, this);
    connect(m_mascot, &MascotCompanionWidget::hideRequested, this, &MainWindow::onToggleMascot);
    m_mascot->setVisible(m_mascotVisible);
    repositionMascot();
    m_toast = new ToastBanner(this);
}

void MainWindow::bindSignals()
{
    // TopBar
    connect(m_topBar, &TopBarWidget::searchChanged, this, [this](const QString &kw) {
        m_activeKeyword = kw;
        if (m_activeNavKey != QLatin1String("library")) {
            m_activeNavKey = QStringLiteral("library");
            m_sidebar->setActiveKey(m_activeNavKey);
            m_pages->setCurrentWidget(m_libraryPage);
        }
        refreshLibraryView();
    });
    connect(m_topBar, &TopBarWidget::importFolderRequested, this, &MainWindow::onImportFolder);
    connect(m_topBar, &TopBarWidget::importFilesRequested, this, &MainWindow::onImportFiles);
    connect(m_topBar, &TopBarWidget::styleSelected, this, [this](ArtStyle st, const QPoint &origin) {
        applyStyleWithRipple(st, origin, true);
    });
    connect(m_topBar, &TopBarWidget::viewModeChanged, m_libraryPage, &LibraryPage::setViewMode);
    connect(m_topBar, &TopBarWidget::dbSettingsRequested, this, &MainWindow::onOpenDbSettings);
    connect(m_topBar, &TopBarWidget::diagnosticsRequested, this, &MainWindow::onOpenDiagnostics);
    connect(m_topBar, &TopBarWidget::toggleMascotRequested, this, &MainWindow::onToggleMascot);

    // Sidebar
    connect(m_sidebar, &SidebarWidget::librarySelected, this, [this]() {
        m_activeNavKey = QStringLiteral("library");
        m_pages->setCurrentWidget(m_libraryPage);
        refreshLibraryView();
    });
    connect(m_sidebar, &SidebarWidget::playlistSelected, this, [this](const QString &pid) {
        m_activeNavKey = pid;
        m_pages->setCurrentWidget(m_playlistPage);
        refreshActivePlaylistView();
    });
    connect(m_sidebar, &SidebarWidget::createPlaylistRequested, this, &MainWindow::onCreatePlaylist);

    // Library events
    connect(m_library, &LocalLibraryManager::libraryChanged, this, [this]() {
        m_sidebar->updateLibraryCount(m_library->allTracks().size());
        refreshLibraryView();
        refreshActivePlaylistView();
    });
    connect(m_library, &LocalLibraryManager::scanStarted, this, [this](int total) {
        m_libraryPage->setScanProgress(true, 0, total);
    });
    connect(m_library, &LocalLibraryManager::scanProgress, this, [this](int cur, int total, const QString &name) {
        m_libraryPage->setScanProgress(true, cur, total, name);
    });
    connect(m_library, &LocalLibraryManager::scanFinished, this, [this](int, int) {
        m_libraryPage->setScanProgress(false, 0, 0);
    });
    connect(m_library, &LocalLibraryManager::statusMessage, this, &MainWindow::showToast);

    // Library page actions
    connect(m_libraryPage, &LibraryPage::playAllRequested, this, [this]() {
        const auto tracks = m_library->search(m_activeKeyword);
        m_playback->playTrackList(tracks, 0);
    });
    connect(m_libraryPage, &LibraryPage::playTrackRequested, m_playback, &PlaybackController::playTrackList);
    connect(m_libraryPage, &LibraryPage::enqueueNextRequested, m_playback, &PlaybackController::enqueueNext);
    connect(m_libraryPage, &LibraryPage::toggleFavoriteRequested, this, [this](const QString &tid) {
        const bool nowFav = m_playlists->toggleFavorite(tid);
        if (m_sparkOverlay) {
            m_sparkOverlay->triggerAtGlobal(QCursor::pos(), ThemeManager::instance().palette().primary(), 116);
        }
        showToast(nowFav ? QStringLiteral("已收藏至「我喜欢的音乐」") : QStringLiteral("已取消收藏"));
    });
    connect(m_libraryPage, &LibraryPage::addToPlaylistRequested, this, [this](const QString &pid, const QString &tid) {
        if (m_playlists->addTrack(pid, tid)) {
            showToast(QStringLiteral("已加入歌单"));
        }
    });
    connect(m_libraryPage, &LibraryPage::removeTrackRequested, this, [this](const QString &tid) {
        if (m_library->removeTrack(tid)) {
            QStringList valid;
            for (const Track &t : m_library->allTracks()) {
                valid.append(t.id);
            }
            m_playlists->pruneMissingTrackIds(valid);
            showToast(QStringLiteral("已从曲库移除索引（本地原音频文件未被删除）"));
        }
    });
    connect(m_libraryPage, &LibraryPage::rescanRequested, m_library, &LocalLibraryManager::rescanAllFolders);
    connect(m_libraryPage, &LibraryPage::cleanMissingRequested, this, [this]() {
        m_library->cleanMissingTracks();
        QStringList valid;
        for (const Track &t : m_library->allTracks()) {
            valid.append(t.id);
        }
        m_playlists->pruneMissingTrackIds(valid);
    });
    connect(m_libraryPage, &LibraryPage::importFolderRequested, this, &MainWindow::onImportFolder);

    // Playlists
    connect(m_playlists, &PlaylistManager::playlistsChanged, this, [this]() {
        m_sidebar->setPlaylists(m_playlists->allPlaylists());
        if (m_activeNavKey == QLatin1String("library")) {
            refreshLibraryView();
        }
        refreshTrackIndicators();
    });
    connect(m_playlists, &PlaylistManager::playlistContentChanged, this, [this](const QString &pid) {
        if (pid == m_activeNavKey) {
            refreshActivePlaylistView();
        }
        refreshTrackIndicators();
    });
    connect(m_playlists, &PlaylistManager::statusMessage, this, &MainWindow::showToast);

    // Playlist page actions
    connect(m_playlistPage, &PlaylistPage::playAllRequested, this, [this](const QVector<Track> &tracks) {
        m_playback->playTrackList(tracks, 0);
    });
    connect(m_playlistPage, &PlaylistPage::playTrackRequested, m_playback, &PlaybackController::playTrackList);
    connect(m_playlistPage, &PlaylistPage::enqueueNextRequested, m_playback, &PlaybackController::enqueueNext);
    connect(m_playlistPage, &PlaylistPage::toggleFavoriteRequested, m_playlists, &PlaylistManager::toggleFavorite);
    connect(m_playlistPage, &PlaylistPage::removeFromPlaylistRequested, m_playlists, &PlaylistManager::removeTrack);
    connect(m_playlistPage, &PlaylistPage::moveTrackRequested, m_playlists, &PlaylistManager::moveTrack);
    connect(m_playlistPage, &PlaylistPage::editPlaylistRequested, this, &MainWindow::onEditPlaylist);
    connect(m_playlistPage, &PlaylistPage::deletePlaylistRequested, this, [this](const QString &pid) {
        if (m_playlists->deletePlaylist(pid)) {
            m_activeNavKey = QStringLiteral("library");
            m_sidebar->setActiveKey(m_activeNavKey);
            m_pages->setCurrentWidget(m_libraryPage);
        }
    });

    // Playback Controller
    connect(m_playback, &PlaybackController::playbackStateChanged, this, [this](bool playing) {
        m_dock->setPlaying(playing);
        m_stage->setPlaying(playing);
        if (m_mascot) {
            m_mascot->setPlaying(playing);
        }
    });
    connect(m_playback, &PlaybackController::currentTrackChanged, this, [this](const Track &) {
        refreshTrackIndicators();
        refreshLibraryView();
        refreshActivePlaylistView();
    });
    connect(m_playback, &PlaybackController::positionChanged, this, [this](qint64 pos) {
        if (m_stage && m_stage->isOpen()) {
            m_stage->setPosition(pos, m_playback->durationMs());
        } else {
            m_dock->setPosition(pos, m_playback->durationMs());
        }
    });
    connect(m_playback, &PlaybackController::durationChanged, this, [this](qint64 dur) {
        if (m_stage && m_stage->isOpen()) {
            m_stage->setPosition(m_playback->positionMs(), dur);
        } else {
            m_dock->setPosition(m_playback->positionMs(), dur);
        }
    });
    connect(m_playback, &PlaybackController::volumeChanged, this, [this](int pct, bool muted) {
        m_dock->setVolume(pct, muted);
        m_stage->setVolume(pct, muted);
    });
    connect(m_playback, &PlaybackController::playModeChanged, this, [this](PlayMode mode) {
        m_dock->setPlayMode(mode);
        m_stage->setPlayMode(mode);
    });
    connect(m_playback, &PlaybackController::queueChanged, this, [this]() {
        const auto q = m_playback->queueTracks();
        m_dock->setQueueCount(q.size());
        m_stage->setQueue(q, m_playback->currentQueueIndex());
    });
    connect(m_playback, &PlaybackController::lyricsChanged, this, [this]() {
        m_stage->setLyrics(m_playback->lyrics(), m_playback->lyricEncoding(),
                           m_playback->lyricOffsetMs(), m_playback->lyricHint());
    });
    connect(m_playback, &PlaybackController::trackStartedForHistory, m_playlists, &PlaylistManager::recordRecentPlay);
    connect(m_playback, &PlaybackController::statusMessage, this, &MainWindow::showToast);

    // Dock Controls
    connect(m_dock, &PlayerDockWidget::togglePlayPauseRequested, m_playback, &PlaybackController::togglePlayPause);
    connect(m_dock, &PlayerDockWidget::previousRequested, m_playback, &PlaybackController::previous);
    connect(m_dock, &PlayerDockWidget::nextRequested, this, [this]() { m_playback->next(true); });
    connect(m_dock, &PlayerDockWidget::seekRequested, m_playback, &PlaybackController::seekTo);
    connect(m_dock, &PlayerDockWidget::cycleModeRequested, m_playback, &PlaybackController::cyclePlayMode);
    connect(m_dock, &PlayerDockWidget::volumeChangedRequested, m_playback, &PlaybackController::setVolume);
    connect(m_dock, &PlayerDockWidget::toggleMuteRequested, m_playback, &PlaybackController::toggleMute);
    connect(m_dock, &PlayerDockWidget::toggleFavoriteRequested, this, [this]() {
        if (m_playback->hasCurrent()) {
            m_playlists->toggleFavorite(m_playback->currentTrack().id);
            if (m_sparkOverlay) {
                m_sparkOverlay->triggerAtGlobal(QCursor::pos(), ThemeManager::instance().palette().primary(), 110);
            }
        }
    });
    connect(m_dock, &PlayerDockWidget::openStageRequested, this, [this](bool showQueue) {
        if (m_mascot) {
            m_mascot->hide();
        }
        m_stage->setPosition(m_playback->positionMs(), m_playback->durationMs());
        m_stage->openStage(showQueue);
    });

    // Stage Overlay Controls
    connect(m_stage, &NowPlayingOverlay::styleSelected, this, [this](ArtStyle st, const QPoint &origin) {
        applyStyleWithRipple(st, origin, true);
    });
    connect(m_stage, &NowPlayingOverlay::importLyricRequested, this, &MainWindow::onImportExternalLyric);
    connect(m_stage, &NowPlayingOverlay::adjustOffsetRequested, m_playback, &PlaybackController::adjustLyricOffset);
    connect(m_stage, &NowPlayingOverlay::toggleFavoriteRequested, this, [this]() {
        if (m_playback->hasCurrent()) {
            m_playlists->toggleFavorite(m_playback->currentTrack().id);
            if (m_sparkOverlay) {
                m_sparkOverlay->triggerAtGlobal(QCursor::pos(), ThemeManager::instance().palette().primary(), 116);
            }
        }
    });
    connect(m_stage, &NowPlayingOverlay::togglePlayPauseRequested, m_playback, &PlaybackController::togglePlayPause);
    connect(m_stage, &NowPlayingOverlay::previousRequested, m_playback, &PlaybackController::previous);
    connect(m_stage, &NowPlayingOverlay::nextRequested, this, [this]() { m_playback->next(true); });
    connect(m_stage, &NowPlayingOverlay::seekRequested, m_playback, &PlaybackController::seekTo);
    connect(m_stage, &NowPlayingOverlay::cycleModeRequested, m_playback, &PlaybackController::cyclePlayMode);
    connect(m_stage, &NowPlayingOverlay::volumeChangedRequested, m_playback, &PlaybackController::setVolume);
    connect(m_stage, &NowPlayingOverlay::toggleMuteRequested, m_playback, &PlaybackController::toggleMute);
    connect(m_stage, &NowPlayingOverlay::playQueueIndexRequested, m_playback, &PlaybackController::playQueueIndex);
    connect(m_stage, &NowPlayingOverlay::removeQueueItemRequested, m_playback, &PlaybackController::removeQueueItem);
    connect(m_stage, &NowPlayingOverlay::moveQueueItemRequested, m_playback, &PlaybackController::moveQueueItem);
    connect(m_stage, &NowPlayingOverlay::clearQueueRequested, m_playback, &PlaybackController::clearQueue);
    connect(m_stage, &NowPlayingOverlay::stageClosed, this, [this]() {
        m_dock->setPosition(m_playback->positionMs(), m_playback->durationMs());
        if (m_mascot && m_mascotVisible) {
            m_mascot->show();
            repositionMascot();
        }
    });

    // Search Shortcuts (Ctrl+K / Ctrl+F)
    auto *scK = new QShortcut(QKeySequence(QStringLiteral("Ctrl+K")), this);
    connect(scK, &QShortcut::activated, m_topBar, &TopBarWidget::focusSearch);
    auto *scF = new QShortcut(QKeySequence(QStringLiteral("Ctrl+F")), this);
    connect(scF, &QShortcut::activated, m_topBar, &TopBarWidget::focusSearch);
}

void MainWindow::applyStyleWithRipple(ArtStyle style, const QPoint &globalOrigin, bool animate)
{
    if (animate && isVisible()) {
        m_ripple->prepareCover();
    }
    ThemeManager::instance().setStyle(style);
    setStyleSheet(ThemeManager::instance().buildStyleSheet());
    m_topBar->setActiveStyle(style);
    m_stage->setActiveStyle(style);
    refreshTrackIndicators();
    if (m_db) {
        m_db->setSetting(QStringLiteral("theme/style"), ThemeManager::paletteFor(style).id);
    }
    update();
    if (animate && isVisible()) {
        m_ripple->beginReveal(globalOrigin, ThemeManager::paletteFor(style).primary(), 520);
    }
}

void MainWindow::refreshLibraryView()
{
    const QVector<Track> tracks = m_library->search(m_activeKeyword);
    const bool activeQuery = !m_activeKeyword.trimmed().isEmpty();
    m_topBar->setSearchHitCount(tracks.size(), activeQuery);

    Playlist fav;
    QSet<QString> favSet;
    if (m_playlists->findPlaylist(QLatin1String(Playlist::kFavoritesId), fav)) {
        favSet = QSet<QString>(fav.trackIds.begin(), fav.trackIds.end());
    }

    QVector<Playlist> customPls;
    for (const Playlist &p : m_playlists->allPlaylists()) {
        if (!p.isSystem) {
            customPls.append(p);
        }
    }

    m_libraryPage->setTracks(tracks, favSet, customPls,
                             m_playback->hasCurrent() ? m_playback->currentTrack().id : QString(),
                             m_activeKeyword);
}

void MainWindow::refreshActivePlaylistView()
{
    if (m_activeNavKey == QLatin1String("library")) {
        return;
    }
    Playlist pl;
    if (!m_playlists->findPlaylist(m_activeNavKey, pl)) {
        return;
    }
    QVector<Track> ordered;
    ordered.reserve(pl.trackIds.size());
    for (const QString &tid : pl.trackIds) {
        Track t;
        if (m_library->findTrack(tid, t)) {
            ordered.append(t);
        }
    }
    Playlist fav;
    QSet<QString> favSet;
    if (m_playlists->findPlaylist(QLatin1String(Playlist::kFavoritesId), fav)) {
        favSet = QSet<QString>(fav.trackIds.begin(), fav.trackIds.end());
    }
    m_playlistPage->setPlaylistData(pl, ordered, favSet,
                                    m_playback->hasCurrent() ? m_playback->currentTrack().id : QString());
}

void MainWindow::refreshTrackIndicators()
{
    const Track cur = m_playback->currentTrack();
    const bool fav = cur.isValid() && m_playlists->isFavorite(cur.id);
    QPixmap cov;
    if (cur.isValid() && !cur.coverCachePath.isEmpty()) {
        cov = m_coverCache->pixmapForTrack(cur.id, cur.coverCachePath, 96);
    }
    m_dock->setTrackInfo(cur, cov, fav);
    m_stage->setTrack(cur, fav);
    if (m_mascot) {
        m_mascot->setCurrentTrackTitle(cur.isValid() ? cur.displayTitle() : QString());
    }
}

void MainWindow::onImportFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this, QStringLiteral("选择本地音乐文件夹"),
        QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
    if (!dir.isEmpty()) {
        m_library->importFolder(dir, true);
    }
}

void MainWindow::onImportFiles()
{
    const QStringList files = QFileDialog::getOpenFileNames(
        this, QStringLiteral("选择本地音频文件"),
        QStandardPaths::writableLocation(QStandardPaths::MusicLocation),
        QStringLiteral("音频文件 (*.mp3 *.flac *.wav *.m4a *.aac *.ogg *.opus *.wma)"));
    if (!files.isEmpty()) {
        m_library->importFiles(files);
    }
}

void MainWindow::onCreatePlaylist()
{
    PlaylistDialog dlg(QStringLiteral("新建自定义歌单"), QString(), QString(),
                       ThemeManager::instance().palette().secondaryHex, this);
    if (dlg.exec() == QDialog::Accepted) {
        const QString id = m_playlists->createPlaylist(dlg.playlistName(), dlg.description(), dlg.accentColorHex());
        if (!id.isEmpty()) {
            m_activeNavKey = id;
            m_sidebar->setActiveKey(id);
            m_pages->setCurrentWidget(m_playlistPage);
            refreshActivePlaylistView();
        }
    }
}

void MainWindow::onEditPlaylist(const Playlist &pl)
{
    if (pl.isSystem) {
        return;
    }
    PlaylistDialog dlg(QStringLiteral("编辑自定义歌单"), pl.name, pl.description, pl.accentColorHex, this);
    if (dlg.exec() == QDialog::Accepted) {
        m_playlists->updatePlaylist(pl.id, dlg.playlistName(), dlg.description(), dlg.accentColorHex());
    }
}

void MainWindow::onImportExternalLyric()
{
    const QString file = QFileDialog::getOpenFileName(
        this, QStringLiteral("导入外挂 LRC 歌词"),
        QStandardPaths::writableLocation(QStandardPaths::MusicLocation),
        QStringLiteral("LRC 歌词文件 (*.lrc *.LRC)"));
    if (!file.isEmpty()) {
        m_playback->loadExternalLyricFile(file);
    }
}

void MainWindow::onOpenDbSettings()
{
    DbSettingsDialog dlg(m_db, this);
    if (dlg.exec() == QDialog::Accepted) {
        showToast(QStringLiteral("数据库配置已保存，下次启动生效"));
    }
}

QString MainWindow::buildRuntimeSnapshot() const
{
    QString s;
    s += QStringLiteral("数据库驱动   : %1\n").arg(m_db ? m_db->activeDriver() : QStringLiteral("N/A"));
    s += QStringLiteral("数据库路径   : %1\n").arg(m_db ? m_db->activeDatabasePath() : QStringLiteral("N/A"));
    s += QStringLiteral("当前艺术风格 : %1\n").arg(ThemeManager::instance().palette().name);
    s += QStringLiteral("本地曲库数量 : %1 首\n").arg(m_library ? m_library->allTracks().size() : 0);
    s += QStringLiteral("歌单数量     : %1 个\n").arg(m_playlists ? m_playlists->allPlaylists().size() : 0);
    s += QStringLiteral("播放队列数量 : %1 首\n").arg(m_playback ? m_playback->queueTracks().size() : 0);
    s += QStringLiteral("当前播放曲目 : %1\n").arg(
        (m_playback && m_playback->hasCurrent()) ? m_playback->currentTrack().displayTitle() : QStringLiteral("无"));
    s += QStringLiteral("BAE 动效帧   : splash=%1, pulse=%2, spark=%3\n")
             .arg(BaeMotionLibrary::instance().splashFrameCount())
             .arg(BaeMotionLibrary::instance().pulseFrameCount())
             .arg(BaeMotionLibrary::instance().sparkFrameCount());
    return s;
}

void MainWindow::onOpenDiagnostics()
{
    DiagnosticsDialog dlg(buildRuntimeSnapshot(), this);
    dlg.exec();
}

void MainWindow::onToggleMascot()
{
    m_mascotVisible = !m_mascotVisible;
    if (m_db) {
        m_db->setSetting(QStringLiteral("ui/mascot_visible"), m_mascotVisible ? QStringLiteral("1") : QStringLiteral("0"));
    }
    if (m_mascot) {
        m_mascot->setVisible(m_mascotVisible && !(m_stage && m_stage->isOpen()));
        if (m_mascotVisible) {
            repositionMascot();
            m_mascot->say(QStringLiteral("本喵回来陪你啦喵♪"), 2200);
        }
    }
}

void MainWindow::repositionMascot()
{
    if (!m_mascot) {
        return;
    }
    const int x = width() - m_mascot->width() - 22;
    const int y = height() - m_mascot->height() - 94;
    m_mascot->move(qMax(16, x), qMax(68, y));
    if (m_mascot->isVisible()) {
        m_mascot->raise();
    }
}

void MainWindow::showToast(const QString &msg, bool isError)
{
    m_toast->showMessage(msg, isError);
}

void MainWindow::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    StyleDecorator::paintBackground(p, rect(), ThemeManager::instance().currentStyle(),
                                    event ? event->rect() : QRect());
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (m_stage && m_stage->isOpen()) {
        m_stage->setGeometry(rect());
    }
    if (m_mascot) {
        repositionMascot();
    }
    if (m_sparkOverlay && m_sparkOverlay->isVisible()) {
        m_sparkOverlay->setGeometry(rect());
    }
    if (m_splash && m_splash->isVisible()) {
        m_splash->setGeometry(rect());
    }
    if (m_ripple && m_ripple->isVisible()) {
        m_ripple->setGeometry(rect());
    }
    if (m_toast && m_toast->isVisible()) {
        m_toast->reposition();
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_library) {
        m_library->abortScan();
        m_library->waitForScanFinished(3000);
    }
    QMainWindow::closeEvent(event);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress && isActiveWindow()) {
        auto *ke = static_cast<QKeyEvent *>(event);
        // Never intercept playback keys while typing in input widgets (F6)
        QWidget *focus = qApp->focusWidget();
        if (qobject_cast<QLineEdit *>(focus) || qobject_cast<QTextEdit *>(focus)
            || qobject_cast<QPlainTextEdit *>(focus)) {
            return QMainWindow::eventFilter(watched, event);
        }
        if (m_splash && m_splash->isVisible()) {
            return QMainWindow::eventFilter(watched, event);
        }

        if (ke->key() == Qt::Key_Space) {
            m_playback->togglePlayPause();
            return true;
        }
        if (ke->key() == Qt::Key_Left) {
            if (ke->modifiers() & Qt::ControlModifier) {
                m_playback->previous();
            } else {
                m_playback->seekRelative(-PlaybackController::kSeekStepMs);
            }
            return true;
        }
        if (ke->key() == Qt::Key_Right) {
            if (ke->modifiers() & Qt::ControlModifier) {
                m_playback->next(true);
            } else {
                m_playback->seekRelative(PlaybackController::kSeekStepMs);
            }
            return true;
        }
        if (ke->key() == Qt::Key_Escape && m_stage && m_stage->isOpen()) {
            m_stage->closeStage(false);
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::seedDemoDataForVerification()
{
    QVector<Track> demos;
    const QList<std::tuple<QString, QString, QString, int, QString>> rows = {
        {QStringLiteral("Merry Christmas Mr. Lawrence"), QStringLiteral("坂本龙一"), QStringLiteral("1996"), 282000, QStringLiteral("flac")},
        {QStringLiteral("杀死那个石家庄人"), QStringLiteral("万能青年旅店"), QStringLiteral("万能青年旅店"), 344000, QStringLiteral("flac")},
        {QStringLiteral("Summer"), QStringLiteral("久石让"), QStringLiteral("菊次郎的夏天 Original Soundtrack"), 386000, QStringLiteral("wav")},
        {QStringLiteral("旅行的意义"), QStringLiteral("陈绮贞"), QStringLiteral("华丽的冒险"), 244000, QStringLiteral("flac")},
        {QStringLiteral("First Love"), QStringLiteral("宇多田光"), QStringLiteral("First Love"), 257000, QStringLiteral("m4a")},
        {QStringLiteral("高级动物"), QStringLiteral("窦唯"), QStringLiteral("黑梦"), 278000, QStringLiteral("mp3")}
    };
    for (int i = 0; i < rows.size(); ++i) {
        Track t;
        t.filePath = QStringLiteral("C:/DemoMusic/%1.%2").arg(std::get<0>(rows[i]), std::get<4>(rows[i]));
        t.id = Track::makeLocalId(t.filePath);
        t.title = std::get<0>(rows[i]);
        t.artist = std::get<1>(rows[i]);
        t.album = std::get<2>(rows[i]);
        t.durationMs = std::get<3>(rows[i]);
        t.addedAt = 1000 + i;
        demos.append(t);
    }
    m_db->upsertTracksBatch(demos);
    m_library->loadFromDatabase();

    const QString plId = m_playlists->createPlaylist(QStringLiteral("深夜黑胶"), QStringLiteral("夜晚安静独处时听的无损专辑"), QStringLiteral("#18A89B"));
    m_playlists->createPlaylist(QStringLiteral("晨间原声"), QStringLiteral("开启清晰早晨的器乐旋律"), QStringLiteral("#F5C438"));
    m_playlists->createPlaylist(QStringLiteral("工作室白噪"), QStringLiteral("专注写代码时的柔和陪伴"), QStringLiteral("#FF5D5D"));
    m_playlists->addTrack(QLatin1String(Playlist::kFavoritesId), demos[0].id);
    m_playlists->addTrack(QLatin1String(Playlist::kFavoritesId), demos[3].id);
    m_playlists->addTracksBatch(plId, {demos[0].id, demos[2].id, demos[4].id});
    m_db->savePlayQueue({demos[0].id, demos[1].id, demos[2].id, demos[3].id}, 0);
    m_playback->restoreQueueFromDatabase();
}

void MainWindow::exportVerificationScreenshots(const QString &outDir)
{
    QDir().mkpath(outDir);
    if (m_toast) {
        m_toast->hide();
    }
    auto saveGrab = [&](const QString &name) {
        qApp->processEvents();
        grab().save(QDir(outDir).filePath(name));
    };

    // 1. BAE GPU-rendered intro animation keyframes: converging white lines & white line-art smiling face
    SplashIntroWidget intro(this);
    intro.setGeometry(rect());
    intro.show();
    intro.raise();
    intro.renderAtProgress(0.28);
    saveGrab(QStringLiteral("01_intro_lines.png"));
    intro.renderAtProgress(0.70);
    saveGrab(QStringLiteral("02_intro_smile.png"));
    intro.hide();

    if (m_mascot) {
        m_mascot->setVisible(true);
        m_mascot->setPlaying(true);
        repositionMascot();
    }

    // 2. Five art styles in F-Pattern Library Workspace
    const QVector<QPair<ArtStyle, QString>> styles = {
        {ArtStyle::Memphis, QStringLiteral("03_style_memphis.png")},
        {ArtStyle::SwissInternational, QStringLiteral("04_style_swiss.png")},
        {ArtStyle::BoldGeometric, QStringLiteral("05_style_geometric.png")},
        {ArtStyle::WabiSabi, QStringLiteral("06_style_wabisabi.png")},
        {ArtStyle::Watercolor, QStringLiteral("07_style_watercolor.png")}
    };
    m_topBar->setViewMode(LibraryViewMode::FList);
    m_libraryPage->setViewMode(LibraryViewMode::FList);
    for (const auto &sp : styles) {
        applyStyleWithRipple(sp.first, QPoint(width() / 2, 32), false);
        saveGrab(sp.second);
    }

    // 3. Z-Pattern Showcase view in Memphis style
    applyStyleWithRipple(ArtStyle::Memphis, QPoint(width() / 2, 32), false);
    m_topBar->setViewMode(LibraryViewMode::ZShowcase);
    m_libraryPage->setViewMode(LibraryViewMode::ZShowcase);
    saveGrab(QStringLiteral("08_z_showcase.png"));

    // 4. Playlist doubly linked list curation view
    const auto pls = m_playlists->allPlaylists();
    for (const Playlist &p : pls) {
        if (!p.isSystem) {
            m_activeNavKey = p.id;
            m_sidebar->setActiveKey(p.id);
            m_pages->setCurrentWidget(m_playlistPage);
            refreshActivePlaylistView();
            saveGrab(QStringLiteral("09_playlist_curate.png"));
            break;
        }
    }

    // 5. Z-Pattern Immersive Vinyl & Synchronized Lyrics Stage
    const QVector<LyricLine> sampleLyrics = {
        {0, QStringLiteral("风穿过冬夜的松林，带来远方的钟声")},
        {18000, QStringLiteral("雪落在沉默的琴键上，泛起微弱的光")},
        {38000, QStringLiteral("Merry Christmas, Mr. Lawrence")},
        {58000, QStringLiteral("在时间静止的瞬间，记忆缓缓苏醒")},
        {78000, QStringLiteral("所有未曾说出口的话，都化作琴声回荡")},
        {98000, QStringLiteral("直到黎明将长夜轻轻折叠")}
    };
    if (m_mascot) {
        m_mascot->hide();
    }
    m_stage->setGeometry(rect());
    m_stage->setLyrics(sampleLyrics, QStringLiteral("UTF-8"), 0, QString());
    m_stage->setPosition(42000, 282000);
    m_stage->setPlaying(true);
    m_stage->showQueueTab(false);
    m_stage->raise();
    m_stage->show();
    saveGrab(QStringLiteral("10_vinyl_stage_memphis.png"));

    applyStyleWithRipple(ArtStyle::Watercolor, QPoint(width() / 2, 32), false);
    saveGrab(QStringLiteral("11_vinyl_stage_watercolor.png"));
    m_stage->hide();
    if (m_mascot && m_mascotVisible) {
        m_mascot->show();
        repositionMascot();
    }
}
