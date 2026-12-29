#include "core/structures/tracktrieindex.h"

#include <QReadLocker>
#include <QRegularExpression>
#include <QWriteLocker>

TrackTrieIndex::TrackTrieIndex()
    : m_root(std::make_unique<TrieNode>())
{
}

QString TrackTrieIndex::normalize(const QString &text)
{
    return text.trimmed().toLower();
}

QStringList TrackTrieIndex::extractKeys(const Track &track)
{
    QSet<QString> unique;
    auto addField = [&unique](const QString &raw) {
        const QString norm = normalize(raw);
        if (norm.isEmpty()) {
            return;
        }
        unique.insert(norm);
        static const QRegularExpression sep(QStringLiteral(R"([\s\-_·/\\,\.\(\)\[\]（）【】]+)"));
        const QStringList tokens = norm.split(sep, Qt::SkipEmptyParts);
        for (const QString &tok : tokens) {
            if (!tok.isEmpty()) {
                unique.insert(tok);
            }
        }
    };
    addField(track.displayTitle());
    addField(track.displayArtist());
    addField(track.displayAlbum());
    return unique.values();
}

void TrackTrieIndex::clear()
{
    QWriteLocker locker(&m_lock);
    m_root = std::make_unique<TrieNode>();
    m_tracks.clear();
    m_trackKeys.clear();
    m_nodeCount = 1;
}

void TrackTrieIndex::rebuild(const QVector<Track> &tracks)
{
    QWriteLocker locker(&m_lock);
    m_root = std::make_unique<TrieNode>();
    m_tracks.clear();
    m_trackKeys.clear();
    m_nodeCount = 1;
    for (const Track &t : tracks) {
        insertTrackLocked(t);
    }
}

void TrackTrieIndex::insertTrack(const Track &track)
{
    if (track.id.isEmpty()) {
        return;
    }
    QWriteLocker locker(&m_lock);
    if (m_tracks.contains(track.id)) {
        removeTrackLocked(track.id);
    }
    insertTrackLocked(track);
}

void TrackTrieIndex::removeTrack(const QString &trackId)
{
    QWriteLocker locker(&m_lock);
    removeTrackLocked(trackId);
}

void TrackTrieIndex::updateTrack(const Track &track)
{
    insertTrack(track);
}

void TrackTrieIndex::insertTrackLocked(const Track &track)
{
    const QStringList keys = extractKeys(track);
    m_tracks.insert(track.id, track);
    m_trackKeys.insert(track.id, keys);
    for (const QString &key : keys) {
        insertKeyLocked(key, track.id);
    }
}

void TrackTrieIndex::removeTrackLocked(const QString &trackId)
{
    const auto it = m_trackKeys.find(trackId);
    if (it == m_trackKeys.end()) {
        return;
    }
    for (const QString &key : it.value()) {
        removeKeyLocked(key, trackId);
    }
    m_trackKeys.erase(it);
    m_tracks.remove(trackId);
}

void TrackTrieIndex::insertKeyLocked(const QString &key, const QString &trackId)
{
    TrieNode *cur = m_root.get();
    for (QChar ch : key) {
        auto &childPtr = cur->children[ch.unicode()];
        if (!childPtr) {
            childPtr = std::make_unique<TrieNode>();
            ++m_nodeCount;
        }
        cur = childPtr.get();
    }
    cur->trackIds.insert(trackId);
}

void TrackTrieIndex::removeKeyLocked(const QString &key, const QString &trackId)
{
    QVector<QPair<TrieNode *, ushort>> path;
    TrieNode *cur = m_root.get();
    path.reserve(key.size());
    for (QChar ch : key) {
        const ushort code = ch.unicode();
        auto it = cur->children.find(code);
        if (it == cur->children.end() || !it->second) {
            return;
        }
        path.append(qMakePair(cur, code));
        cur = it->second.get();
    }
    cur->trackIds.remove(trackId);

    for (int i = path.size() - 1; i >= 0; --i) {
        TrieNode *parent = path[i].first;
        const ushort code = path[i].second;
        auto it = parent->children.find(code);
        if (it == parent->children.end()) {
            break;
        }
        TrieNode *node = it->second.get();
        if (node->trackIds.isEmpty() && node->children.empty()) {
            parent->children.erase(it);
            --m_nodeCount;
        } else {
            break;
        }
    }
}

void TrackTrieIndex::collectSubtreeIdsLocked(const TrieNode *node, QSet<QString> &outIds) const
{
    if (!node) {
        return;
    }
    for (const QString &id : node->trackIds) {
        outIds.insert(id);
    }
    for (const auto &kv : node->children) {
        if (kv.second) {
            collectSubtreeIdsLocked(kv.second.get(), outIds);
        }
    }
}

QStringList TrackTrieIndex::searchIds(const QString &keyword) const
{
    QReadLocker locker(&m_lock);
    const QString norm = normalize(keyword);
    if (norm.isEmpty()) {
        return m_tracks.keys();
    }

    // Primary O(L) Trie prefix lookup
    const TrieNode *cur = m_root.get();
    bool prefixFound = true;
    for (QChar ch : norm) {
        auto it = cur->children.find(ch.unicode());
        if (it == cur->children.end() || !it->second) {
            prefixFound = false;
            break;
        }
        cur = it->second.get();
    }

    QSet<QString> resultSet;
    if (prefixFound) {
        collectSubtreeIdsLocked(cur, resultSet);
    }

    // Fallback substring match when prefix yields zero results and query length >= 2
    if (resultSet.isEmpty() && norm.size() >= 2) {
        for (auto it = m_tracks.constBegin(); it != m_tracks.constEnd(); ++it) {
            const Track &t = it.value();
            if (normalize(t.displayTitle()).contains(norm)
                || normalize(t.displayArtist()).contains(norm)
                || normalize(t.displayAlbum()).contains(norm)) {
                resultSet.insert(t.id);
            }
        }
    }

    return resultSet.values();
}

QVector<Track> TrackTrieIndex::search(const QString &keyword) const
{
    QReadLocker locker(&m_lock);
    const QString norm = normalize(keyword);
    if (norm.isEmpty()) {
        return m_tracks.values().toVector();
    }

    const TrieNode *cur = m_root.get();
    bool prefixFound = true;
    for (QChar ch : norm) {
        auto it = cur->children.find(ch.unicode());
        if (it == cur->children.end() || !it->second) {
            prefixFound = false;
            break;
        }
        cur = it->second.get();
    }

    QSet<QString> resultSet;
    if (prefixFound) {
        collectSubtreeIdsLocked(cur, resultSet);
    }

    if (resultSet.isEmpty() && norm.size() >= 2) {
        for (auto it = m_tracks.constBegin(); it != m_tracks.constEnd(); ++it) {
            const Track &t = it.value();
            if (normalize(t.displayTitle()).contains(norm)
                || normalize(t.displayArtist()).contains(norm)
                || normalize(t.displayAlbum()).contains(norm)) {
                resultSet.insert(t.id);
            }
        }
    }

    QVector<Track> results;
    results.reserve(resultSet.size());
    for (const QString &id : resultSet) {
        auto it = m_tracks.constFind(id);
        if (it != m_tracks.constEnd()) {
            results.append(it.value());
        }
    }
    return results;
}

int TrackTrieIndex::trackCount() const
{
    QReadLocker locker(&m_lock);
    return m_tracks.size();
}

int TrackTrieIndex::nodeCount() const
{
    QReadLocker locker(&m_lock);
    return m_nodeCount;
}
