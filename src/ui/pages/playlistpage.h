#pragma once

#include "core/metadata/covercache.h"
#include "core/models/playlist.h"
#include "core/models/track.h"

#include <QLabel>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QVector>
#include <QWidget>

class PlaylistPage : public QWidget {
    Q_OBJECT
public:
    explicit PlaylistPage(CoverCache *coverCache, QWidget *parent = nullptr);

    void setPlaylistData(const Playlist &playlist,
                         const QVector<Track> &tracks,
                         const QSet<QString> &favoriteIds,
                         const QString &currentTrackId);
    QString currentPlaylistId() const { return m_playlist.id; }

signals:
    void playAllRequested(const QVector<Track> &tracks);
    void playTrackRequested(const QVector<Track> &tracks, int index);
    void enqueueNextRequested(const Track &track);
    void toggleFavoriteRequested(const QString &trackId);
    void removeFromPlaylistRequested(const QString &playlistId, const QString &trackId);
    void moveTrackRequested(const QString &playlistId, int fromIndex, int toIndex);
    void editPlaylistRequested(const Playlist &playlist);
    void deletePlaylistRequested(const QString &playlistId);

private:
    void rebuildTable();

    CoverCache *m_coverCache = nullptr;
    Playlist m_playlist;
    QVector<Track> m_tracks;
    QSet<QString> m_favorites;
    QString m_currentTrackId;

    QLabel *m_accentDot = nullptr;
    QLabel *m_titleLbl = nullptr;
    QLabel *m_descLbl = nullptr;
    QLabel *m_metaLbl = nullptr;
    QPushButton *m_editBtn = nullptr;
    QPushButton *m_deleteBtn = nullptr;
    QTableWidget *m_table = nullptr;
};
