#pragma once

#include "core/models/playlist.h"
#include "core/models/track.h"

#include <QString>
#include <QStringList>
#include <QVector>

class ITrackRepository {
public:
    virtual ~ITrackRepository() = default;
    virtual bool upsertTrack(const Track &track) = 0;
    virtual bool upsertTracksBatch(const QVector<Track> &tracks) = 0;
    virtual bool removeTrack(const QString &trackId) = 0;
    virtual bool clearTracks() = 0;
    virtual QVector<Track> loadAllTracks() const = 0;
};

class IPlaylistRepository {
public:
    virtual ~IPlaylistRepository() = default;
    virtual bool upsertPlaylist(const Playlist &playlist) = 0;
    virtual bool deletePlaylist(const QString &playlistId) = 0;
    virtual bool savePlaylistTracksOrder(const QString &playlistId, const QStringList &trackIds) = 0;
    virtual QVector<Playlist> loadAllPlaylists() const = 0;
};

class IPlayQueueRepository {
public:
    virtual ~IPlayQueueRepository() = default;
    virtual bool savePlayQueue(const QStringList &trackIds, int currentIndex) = 0;
    virtual QStringList loadPlayQueue(int &outCurrentIndex) const = 0;
};
