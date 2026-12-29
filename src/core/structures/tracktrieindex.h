#pragma once

#include "core/models/track.h"

#include <QHash>
#include <QReadWriteLock>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <memory>
#include <unordered_map>

class TrackTrieIndex {
public:
    TrackTrieIndex();
    ~TrackTrieIndex() = default;

    void clear();
    void rebuild(const QVector<Track> &tracks);
    void insertTrack(const Track &track);
    void removeTrack(const QString &trackId);
    void updateTrack(const Track &track);

    QStringList searchIds(const QString &keyword) const;
    QVector<Track> search(const QString &keyword) const;
    int trackCount() const;
    int nodeCount() const;

private:
    struct TrieNode {
        std::unordered_map<ushort, std::unique_ptr<TrieNode>> children;
        QSet<QString> trackIds;
    };

    static QString normalize(const QString &text);
    static QStringList extractKeys(const Track &track);
    void insertKeyLocked(const QString &key, const QString &trackId);
    void removeKeyLocked(const QString &key, const QString &trackId);
    void collectSubtreeIdsLocked(const TrieNode *node, QSet<QString> &outIds) const;
    void insertTrackLocked(const Track &track);
    void removeTrackLocked(const QString &trackId);

    mutable QReadWriteLock m_lock;
    std::unique_ptr<TrieNode> m_root;
    QHash<QString, Track> m_tracks;
    QHash<QString, QStringList> m_trackKeys;
    int m_nodeCount = 1;
};
