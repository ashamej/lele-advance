#pragma once

#include "core/metadata/covercache.h"
#include "core/metadata/locallibrarymanager.h"
#include "core/playback/playbackcontroller.h"
#include "core/playlist/playlistmanager.h"
#include "core/storage/databasemanager.h"
#include "ui/pages/librarypage.h"
#include "ui/pages/nowplayingoverlay.h"
#include "ui/pages/playlistpage.h"
#include "ui/theme/rippleoverlay.h"
#include "ui/theme/thememanager.h"
#include "ui/widgets/baemotionsprite.h"
#include "ui/widgets/mascotcompanionwidget.h"
#include "ui/widgets/playerdockwidget.h"
#include "ui/widgets/sidebarwidget.h"
#include "ui/widgets/splashintrowidget.h"
#include "ui/widgets/toastbanner.h"
#include "ui/widgets/topbarwidget.h"

#include <QMainWindow>
#include <QStackedWidget>

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(bool skipIntro = false, const QString &verifyOutDir = QString(), QWidget *parent = nullptr);
    ~MainWindow() override;

    void exportVerificationScreenshots(const QString &outDir);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void setupUi();
    void bindSignals();
    void applyStyleWithRipple(ArtStyle style, const QPoint &globalOrigin, bool animate = true);
    void refreshLibraryView();
    void refreshActivePlaylistView();
    void refreshTrackIndicators();
    void onImportFolder();
    void onImportFiles();
    void onCreatePlaylist();
    void onEditPlaylist(const Playlist &pl);
    void onImportExternalLyric();
    void onOpenDbSettings();
    void onOpenDiagnostics();
    void onToggleMascot();
    void repositionMascot();
    QString buildRuntimeSnapshot() const;
    void showToast(const QString &msg, bool isError = false);
    void seedDemoDataForVerification();

    DatabaseManager *m_db = nullptr;
    CoverCache *m_coverCache = nullptr;
    LocalLibraryManager *m_library = nullptr;
    PlaylistManager *m_playlists = nullptr;
    PlaybackController *m_playback = nullptr;

    TopBarWidget *m_topBar = nullptr;
    SidebarWidget *m_sidebar = nullptr;
    QStackedWidget *m_pages = nullptr;
    LibraryPage *m_libraryPage = nullptr;
    PlaylistPage *m_playlistPage = nullptr;
    PlayerDockWidget *m_dock = nullptr;
    NowPlayingOverlay *m_stage = nullptr;
    RippleTransitionOverlay *m_ripple = nullptr;
    SparkBurstOverlay *m_sparkOverlay = nullptr;
    MascotCompanionWidget *m_mascot = nullptr;
    SplashIntroWidget *m_splash = nullptr;
    ToastBanner *m_toast = nullptr;
    bool m_mascotVisible = true;

    QString m_activeNavKey = QStringLiteral("library");
    QString m_activeKeyword;
    QString m_verifyOutDir;
};
