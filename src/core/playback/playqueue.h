#pragma once

#include "core/models/track.h"
#include "core/structures/doublylinkedlist.h"

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

enum class PlayMode {
    Sequential = 0,
    LoopAll = 1,
    RepeatOne = 2,
    Shuffle = 3
};

class PlayQueue {
public:
    using ListType = DoublyLinkedList<Track>;
    using Node = ListType::Node;

    PlayQueue() = default;

    void setTracks(const QVector<Track> &tracks, int startIndex = 0);
    int playSingle(const Track &track);
    int enqueueNext(const Track &track);
    int append(const Track &track);
    bool removeAt(int index, bool &outCurrentChanged);
    bool moveItem(int fromIndex, int toIndex);
    void clear();

    bool setCurrentIndex(int index);
    bool moveNext(PlayMode mode, bool userInitiated = false);
    bool movePrevious(PlayMode mode);

    bool isEmpty() const { return m_list.isEmpty(); }
    int size() const { return m_list.size(); }
    int currentIndex() const { return m_current ? m_list.indexOf(m_current) : -1; }
    bool hasCurrent() const { return m_current != nullptr; }
    Track currentTrack() const { return m_current ? m_current->value : Track{}; }
    QVector<Track> toVector() const { return m_list.toVector(); }
    QStringList trackIds() const;
    bool verifyInvariants() const { return m_list.verifyInvariants(); }

private:
    void rebuildIndexMap();
    void updateTrackData(const QString &trackId, const Track &track);

    ListType m_list;
    Node *m_current = nullptr;
    QHash<QString, Node *> m_nodeById;
};
