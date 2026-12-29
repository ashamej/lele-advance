#include "core/playback/playqueue.h"

#include <QRandomGenerator>

void PlayQueue::setTracks(const QVector<Track> &tracks, int startIndex)
{
    m_list.clear();
    m_nodeById.clear();
    m_current = nullptr;

    for (const Track &t : tracks) {
        if (!t.isValid() || m_nodeById.contains(t.id)) {
            continue;
        }
        Node *n = m_list.pushBack(t);
        m_nodeById.insert(t.id, n);
    }

    if (!m_list.isEmpty()) {
        const int clamped = qBound(0, startIndex, m_list.size() - 1);
        m_current = m_list.nodeAt(clamped);
    }
}

int PlayQueue::playSingle(const Track &track)
{
    if (!track.isValid()) {
        return -1;
    }
    auto it = m_nodeById.find(track.id);
    if (it != m_nodeById.end()) {
        m_current = it.value();
        m_current->value = track;
        return m_list.indexOf(m_current);
    }
    Node *n = m_list.pushBack(track);
    m_nodeById.insert(track.id, n);
    m_current = n;
    return m_list.size() - 1;
}

int PlayQueue::enqueueNext(const Track &track)
{
    if (!track.isValid()) {
        return -1;
    }
    auto it = m_nodeById.find(track.id);
    if (it != m_nodeById.end()) {
        Node *existing = it.value();
        existing->value = track;
        if (!m_current || existing == m_current) {
            return m_list.indexOf(existing);
        }
        m_list.moveNodeAfter(existing, m_current);
        return m_list.indexOf(existing);
    }

    if (!m_current) {
        Node *n = m_list.pushBack(track);
        m_nodeById.insert(track.id, n);
        m_current = n;
        return 0;
    }
    Node *n = m_list.insertAfter(m_current, track);
    m_nodeById.insert(track.id, n);
    return m_list.indexOf(n);
}

int PlayQueue::append(const Track &track)
{
    if (!track.isValid()) {
        return -1;
    }
    if (m_nodeById.contains(track.id)) {
        return m_list.indexOf(m_nodeById.value(track.id));
    }
    Node *n = m_list.pushBack(track);
    m_nodeById.insert(track.id, n);
    if (!m_current) {
        m_current = n;
    }
    return m_list.size() - 1;
}

bool PlayQueue::removeAt(int index, bool &outCurrentChanged)
{
    outCurrentChanged = false;
    Node *target = m_list.nodeAt(index);
    if (!target) {
        return false;
    }
    const QString removedId = target->value.id;
    if (target == m_current) {
        outCurrentChanged = true;
        Node *fallback = target->next ? target->next : target->prev;
        m_list.removeNode(target);
        m_nodeById.remove(removedId);
        m_current = fallback;
    } else {
        // Removing non-current node preserves current pointer and playback uninterrupted (O(1))
        m_list.removeNode(target);
        m_nodeById.remove(removedId);
    }
    return true;
}

bool PlayQueue::moveItem(int fromIndex, int toIndex)
{
    return m_list.moveIndex(fromIndex, toIndex);
}

void PlayQueue::clear()
{
    m_list.clear();
    m_nodeById.clear();
    m_current = nullptr;
}

bool PlayQueue::setCurrentIndex(int index)
{
    Node *n = m_list.nodeAt(index);
    if (!n) {
        return false;
    }
    m_current = n;
    return true;
}

bool PlayQueue::moveNext(PlayMode mode, bool userInitiated)
{
    if (m_list.isEmpty()) {
        m_current = nullptr;
        return false;
    }
    if (!m_current) {
        m_current = m_list.head();
        return true;
    }
    if (mode == PlayMode::RepeatOne && !userInitiated) {
        return true;
    }
    if (mode == PlayMode::Shuffle) {
        if (m_list.size() == 1) {
            return true;
        }
        const int curIdx = m_list.indexOf(m_current);
        int nextIdx = curIdx;
        while (nextIdx == curIdx) {
            nextIdx = QRandomGenerator::global()->bounded(m_list.size());
        }
        m_current = m_list.nodeAt(nextIdx);
        return true;
    }
    if (m_current->next) {
        m_current = m_current->next;
        return true;
    }
    if (mode == PlayMode::LoopAll || (mode == PlayMode::RepeatOne && userInitiated)) {
        m_current = m_list.head();
        return true;
    }
    // Sequential reached tail
    return false;
}

bool PlayQueue::movePrevious(PlayMode mode)
{
    if (m_list.isEmpty()) {
        m_current = nullptr;
        return false;
    }
    if (!m_current) {
        m_current = m_list.head();
        return true;
    }
    if (mode == PlayMode::Shuffle && m_list.size() > 1) {
        const int curIdx = m_list.indexOf(m_current);
        int prevIdx = curIdx;
        while (prevIdx == curIdx) {
            prevIdx = QRandomGenerator::global()->bounded(m_list.size());
        }
        m_current = m_list.nodeAt(prevIdx);
        return true;
    }
    if (m_current->prev) {
        m_current = m_current->prev;
        return true;
    }
    if (mode == PlayMode::LoopAll || mode == PlayMode::RepeatOne) {
        m_current = m_list.tail();
        return true;
    }
    return false;
}

QStringList PlayQueue::trackIds() const
{
    QStringList ids;
    ids.reserve(m_list.size());
    for (Node *cur = m_list.head(); cur != nullptr; cur = cur->next) {
        ids.append(cur->value.id);
    }
    return ids;
}

void PlayQueue::rebuildIndexMap()
{
    m_nodeById.clear();
    for (Node *cur = m_list.head(); cur != nullptr; cur = cur->next) {
        m_nodeById.insert(cur->value.id, cur);
    }
}

void PlayQueue::updateTrackData(const QString &trackId, const Track &track)
{
    if (auto it = m_nodeById.find(trackId); it != m_nodeById.end()) {
        it.value()->value = track;
    }
}
