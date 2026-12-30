#include "ui/pages/playlistpage.h"
#include "ui/theme/thememanager.h"

#include <QDragMoveEvent>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QMetaObject>
#include <QVBoxLayout>
#include <functional>

namespace {

class ReorderableTrackTable : public QTableWidget {
public:
    std::function<void(int, int)> onRowDropped;

    explicit ReorderableTrackTable(QWidget *parent = nullptr)
        : QTableWidget(parent)
    {
        setDragEnabled(true);
        setAcceptDrops(true);
        setDropIndicatorShown(true);
        setDragDropMode(QAbstractItemView::InternalMove);
        setDefaultDropAction(Qt::MoveAction);
    }

protected:
    void dropEvent(QDropEvent *event) override
    {
        const int fromRow = currentRow();
        const QModelIndex idx = indexAt(event->position().toPoint());
        const int toRow = idx.isValid() ? idx.row() : (rowCount() - 1);
        event->accept();
        if (onRowDropped && fromRow >= 0 && toRow >= 0 && fromRow != toRow) {
            onRowDropped(fromRow, toRow);
        }
    }
};

} // namespace

PlaylistPage::PlaylistPage(CoverCache *coverCache, QWidget *parent)
    : QWidget(parent)
    , m_coverCache(coverCache)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 18, 24, 10);
    root->setSpacing(12);

    auto *hero = new QFrame(this);
    hero->setObjectName(QStringLiteral("HeroCard"));
    auto *hl = new QHBoxLayout(hero);
    hl->setContentsMargins(18, 16, 18, 16);
    hl->setSpacing(16);

    m_accentDot = new QLabel(hero);
    m_accentDot->setFixedSize(64, 64);
    hl->addWidget(m_accentDot);

    auto *info = new QVBoxLayout();
    info->setSpacing(4);
    m_titleLbl = new QLabel(hero);
    QFont tf = m_titleLbl->font();
    tf.setPointSize(20);
    tf.setBold(true);
    m_titleLbl->setFont(tf);
    m_descLbl = new QLabel(hero);
    m_descLbl->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 12px;"));
    m_metaLbl = new QLabel(hero);
    m_metaLbl->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 12px;"));
    info->addWidget(m_titleLbl);
    info->addWidget(m_descLbl);
    info->addWidget(m_metaLbl);

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);
    auto *playAll = new QPushButton(QStringLiteral("▶ 播放全部"), hero);
    playAll->setObjectName(QStringLiteral("PrimaryButton"));
    playAll->setCursor(Qt::PointingHandCursor);
    connect(playAll, &QPushButton::clicked, this, [this]() {
        emit playAllRequested(m_tracks);
    });
    m_editBtn = new QPushButton(QStringLiteral("编辑歌单"), hero);
    connect(m_editBtn, &QPushButton::clicked, this, [this]() {
        emit editPlaylistRequested(m_playlist);
    });
    m_deleteBtn = new QPushButton(QStringLiteral("删除歌单"), hero);
    m_deleteBtn->setObjectName(QStringLiteral("GhostButton"));
    connect(m_deleteBtn, &QPushButton::clicked, this, [this]() {
        if (m_playlist.isSystem) {
            return;
        }
        const auto ans = QMessageBox::question(
            this, QStringLiteral("确认删除歌单"),
            QStringLiteral("确定删除自定义歌单「%1」吗？（不会删除本地音频文件）").arg(m_playlist.name));
        if (ans == QMessageBox::Yes) {
            emit deletePlaylistRequested(m_playlist.id);
        }
    });
    btnRow->addWidget(playAll);
    btnRow->addWidget(m_editBtn);
    btnRow->addWidget(m_deleteBtn);
    btnRow->addStretch();
    info->addLayout(btnRow);
    hl->addLayout(info, 1);
    root->addWidget(hero);

    auto *tip = new QLabel(QStringLiteral("提示：底层采用双向链表维护歌单顺序，支持行内上移/下移按钮或拖拽行重排（O(1) 节点摘插）"), this);
    tip->setStyleSheet(QStringLiteral("font-size: 11px; color: #6B7280; padding-left: 4px;"));
    root->addWidget(tip);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("ContentCard"));
    auto *cl = new QVBoxLayout(card);
    cl->setContentsMargins(8, 6, 8, 6);

    auto *rtable = new ReorderableTrackTable(card);
    rtable->onRowDropped = [this](int fromRow, int toRow) {
        const QString pid = m_playlist.id;
        QMetaObject::invokeMethod(this, [this, pid, fromRow, toRow]() {
            emit moveTrackRequested(pid, fromRow, toRow);
        }, Qt::QueuedConnection);
    };
    m_table = rtable;
    m_table->setColumnCount(6);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("#"), QStringLiteral("曲目 / 艺术家"), QStringLiteral("专辑"),
        QStringLiteral("格式"), QStringLiteral("时长"), QStringLiteral("链表编排")
    });
    m_table->verticalHeader()->setVisible(false);
    m_table->setShowGrid(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_table->setColumnWidth(0, 44);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_table->setColumnWidth(3, 82);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    m_table->setColumnWidth(4, 70);
    m_table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    m_table->setColumnWidth(5, 224);

    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row >= 0 && row < m_tracks.size()) {
            emit playTrackRequested(m_tracks, row);
        }
    });

    cl->addWidget(m_table);
    root->addWidget(card, 1);

    connect(&ThemeManager::instance(), &ThemeManager::styleChanged, this, [this]() {
        rebuildTable();
    });
}

void PlaylistPage::setPlaylistData(const Playlist &playlist,
                                   const QVector<Track> &tracks,
                                   const QSet<QString> &favoriteIds,
                                   const QString &currentTrackId)
{
    m_playlist = playlist;
    m_tracks = tracks;
    m_favorites = favoriteIds;
    m_currentTrackId = currentTrackId;

    const QString hex = playlist.accentColorHex.isEmpty() ? QStringLiteral("#18A89B") : playlist.accentColorHex;
    m_accentDot->setStyleSheet(QStringLiteral(
        "background-color: %1; border-radius: 14px; border: 2px solid #1E1B24;").arg(hex));
    m_titleLbl->setText(playlist.name + (playlist.isSystem ? QStringLiteral(" · 内置") : QString()));
    m_descLbl->setText(playlist.description.isEmpty() ? QStringLiteral("本地自定义编排歌单") : playlist.description);
    m_metaLbl->setText(QStringLiteral("%1 首曲目").arg(m_tracks.size()));

    // Protected system playlists hide edit/delete actions (F9)
    m_editBtn->setVisible(!playlist.isSystem);
    m_deleteBtn->setVisible(!playlist.isSystem);

    rebuildTable();
}

void PlaylistPage::rebuildTable()
{
    const StylePalette &pal = ThemeManager::instance().palette();
    m_table->setCurrentCell(-1, -1);
    m_table->clearSpans();
    m_table->clearContents();
    m_table->setRowCount(0);

    if (m_tracks.isEmpty()) {
        m_table->setRowCount(1);
        m_table->setSpan(0, 0, 1, 6);
        m_table->setRowHeight(0, 140);
        auto *lbl = new QLabel(QStringLiteral("该歌单暂无曲目，可在本地曲库点击「+单」或红心添加"), m_table);
        lbl->setAlignment(Qt::AlignCenter);
        lbl->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 13px;"));
        m_table->setCellWidget(0, 0, lbl);
        return;
    }

    m_table->setRowCount(m_tracks.size());

    for (int i = 0; i < m_tracks.size(); ++i) {
        const Track &t = m_tracks[i];
        m_table->setRowHeight(i, 54);
        const bool isCurrent = (!m_currentTrackId.isEmpty() && t.id == m_currentTrackId);

        auto *idxItem = new QTableWidgetItem(QStringLiteral("%1").arg(i + 1, 2, 10, QLatin1Char('0')));
        idxItem->setTextAlignment(Qt::AlignCenter);
        idxItem->setFont(QFont(QStringLiteral("Cascadia Mono"), 10, isCurrent ? QFont::Bold : QFont::Normal));
        idxItem->setForeground(isCurrent ? pal.primary() : pal.textMuted());
        m_table->setItem(i, 0, idxItem);

        auto *infoW = new QWidget(m_table);
        auto *infoL = new QHBoxLayout(infoW);
        infoL->setContentsMargins(4, 3, 4, 3);
        infoL->setSpacing(10);
        auto *cov = new QLabel(infoW);
        cov->setFixedSize(36, 36);
        cov->setScaledContents(true);
        QPixmap pm = (m_coverCache && !t.coverCachePath.isEmpty())
            ? m_coverCache->pixmapForTrack(t.id, t.coverCachePath, 72)
            : QPixmap();
        cov->setPixmap(pm.isNull()
                           ? ThemeManager::instance().generateFallbackCover(t.displayTitle(), t.displayArtist(), 72)
                           : pm);
        infoL->addWidget(cov);
        auto *tc = new QVBoxLayout();
        tc->setSpacing(0);
        auto *tl = new QLabel(t.displayTitle(), infoW);
        tl->setStyleSheet(QStringLiteral("font-weight: 600; color: %1;").arg(isCurrent ? pal.primaryHex : pal.textHex));
        auto *al = new QLabel(t.displayArtist(), infoW);
        al->setStyleSheet(QStringLiteral("font-size: 11px; color: #6B7280;"));
        tc->addWidget(tl);
        tc->addWidget(al);
        infoL->addLayout(tc, 1);
        m_table->setCellWidget(i, 1, infoW);

        m_table->setItem(i, 2, new QTableWidgetItem(t.displayAlbum()));

        auto *fmtW = new QWidget(m_table);
        auto *fmtL = new QHBoxLayout(fmtW);
        fmtL->setAlignment(Qt::AlignCenter);
        auto *fmtLbl = new QLabel(t.formatBadge(), fmtW);
        fmtLbl->setObjectName(QStringLiteral("FormatBadge"));
        fmtL->addWidget(fmtLbl);
        m_table->setCellWidget(i, 3, fmtW);

        auto *durItem = new QTableWidgetItem(t.formattedDuration());
        durItem->setTextAlignment(Qt::AlignCenter);
        durItem->setFont(QFont(QStringLiteral("Cascadia Mono"), 10));
        m_table->setItem(i, 4, durItem);

        // Doubly linked list order controls: Up / Down / Next / Heart / Remove
        auto *actW = new QWidget(m_table);
        auto *actL = new QHBoxLayout(actW);
        actL->setContentsMargins(0, 0, 4, 0);
        actL->setSpacing(3);

        const QString pid = m_playlist.id;
        auto *upBtn = new QPushButton(QStringLiteral("↑"), actW);
        upBtn->setObjectName(QStringLiteral("SmallSquareBtn"));
        upBtn->setFixedSize(28, 26);
        upBtn->setEnabled(i > 0);
        upBtn->setToolTip(QStringLiteral("上移"));
        connect(upBtn, &QPushButton::clicked, this, [this, pid, i]() {
            QMetaObject::invokeMethod(this, [this, pid, i]() {
                emit moveTrackRequested(pid, i, i - 1);
            }, Qt::QueuedConnection);
        });

        auto *downBtn = new QPushButton(QStringLiteral("↓"), actW);
        downBtn->setObjectName(QStringLiteral("SmallSquareBtn"));
        downBtn->setFixedSize(28, 26);
        downBtn->setEnabled(i + 1 < m_tracks.size());
        downBtn->setToolTip(QStringLiteral("下移"));
        connect(downBtn, &QPushButton::clicked, this, [this, pid, i]() {
            QMetaObject::invokeMethod(this, [this, pid, i]() {
                emit moveTrackRequested(pid, i, i + 1);
            }, Qt::QueuedConnection);
        });

        auto *nxtBtn = new QPushButton(QStringLiteral("+1"), actW);
        nxtBtn->setObjectName(QStringLiteral("IconButton"));
        nxtBtn->setFixedSize(30, 26);
        nxtBtn->setToolTip(QStringLiteral("下一首播放"));
        connect(nxtBtn, &QPushButton::clicked, this, [this, t]() {
            QMetaObject::invokeMethod(this, [this, t]() {
                emit enqueueNextRequested(t);
            }, Qt::QueuedConnection);
        });

        const bool fav = m_favorites.contains(t.id);
        auto *favBtn = new QPushButton(fav ? QStringLiteral("♥") : QStringLiteral("♡"), actW);
        favBtn->setObjectName(QStringLiteral("IconButton"));
        favBtn->setFixedSize(28, 26);
        if (fav) {
            favBtn->setStyleSheet(QStringLiteral("color: #FA2D48;"));
        }
        connect(favBtn, &QPushButton::clicked, this, [this, id = t.id]() {
            QMetaObject::invokeMethod(this, [this, id]() {
                emit toggleFavoriteRequested(id);
            }, Qt::QueuedConnection);
        });

        auto *rmBtn = new QPushButton(QStringLiteral("移出"), actW);
        rmBtn->setObjectName(QStringLiteral("GhostButton"));
        rmBtn->setFixedHeight(26);
        rmBtn->setToolTip(QStringLiteral("仅移出歌单，不删除曲库或磁盘文件"));
        connect(rmBtn, &QPushButton::clicked, this, [this, pid, id = t.id]() {
            QMetaObject::invokeMethod(this, [this, pid, id]() {
                emit removeFromPlaylistRequested(pid, id);
            }, Qt::QueuedConnection);
        });

        actL->addWidget(upBtn);
        actL->addWidget(downBtn);
        actL->addWidget(nxtBtn);
        actL->addWidget(favBtn);
        actL->addWidget(rmBtn);
        m_table->setCellWidget(i, 5, actW);
    }
}
