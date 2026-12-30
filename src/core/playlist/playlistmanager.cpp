#include "core/playlist/playlistmanager.h"

#include <QDateTime>
#include <QSet>
#include <QUuid>

PlaylistManager::PlaylistManager(DatabaseManager *db, QObject *parent)
    : QObject(parent)
    , m_db(db)
{
}

QStringList PlaylistManager::toStringList(const DoublyLinkedList<QString> &list)
{
    QStringList out;
    out.reserve(list.size());
    for (auto *cur = list.head(); cur != nullptr; cur = cur->next) {
        out.append(cur->value);
    }
    return out;
}

void PlaylistManager::loadFromDatabase()
{
    m_order.clear();
    m_states.clear();

    if (m_db) {
        const QVector<Playlist> loaded = m_db->loadAllPlaylists();
        for (const Playlist &p : loaded) {
            PlaylistState st;
            st.meta = p;
            st.meta.trackIds.clear();
            for (const QString &tid : p.trackIds) {
                if (!tid.isEmpty() && !st.nodeByTrackId.contains(tid)) {
                    auto *n = st.list.pushBack(tid);
                    st.nodeByTrackId.insert(tid, n);
                }
            }
            st.meta.trackIds = toStringList(st.list);
            m_order.append(p.id);
            m_states.insert(p.id, std::move(st));
        }
    }

    ensureSystemPlaylists();
    emit playlistsChanged();
}

void PlaylistManager::ensureSystemPlaylists()
{
    const QString favId = QLatin1String(Playlist::kFavoritesId);
    const QString recId = QLatin1String(Playlist::kRecentId);

    auto ensureOne = [this](const QString &id, const QString &name, const QString &desc,
                            const QString &accent, qint64 createdAt, int insertPos) {
        if (m_states.contains(id)) {
            PlaylistState &st = m_states[id];
            st.meta.isSystem = true;
            m_order.removeAll(id);
            m_order.insert(qBound(0, insertPos, m_order.size()), id);
            return;
        }
        Playlist p;
        p.id = id;
        p.name = name;
        p.description = desc;
        p.accentColorHex = accent;
        p.isSystem = true;
        p.createdAt = createdAt;
        if (m_db) {
            m_db->upsertPlaylist(p);
        }
        PlaylistState st;
        st.meta = p;
        m_states.insert(id, std::move(st));
        m_order.insert(qBound(0, insertPos, m_order.size()), id);
    };

    ensureOne(favId, QStringLiteral("我喜欢的音乐"), QStringLiteral("系统内置红心收藏歌单"),
              QStringLiteral("#FA2D48"), 1, 0);
    ensureOne(recId, QStringLiteral("最近播放"), QStringLiteral("自动记录最近播放的 50 首曲目"),
              QStringLiteral("#D97706"), 2, 1);
}

QVector<Playlist> PlaylistManager::allPlaylists() const
{
    QVector<Playlist> out;
    out.reserve(m_order.size());
    for (const QString &id : m_order) {
        auto it = m_states.constFind(id);
        if (it != m_states.constEnd()) {
            Playlist p = it.value().meta;
            p.trackIds = toStringList(it.value().list);
            out.append(p);
        }
    }
    return out;
}

bool PlaylistManager::findPlaylist(const QString &playlistId, Playlist &outPlaylist) const
{
    auto it = m_states.constFind(playlistId);
    if (it == m_states.constEnd()) {
        return false;
    }
    outPlaylist = it.value().meta;
    outPlaylist.trackIds = toStringList(it.value().list);
    return true;
}

bool PlaylistManager::isFavorite(const QString &trackId) const
{
    return containsTrack(QLatin1String(Playlist::kFavoritesId), trackId);
}

bool PlaylistManager::containsTrack(const QString &playlistId, const QString &trackId) const
{
    auto it = m_states.constFind(playlistId);
    if (it == m_states.constEnd()) {
        return false;
    }
    return it.value().nodeByTrackId.contains(trackId);
}

void PlaylistManager::persistOrder(PlaylistState &st)
{
    st.meta.trackIds = toStringList(st.list);
    if (m_db) {
        m_db->savePlaylistTracksOrder(st.meta.id, st.meta.trackIds);
    }
}

QString PlaylistManager::createPlaylist(const QString &name, const QString &description, const QString &accentColorHex)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        emit statusMessage(QStringLiteral("E4101：歌单名称不能为空"), true);
        return {};
    }
    Playlist p;
    p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    p.name = trimmed.left(128);
    p.description = description.trimmed();
    p.accentColorHex = accentColorHex.isEmpty() ? QStringLiteral("#18A89B") : accentColorHex;
    p.isSystem = false;
    p.createdAt = QDateTime::currentMSecsSinceEpoch();

    if (m_db && !m_db->upsertPlaylist(p)) {
        emit statusMessage(m_db->lastError(), true);
        return {};
    }
    PlaylistState st;
    st.meta = p;
    m_states.insert(p.id, std::move(st));
    m_order.append(p.id);
    emit playlistsChanged();
    emit statusMessage(QStringLiteral("已创建歌单「%1」").arg(p.name), false);
    return p.id;
}

bool PlaylistManager::updatePlaylist(const QString &playlistId,
                                     const QString &name,
                                     const QString &description,
                                     const QString &accentColorHex)
{
    const QString pid = playlistId;
    auto it = m_states.find(pid);
    if (it == m_states.end()) {
        emit statusMessage(QStringLiteral("E4202：目标歌单不存在"), true);
        return false;
    }
    if (it.value().meta.isSystem) {
        emit statusMessage(QStringLiteral("E4102：系统内置歌单不支持删除或重命名"), true);
        return false;
    }
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        emit statusMessage(QStringLiteral("E4101：歌单名称不能为空"), true);
        return false;
    }
    it.value().meta.name = trimmed.left(128);
    it.value().meta.description = description.trimmed();
    if (!accentColorHex.isEmpty()) {
        it.value().meta.accentColorHex = accentColorHex;
    }
    if (m_db) {
        m_db->upsertPlaylist(it.value().meta);
    }
    emit playlistsChanged();
    emit playlistContentChanged(pid);
    return true;
}

bool PlaylistManager::deletePlaylist(const QString &playlistId)
{
    const QString pid = playlistId;
    auto it = m_states.find(pid);
    if (it == m_states.end()) {
        emit statusMessage(QStringLiteral("E4202：目标歌单不存在"), true);
        return false;
    }
    if (it.value().meta.isSystem) {
        emit statusMessage(QStringLiteral("E4102：系统内置歌单不支持删除或重命名"), true);
        return false;
    }
    if (m_db && !m_db->deletePlaylist(pid)) {
        emit statusMessage(m_db->lastError(), true);
        return false;
    }
    m_states.erase(it);
    m_order.removeAll(pid);
    emit playlistsChanged();
    emit statusMessage(QStringLiteral("已删除自定义歌单"), false);
    return true;
}

bool PlaylistManager::addTrack(const QString &playlistId, const QString &trackId)
{
    const QString pid = playlistId;
    const QString tid = trackId;
    auto it = m_states.find(pid);
    if (it == m_states.end()) {
        emit statusMessage(QStringLiteral("E4202：目标歌单不存在"), true);
        return false;
    }
    if (it.value().nodeByTrackId.contains(tid)) {
        emit statusMessage(QStringLiteral("E4201：曲目已存在于该歌单"), false);
        return false;
    }
    auto *node = it.value().list.pushBack(tid);
    it.value().nodeByTrackId.insert(tid, node);
    persistOrder(it.value());
    emit playlistContentChanged(pid);
    emit playlistsChanged();
    return true;
}

int PlaylistManager::addTracksBatch(const QString &playlistId, const QStringList &trackIds)
{
    const QString pid = playlistId;
    auto it = m_states.find(pid);
    if (it == m_states.end()) {
        return 0;
    }
    int added = 0;
    for (const QString &tid : trackIds) {
        if (tid.isEmpty() || it.value().nodeByTrackId.contains(tid)) {
            continue;
        }
        auto *node = it.value().list.pushBack(tid);
        it.value().nodeByTrackId.insert(tid, node);
        ++added;
    }
    if (added > 0) {
        persistOrder(it.value());
        emit playlistContentChanged(pid);
        emit playlistsChanged();
    }
    return added;
}

bool PlaylistManager::removeTrack(const QString &playlistId, const QString &trackId)
{
    const QString pid = playlistId;
    const QString tid = trackId;
    auto it = m_states.find(pid);
    if (it == m_states.end()) {
        return false;
    }
    auto nodeIt = it.value().nodeByTrackId.find(tid);
    if (nodeIt == it.value().nodeByTrackId.end()) {
        return false;
    }
    it.value().list.removeNode(nodeIt.value());
    it.value().nodeByTrackId.erase(nodeIt);
    persistOrder(it.value());
    emit playlistContentChanged(pid);
    emit playlistsChanged();
    return true;
}

bool PlaylistManager::moveTrack(const QString &playlistId, int fromIndex, int toIndex)
{
    const QString pid = playlistId;
    auto it = m_states.find(pid);
    if (it == m_states.end()) {
        return false;
    }
    if (!it.value().list.moveIndex(fromIndex, toIndex)) {
        return false;
    }
    persistOrder(it.value());
    emit playlistContentChanged(pid);
    return true;
}

bool PlaylistManager::toggleFavorite(const QString &trackId)
{
    const QString favId = QLatin1String(Playlist::kFavoritesId);
    if (containsTrack(favId, trackId)) {
        removeTrack(favId, trackId);
        return false;
    }
    addTrack(favId, trackId);
    return true;
}

void PlaylistManager::recordRecentPlay(const QString &trackId)
{
    const QString tid = trackId;
    const QString recId = QLatin1String(Playlist::kRecentId);
    auto it = m_states.find(recId);
    if (it == m_states.end() || tid.isEmpty()) {
        return;
    }
    auto existingIt = it.value().nodeByTrackId.find(tid);
    if (existingIt != it.value().nodeByTrackId.end()) {
        auto *node = existingIt.value();
        if (node != it.value().list.head()) {
            it.value().list.moveNodeBefore(node, it.value().list.head());
        }
    } else {
        auto *node = it.value().list.pushFront(tid);
        it.value().nodeByTrackId.insert(tid, node);
    }

    while (it.value().list.size() > Playlist::kMaxRecentTracks) {
        auto *tail = it.value().list.tail();
        if (!tail) {
            break;
        }
        const QString dropped = tail->value;
        it.value().list.removeNode(tail);
        it.value().nodeByTrackId.remove(dropped);
    }
    persistOrder(it.value());
    emit playlistContentChanged(recId);
    emit playlistsChanged();
}

void PlaylistManager::pruneMissingTrackIds(const QStringList &validTrackIds)
{
    QSet<QString> valid(validTrackIds.begin(), validTrackIds.end());
    bool anyChanged = false;
    for (auto it = m_states.begin(); it != m_states.end(); ++it) {
        QStringList toRemove;
        for (auto *n = it.value().list.head(); n != nullptr; n = n->next) {
            if (!valid.contains(n->value)) {
                toRemove.append(n->value);
            }
        }
        if (!toRemove.isEmpty()) {
            for (const QString &tid : toRemove) {
                auto nit = it.value().nodeByTrackId.find(tid);
                if (nit != it.value().nodeByTrackId.end()) {
                    it.value().list.removeNode(nit.value());
                    it.value().nodeByTrackId.erase(nit);
                }
            }
            persistOrder(it.value());
            anyChanged = true;
            emit playlistContentChanged(it.key());
        }
    }
    if (anyChanged) {
        emit playlistsChanged();
    }
}
