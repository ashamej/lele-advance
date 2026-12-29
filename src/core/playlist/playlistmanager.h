#pragma once

#include "core/models/playlist.h"
#include "core/storage/databasemanager.h"
#include "core/structures/doublylinkedlist.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class PlaylistManager : public QObject {
    Q_OBJECT
public:
    explicit PlaylistManager(DatabaseManager *db, QObject *parent = nullptr);

    void loadFromDatabase();
    void ensureSystemPlaylists();

    QVector<Playlist> allPlaylists() const;
    bool findPlaylist(const QString &playlistId, Playlist &outPlaylist) const;
    bool isFavorite(const QString &trackId) const;
    bool containsTrack(const QString &playlistId, const QString &trackId) const;

    QString createPlaylist(const QString &name,
                           const QString &description = QString(),
                           const QString &accentColorHex = QStringLiteral("#18A89B"));
    bool updatePlaylist(const QString &playlistId,
                        const QString &name,
                        const QString &description,
                        const QString &accentColorHex);
    bool deletePlaylist(const QString &playlistId);

    bool addTrack(const QString &playlistId, const QString &trackId);
    int addTracksBatch(const QString &playlistId, const QStringList &trackIds);
    bool removeTrack(const QString &playlistId, const QString &trackId);
    bool moveTrack(const QString &playlistId, int fromIndex, int toIndex);
    bool toggleFavorite(const QString &trackId);
    void recordRecentPlay(const QString &trackId);
    void pruneMissingTrackIds(const QStringList &validTrackIds);

signals:
    void playlistsChanged();
    void playlistContentChanged(const QString &playlistId);
    void statusMessage(const QString &message, bool isError);

private:
    struct PlaylistState {
        Playlist meta;
        DoublyLinkedList<QString> list;
        QHash<QString, DoublyLinkedList<QString>::Node *> nodeByTrackId;
    };

    void persistOrder(PlaylistState &st);
    static QStringList toStringList(const DoublyLinkedList<QString> &list);

    DatabaseManager *m_db = nullptr;
    QVector<QString> m_order;
    QHash<QString, PlaylistState> m_states;
};
