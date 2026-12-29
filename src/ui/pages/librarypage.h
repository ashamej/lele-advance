#pragma once

#include "core/metadata/covercache.h"
#include "core/models/playlist.h"
#include "core/models/track.h"
#include "ui/widgets/topbarwidget.h"

#include <QFrame>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVector>
#include <QWidget>

class LibraryPage : public QWidget {
    Q_OBJECT
public:
    explicit LibraryPage(CoverCache *coverCache, QWidget *parent = nullptr);

    void setTracks(const QVector<Track> &tracks,
                   const QSet<QString> &favoriteIds,
                   const QVector<Playlist> &customPlaylists,
                   const QString &currentTrackId,
                   const QString &activeKeyword);
    void setViewMode(LibraryViewMode mode);
    void setScanProgress(bool active, int current, int total, const QString &fileName = QString());

signals:
    void playAllRequested();
    void playTrackRequested(const QVector<Track> &context, int index);
    void enqueueNextRequested(const Track &track);
    void toggleFavoriteRequested(const QString &trackId);
    void addToPlaylistRequested(const QString &playlistId, const QString &trackId);
    void removeTrackRequested(const QString &trackId);
    void rescanRequested();
    void cleanMissingRequested();
    void importFolderRequested();

private:
    void rebuildHero();
    void rebuildTable();
    void rebuildGrid();
    void rebuildZShowcase();
    void showAddToPlaylistMenu(const QString &trackId, const QPoint &globalPos);
    QPixmap coverFor(const Track &t, int size) const;

    CoverCache *m_coverCache = nullptr;
    QVector<Track> m_tracks;
    QSet<QString> m_favorites;
    QVector<Playlist> m_customPlaylists;
    QString m_currentTrackId;
    QString m_activeKeyword;
    LibraryViewMode m_viewMode = LibraryViewMode::FList;

    QLabel *m_heroCover = nullptr;
    QLabel *m_heroTitle = nullptr;
    QLabel *m_heroMeta = nullptr;
    QLabel *m_missingBadge = nullptr;
    QPushButton *m_cleanMissingBtn = nullptr;
    QWidget *m_scanBarWrap = nullptr;
    QProgressBar *m_scanBar = nullptr;
    QLabel *m_scanLbl = nullptr;

    QStackedWidget *m_stack = nullptr;
    QTableWidget *m_table = nullptr;
    QScrollArea *m_gridScroll = nullptr;
    QWidget *m_gridContainer = nullptr;
    QScrollArea *m_zScroll = nullptr;
    QWidget *m_zContainer = nullptr;
};
