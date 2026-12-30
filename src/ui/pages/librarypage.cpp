#include "ui/pages/librarypage.h"
#include "ui/theme/thememanager.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMenu>
#include <QMetaObject>
#include <QVBoxLayout>

LibraryPage::LibraryPage(CoverCache *coverCache, QWidget *parent)
    : QWidget(parent)
    , m_coverCache(coverCache)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 18, 24, 10);
    root->setSpacing(12);

    // F-Pattern Second Stroke: Hero summary band
    auto *heroCard = new QFrame(this);
    heroCard->setObjectName(QStringLiteral("HeroCard"));
    auto *heroLay = new QHBoxLayout(heroCard);
    heroLay->setContentsMargins(18, 14, 18, 14);
    heroLay->setSpacing(16);

    m_heroCover = new QLabel(heroCard);
    m_heroCover->setFixedSize(78, 78);
    m_heroCover->setScaledContents(true);
    m_heroCover->setPixmap(ThemeManager::instance().generateFallbackCover(QStringLiteral("Lele"), QStringLiteral("Studio"), 156));
    heroLay->addWidget(m_heroCover);

    auto *infoCol = new QVBoxLayout();
    infoCol->setSpacing(5);

    auto *titleRow = new QHBoxLayout();
    titleRow->setSpacing(10);
    m_heroTitle = new QLabel(QStringLiteral("本地曲库"), heroCard);
    QFont tf = m_heroTitle->font();
    tf.setPointSize(20);
    tf.setBold(true);
    m_heroTitle->setFont(tf);
    titleRow->addWidget(m_heroTitle);

    m_missingBadge = new QLabel(QStringLiteral("0 个文件缺失"), heroCard);
    m_missingBadge->setObjectName(QStringLiteral("MissingBadge"));
    m_missingBadge->hide();
    titleRow->addWidget(m_missingBadge);
    titleRow->addStretch();
    infoCol->addLayout(titleRow);

    m_heroMeta = new QLabel(QStringLiteral("0 首本地曲目 · 总时长 00:00"), heroCard);
    m_heroMeta->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 12px;"));
    infoCol->addWidget(m_heroMeta);

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);
    auto *playAllBtn = new QPushButton(QStringLiteral("▶ 播放全部"), heroCard);
    playAllBtn->setObjectName(QStringLiteral("PrimaryButton"));
    playAllBtn->setCursor(Qt::PointingHandCursor);
    connect(playAllBtn, &QPushButton::clicked, this, &LibraryPage::playAllRequested);
    btnRow->addWidget(playAllBtn);

    auto *rescanBtn = new QPushButton(QStringLiteral("重新扫描"), heroCard);
    rescanBtn->setCursor(Qt::PointingHandCursor);
    connect(rescanBtn, &QPushButton::clicked, this, &LibraryPage::rescanRequested);
    btnRow->addWidget(rescanBtn);

    m_cleanMissingBtn = new QPushButton(QStringLiteral("清理缺失"), heroCard);
    m_cleanMissingBtn->setObjectName(QStringLiteral("GhostButton"));
    m_cleanMissingBtn->setCursor(Qt::PointingHandCursor);
    m_cleanMissingBtn->hide();
    connect(m_cleanMissingBtn, &QPushButton::clicked, this, &LibraryPage::cleanMissingRequested);
    btnRow->addWidget(m_cleanMissingBtn);
    btnRow->addStretch();
    infoCol->addLayout(btnRow);

    heroLay->addLayout(infoCol, 1);
    root->addWidget(heroCard);

    // Background scan progress bar
    m_scanBarWrap = new QWidget(this);
    auto *scanLay = new QHBoxLayout(m_scanBarWrap);
    scanLay->setContentsMargins(2, 0, 2, 0);
    scanLay->setSpacing(10);
    m_scanBar = new QProgressBar(m_scanBarWrap);
    m_scanBar->setRange(0, 100);
    m_scanBar->setTextVisible(false);
    m_scanLbl = new QLabel(QStringLiteral("后台索引扫描中..."), m_scanBarWrap);
    m_scanLbl->setStyleSheet(QStringLiteral("font-size: 11px; color: #6B7280;"));
    scanLay->addWidget(m_scanBar, 1);
    scanLay->addWidget(m_scanLbl);
    m_scanBarWrap->hide();
    root->addWidget(m_scanBarWrap);

    // View stack: F-List / Grid / Z-Showcase
    m_stack = new QStackedWidget(this);

    // 0: F-Pattern Table
    auto *tableCard = new QFrame(this);
    tableCard->setObjectName(QStringLiteral("ContentCard"));
    auto *tableLay = new QVBoxLayout(tableCard);
    tableLay->setContentsMargins(8, 6, 8, 6);

    m_table = new QTableWidget(tableCard);
    m_table->setColumnCount(6);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("#"), QStringLiteral("曲目 / 艺术家"), QStringLiteral("专辑"),
        QStringLiteral("格式"), QStringLiteral("时长"), QStringLiteral("操作")
    });
    m_table->verticalHeader()->setVisible(false);
    m_table->setShowGrid(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_table->setColumnWidth(0, 46);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_table->setColumnWidth(3, 76);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    m_table->setColumnWidth(4, 72);
    m_table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    m_table->setColumnWidth(5, 198);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row >= 0 && row < m_tracks.size()) {
            emit playTrackRequested(m_tracks, row);
        }
    });
    tableLay->addWidget(m_table);
    m_stack->addWidget(tableCard);

    // 1: Cover Grid
    m_gridScroll = new QScrollArea(this);
    m_gridScroll->setWidgetResizable(true);
    m_gridScroll->setFrameShape(QFrame::NoFrame);
    m_gridScroll->viewport()->setAutoFillBackground(false);
    QPalette gvp = m_gridScroll->viewport()->palette();
    gvp.setColor(QPalette::Window, Qt::transparent);
    gvp.setColor(QPalette::Base, Qt::transparent);
    m_gridScroll->viewport()->setPalette(gvp);
    m_gridScroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    m_gridContainer = new QWidget(m_gridScroll);
    m_gridContainer->setObjectName(QStringLiteral("ScrollContent"));
    m_gridContainer->setAutoFillBackground(false);
    m_gridScroll->setWidget(m_gridContainer);
    m_stack->addWidget(m_gridScroll);

    // 2: Z-Pattern Showcase
    m_zScroll = new QScrollArea(this);
    m_zScroll->setWidgetResizable(true);
    m_zScroll->setFrameShape(QFrame::NoFrame);
    m_zScroll->viewport()->setAutoFillBackground(false);
    QPalette zvp = m_zScroll->viewport()->palette();
    zvp.setColor(QPalette::Window, Qt::transparent);
    zvp.setColor(QPalette::Base, Qt::transparent);
    m_zScroll->viewport()->setPalette(zvp);
    m_zScroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    m_zContainer = new QWidget(m_zScroll);
    m_zContainer->setObjectName(QStringLiteral("ScrollContent"));
    m_zContainer->setAutoFillBackground(false);
    m_zScroll->setWidget(m_zContainer);
    m_stack->addWidget(m_zScroll);

    root->addWidget(m_stack, 1);

    connect(&ThemeManager::instance(), &ThemeManager::styleChanged, this, [this]() {
        rebuildHero();
        if (m_viewMode == LibraryViewMode::FList) {
            rebuildTable();
        } else if (m_viewMode == LibraryViewMode::Grid) {
            rebuildGrid();
        } else {
            rebuildZShowcase();
        }
    });
}

QPixmap LibraryPage::coverFor(const Track &t, int size) const
{
    if (m_coverCache && !t.coverCachePath.isEmpty()) {
        const QPixmap pm = m_coverCache->pixmapForTrack(t.id, t.coverCachePath, size);
        if (!pm.isNull()) {
            return pm;
        }
    }
    return ThemeManager::instance().generateFallbackCover(t.displayTitle(), t.displayArtist(), size);
}

void LibraryPage::setTracks(const QVector<Track> &tracks,
                            const QSet<QString> &favoriteIds,
                            const QVector<Playlist> &customPlaylists,
                            const QString &currentTrackId,
                            const QString &activeKeyword)
{
    m_tracks = tracks;
    m_favorites = favoriteIds;
    m_customPlaylists = customPlaylists;
    m_currentTrackId = currentTrackId;
    m_activeKeyword = activeKeyword;

    rebuildHero();
    if (m_viewMode == LibraryViewMode::FList) {
        rebuildTable();
    } else if (m_viewMode == LibraryViewMode::Grid) {
        rebuildGrid();
    } else {
        rebuildZShowcase();
    }
}

void LibraryPage::setViewMode(LibraryViewMode mode)
{
    m_viewMode = mode;
    m_stack->setCurrentIndex(static_cast<int>(mode));
    if (mode == LibraryViewMode::FList) {
        rebuildTable();
    } else if (mode == LibraryViewMode::Grid) {
        rebuildGrid();
    } else {
        rebuildZShowcase();
    }
}

void LibraryPage::setScanProgress(bool active, int current, int total, const QString &fileName)
{
    m_scanBarWrap->setVisible(active);
    if (!active) {
        return;
    }
    const int pct = total > 0 ? qBound(0, (current * 100) / total, 100) : 0;
    m_scanBar->setValue(pct);
    m_scanLbl->setText(fileName.isEmpty()
                           ? QStringLiteral("后台索引扫描中 · %1%").arg(pct)
                           : QStringLiteral("扫描 %1/%2 · %3").arg(current).arg(total).arg(fileName));
}

void LibraryPage::rebuildHero()
{
    m_heroCover->setPixmap(ThemeManager::instance().generateFallbackCover(QStringLiteral("Lele"), QStringLiteral("Studio"), 156));
    if (!m_activeKeyword.trimmed().isEmpty()) {
        m_heroTitle->setText(QStringLiteral("检索「%1」").arg(m_activeKeyword.trimmed()));
    } else {
        m_heroTitle->setText(QStringLiteral("本地曲库"));
    }

    qint64 totalMs = 0;
    int missing = 0;
    for (const Track &t : m_tracks) {
        if (t.durationMs > 0) {
            totalMs += t.durationMs;
        }
        if (t.isMissing) {
            ++missing;
        }
    }
    const qint64 mins = (totalMs / 60000);
    const qint64 hrs = mins / 60;
    const QString durText = hrs > 0
        ? QStringLiteral("%1小时 %2分").arg(hrs).arg(mins % 60)
        : QStringLiteral("%1分 %2秒").arg(mins).arg((totalMs / 1000) % 60);
    m_heroMeta->setText(QStringLiteral("%1 首本地音频 · 总时长 %2").arg(m_tracks.size()).arg(durText));

    m_missingBadge->setVisible(missing > 0);
    m_cleanMissingBtn->setVisible(missing > 0);
    if (missing > 0) {
        m_missingBadge->setText(QStringLiteral("%1 个文件缺失").arg(missing));
    }
}

void LibraryPage::showAddToPlaylistMenu(const QString &trackId, const QPoint &globalPos)
{
    QMenu menu(this);
    if (m_customPlaylists.isEmpty()) {
        QAction *empty = menu.addAction(QStringLiteral("暂无自定义歌单"));
        empty->setEnabled(false);
    } else {
        for (const Playlist &p : m_customPlaylists) {
            QAction *act = menu.addAction(p.name);
            connect(act, &QAction::triggered, this, [this, pid = p.id, trackId]() {
                emit addToPlaylistRequested(pid, trackId);
            });
        }
    }
    menu.exec(globalPos);
}

void LibraryPage::rebuildTable()
{
    const StylePalette &pal = ThemeManager::instance().palette();
    m_table->setCurrentCell(-1, -1);
    m_table->clearSpans();
    m_table->clearContents();
    m_table->setRowCount(0);

    if (m_tracks.isEmpty()) {
        m_table->setRowCount(1);
        m_table->setSpan(0, 0, 1, 6);
        m_table->setRowHeight(0, 180);
        auto *empty = new QWidget(m_table);
        auto *el = new QVBoxLayout(empty);
        el->setAlignment(Qt::AlignCenter);
        auto *msg = new QLabel(
            m_activeKeyword.trimmed().isEmpty()
                ? QStringLiteral("曲库暂无本地音频，点击下方按钮或右上角「导入目录」开始")
                : QStringLiteral("E5101：未找到与「%1」匹配的本地曲目").arg(m_activeKeyword.trimmed()),
            empty);
        msg->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 14px;"));
        el->addWidget(msg, 0, Qt::AlignCenter);
        if (m_activeKeyword.trimmed().isEmpty()) {
            auto *btn = new QPushButton(QStringLiteral("导入本地音乐目录"), empty);
            btn->setObjectName(QStringLiteral("PrimaryButton"));
            btn->setCursor(Qt::PointingHandCursor);
            connect(btn, &QPushButton::clicked, this, [this]() {
                QMetaObject::invokeMethod(this, [this]() {
                    emit importFolderRequested();
                }, Qt::QueuedConnection);
            });
            el->addWidget(btn, 0, Qt::AlignCenter);
        }
        m_table->setCellWidget(0, 0, empty);
        return;
    }

    m_table->setRowCount(m_tracks.size());

    for (int i = 0; i < m_tracks.size(); ++i) {
        const Track &t = m_tracks[i];
        m_table->setRowHeight(i, 58);
        const bool isCurrent = (!m_currentTrackId.isEmpty() && t.id == m_currentTrackId);

        // Col 0: Tabular index
        auto *idxItem = new QTableWidgetItem(QStringLiteral("%1").arg(i + 1, 2, 10, QLatin1Char('0')));
        idxItem->setTextAlignment(Qt::AlignCenter);
        idxItem->setForeground(isCurrent ? pal.primary() : pal.textMuted());
        QFont mf(QStringLiteral("Cascadia Mono"), 10, isCurrent ? QFont::Bold : QFont::Normal);
        idxItem->setFont(mf);
        m_table->setItem(i, 0, idxItem);

        // Col 1: Cover + Title / Artist
        auto *infoW = new QWidget(m_table);
        auto *infoL = new QHBoxLayout(infoW);
        infoL->setContentsMargins(4, 4, 4, 4);
        infoL->setSpacing(10);
        auto *covLbl = new QLabel(infoW);
        covLbl->setFixedSize(40, 40);
        covLbl->setScaledContents(true);
        covLbl->setPixmap(coverFor(t, 80));
        infoL->addWidget(covLbl);

        auto *textCol = new QVBoxLayout();
        textCol->setSpacing(1);
        const QString titleText = t.isMissing ? QStringLiteral("[缺失] ") + t.displayTitle() : t.displayTitle();
        auto *titleLbl = new QLabel(titleText, infoW);
        titleLbl->setStyleSheet(QStringLiteral("font-weight: %1; color: %2;")
                                    .arg(isCurrent ? QStringLiteral("700") : QStringLiteral("600"),
                                         t.isMissing ? QStringLiteral("#B42318") : (isCurrent ? pal.primaryHex : pal.textHex)));
        auto *artistLbl = new QLabel(t.displayArtist(), infoW);
        artistLbl->setStyleSheet(QStringLiteral("font-size: 11px; color: #6B7280;"));
        textCol->addWidget(titleLbl);
        textCol->addWidget(artistLbl);
        infoL->addLayout(textCol, 1);
        m_table->setCellWidget(i, 1, infoW);

        // Col 2: Album
        auto *albumItem = new QTableWidgetItem(t.displayAlbum());
        albumItem->setForeground(pal.textMuted());
        m_table->setItem(i, 2, albumItem);

        // Col 3: Format Badge
        auto *fmtW = new QWidget(m_table);
        auto *fmtL = new QHBoxLayout(fmtW);
        fmtL->setContentsMargins(0, 0, 0, 0);
        fmtL->setAlignment(Qt::AlignCenter);
        auto *fmtLbl = new QLabel(t.formatBadge(), fmtW);
        fmtLbl->setObjectName(QStringLiteral("FormatBadge"));
        fmtL->addWidget(fmtLbl);
        m_table->setCellWidget(i, 3, fmtW);

        // Col 4: Duration
        auto *durItem = new QTableWidgetItem(t.formattedDuration());
        durItem->setTextAlignment(Qt::AlignCenter);
        durItem->setFont(QFont(QStringLiteral("Cascadia Mono"), 10));
        durItem->setForeground(pal.textMuted());
        m_table->setItem(i, 4, durItem);

        // Col 5: Inline row actions
        auto *actW = new QWidget(m_table);
        auto *actL = new QHBoxLayout(actW);
        actL->setContentsMargins(0, 0, 4, 0);
        actL->setSpacing(2);

        auto *playBtn = new QPushButton(QStringLiteral("▶"), actW);
        playBtn->setObjectName(QStringLiteral("IconButton"));
        playBtn->setFixedSize(28, 28);
        playBtn->setToolTip(QStringLiteral("立即播放"));
        connect(playBtn, &QPushButton::clicked, this, [this, tracks = m_tracks, i]() {
            QMetaObject::invokeMethod(this, [this, tracks, i]() {
                if (i >= 0 && i < tracks.size()) {
                    emit playTrackRequested(tracks, i);
                }
            }, Qt::QueuedConnection);
        });

        auto *nextBtn = new QPushButton(QStringLiteral("+1"), actW);
        nextBtn->setObjectName(QStringLiteral("IconButton"));
        nextBtn->setFixedSize(30, 28);
        nextBtn->setToolTip(QStringLiteral("下一首播放（O(1) 双向链表插队）"));
        connect(nextBtn, &QPushButton::clicked, this, [this, t]() {
            QMetaObject::invokeMethod(this, [this, t]() {
                emit enqueueNextRequested(t);
            }, Qt::QueuedConnection);
        });

        const bool fav = m_favorites.contains(t.id);
        auto *favBtn = new QPushButton(fav ? QStringLiteral("♥") : QStringLiteral("♡"), actW);
        favBtn->setObjectName(QStringLiteral("IconButton"));
        favBtn->setFixedSize(28, 28);
        if (fav) {
            favBtn->setStyleSheet(QStringLiteral("color: #FA2D48;"));
        }
        favBtn->setToolTip(fav ? QStringLiteral("取消红心") : QStringLiteral("红心收藏"));
        connect(favBtn, &QPushButton::clicked, this, [this, id = t.id]() {
            QMetaObject::invokeMethod(this, [this, id]() {
                emit toggleFavoriteRequested(id);
            }, Qt::QueuedConnection);
        });

        auto *plBtn = new QPushButton(QStringLiteral("+单"), actW);
        plBtn->setObjectName(QStringLiteral("IconButton"));
        plBtn->setFixedSize(36, 28);
        plBtn->setToolTip(QStringLiteral("加入自定义歌单"));
        connect(plBtn, &QPushButton::clicked, this, [this, id = t.id, plBtn]() {
            showAddToPlaylistMenu(id, plBtn->mapToGlobal(QPoint(0, plBtn->height())));
        });

        auto *delBtn = new QPushButton(QStringLiteral("移除"), actW);
        delBtn->setObjectName(QStringLiteral("GhostButton"));
        delBtn->setFixedHeight(26);
        delBtn->setToolTip(QStringLiteral("仅从曲库索引移除（绝不删除磁盘原音频文件）"));
        connect(delBtn, &QPushButton::clicked, this, [this, id = t.id]() {
            QMetaObject::invokeMethod(this, [this, id]() {
                emit removeTrackRequested(id);
            }, Qt::QueuedConnection);
        });

        actL->addWidget(playBtn);
        actL->addWidget(nextBtn);
        actL->addWidget(favBtn);
        actL->addWidget(plBtn);
        actL->addWidget(delBtn);
        m_table->setCellWidget(i, 5, actW);
    }
}

void LibraryPage::rebuildGrid()
{
    auto *oldLay = m_gridContainer->layout();
    if (oldLay) {
        while (QLayoutItem *item = oldLay->takeAt(0)) {
            if (QWidget *w = item->widget()) {
                w->deleteLater();
            }
            delete item;
        }
        delete oldLay;
    }

    auto *grid = new QGridLayout(m_gridContainer);
    grid->setContentsMargins(2, 4, 2, 16);
    grid->setSpacing(14);

    if (m_tracks.isEmpty()) {
        auto *lbl = new QLabel(QStringLiteral("暂无曲目，请先导入本地音频目录"), m_gridContainer);
        lbl->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 14px; padding: 48px;"));
        grid->addWidget(lbl, 0, 0, Qt::AlignCenter);
        return;
    }

    const int cols = 4;
    for (int i = 0; i < m_tracks.size(); ++i) {
        const Track &t = m_tracks[i];
        auto *card = new QFrame(m_gridContainer);
        card->setObjectName(QStringLiteral("ContentCard"));
        card->setMinimumWidth(190);
        auto *cl = new QVBoxLayout(card);
        cl->setContentsMargins(12, 12, 12, 12);
        cl->setSpacing(6);

        auto *cov = new QLabel(card);
        cov->setFixedSize(160, 160);
        cov->setScaledContents(true);
        cov->setPixmap(coverFor(t, 240));
        cl->addWidget(cov, 0, Qt::AlignHCenter);

        auto *title = new QLabel(t.displayTitle(), card);
        title->setStyleSheet(QStringLiteral("font-weight: 700; font-size: 13px;"));
        title->setWordWrap(false);
        cl->addWidget(title);

        auto *meta = new QLabel(QStringLiteral("%1 · %2").arg(t.displayArtist(), t.formatBadge()), card);
        meta->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 11px;"));
        cl->addWidget(meta);

        auto *row = new QHBoxLayout();
        auto *play = new QPushButton(QStringLiteral("▶ 播放"), card);
        play->setObjectName(QStringLiteral("PrimaryButton"));
        play->setCursor(Qt::PointingHandCursor);
        connect(play, &QPushButton::clicked, this, [this, i]() {
            emit playTrackRequested(m_tracks, i);
        });
        auto *nxt = new QPushButton(QStringLiteral("+1"), card);
        nxt->setFixedWidth(36);
        nxt->setToolTip(QStringLiteral("下一首播放"));
        connect(nxt, &QPushButton::clicked, this, [this, t]() {
            emit enqueueNextRequested(t);
        });
        row->addWidget(play, 1);
        row->addWidget(nxt);
        cl->addLayout(row);

        grid->addWidget(card, i / cols, i % cols);
    }
    grid->setRowStretch((m_tracks.size() / cols) + 1, 1);
}

void LibraryPage::rebuildZShowcase()
{
    auto *oldLay = m_zContainer->layout();
    if (oldLay) {
        while (QLayoutItem *item = oldLay->takeAt(0)) {
            if (QWidget *w = item->widget()) {
                w->deleteLater();
            }
            delete item;
        }
        delete oldLay;
    }

    auto *vbox = new QVBoxLayout(m_zContainer);
    vbox->setContentsMargins(2, 4, 2, 16);
    vbox->setSpacing(16);

    if (m_tracks.isEmpty()) {
        auto *lbl = new QLabel(QStringLiteral("Z 型展陈视图暂无本地曲目，请先导入音乐目录"), m_zContainer);
        lbl->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 14px; padding: 48px;"));
        vbox->addWidget(lbl, 0, Qt::AlignCenter);
        return;
    }

    // Z Top Row: Left Spotlight Card -> Right Quick Actions Card
    int spotIdx = 0;
    for (int i = 0; i < m_tracks.size(); ++i) {
        if (m_tracks[i].id == m_currentTrackId) {
            spotIdx = i;
            break;
        }
    }
    const Track &spot = m_tracks[spotIdx];

    auto *topRow = new QHBoxLayout();
    topRow->setSpacing(16);

    auto *spotCard = new QFrame(m_zContainer);
    spotCard->setObjectName(QStringLiteral("ZShowcaseHero"));
    auto *spotLay = new QHBoxLayout(spotCard);
    spotLay->setContentsMargins(20, 18, 20, 18);
    spotLay->setSpacing(18);

    auto *spotCov = new QLabel(spotCard);
    spotCov->setFixedSize(132, 132);
    spotCov->setScaledContents(true);
    spotCov->setPixmap(coverFor(spot, 256));
    spotLay->addWidget(spotCov);

    auto *spotInfo = new QVBoxLayout();
    auto *eyebrow = new QLabel(QStringLiteral("Z 动线 · 精选展陈"), spotCard);
    eyebrow->setObjectName(QStringLiteral("FormatBadge"));
    spotInfo->addWidget(eyebrow, 0, Qt::AlignLeft);

    auto *stitle = new QLabel(spot.displayTitle(), spotCard);
    QFont stf = stitle->font();
    stf.setPointSize(18);
    stf.setBold(true);
    stitle->setFont(stf);
    spotInfo->addWidget(stitle);

    auto *smeta = new QLabel(QStringLiteral("%1 · %2 · %3").arg(spot.displayArtist(), spot.displayAlbum(), spot.formattedDuration()), spotCard);
    smeta->setStyleSheet(QStringLiteral("color: #5C5568;"));
    spotInfo->addWidget(smeta);

    auto *splay = new QPushButton(QStringLiteral("▶ 立即播放精选"), spotCard);
    splay->setObjectName(QStringLiteral("PrimaryButton"));
    splay->setCursor(Qt::PointingHandCursor);
    connect(splay, &QPushButton::clicked, this, [this, spotIdx]() {
        emit playTrackRequested(m_tracks, spotIdx);
    });
    spotInfo->addWidget(splay, 0, Qt::AlignLeft);
    spotInfo->addStretch();
    spotLay->addLayout(spotInfo, 1);
    topRow->addWidget(spotCard, 2);

    // Z Top-Right: Quick Curation Panel
    auto *ctaCard = new QFrame(m_zContainer);
    ctaCard->setObjectName(QStringLiteral("ZShowcaseCard"));
    auto *ctaLay = new QVBoxLayout(ctaCard);
    ctaLay->setContentsMargins(18, 18, 18, 18);
    ctaLay->setSpacing(10);
    auto *ctTitle = new QLabel(QStringLiteral("快捷编排入口"), ctaCard);
    ctTitle->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 700;"));
    ctaLay->addWidget(ctTitle);
    auto *b1 = new QPushButton(QStringLiteral("播放全部本地曲目"), ctaCard);
    b1->setObjectName(QStringLiteral("PrimaryButton"));
    connect(b1, &QPushButton::clicked, this, &LibraryPage::playAllRequested);
    auto *b2 = new QPushButton(QStringLiteral("导入新的音乐文件夹"), ctaCard);
    connect(b2, &QPushButton::clicked, this, &LibraryPage::importFolderRequested);
    auto *b3 = new QPushButton(QStringLiteral("执行增量扫描刷新"), ctaCard);
    connect(b3, &QPushButton::clicked, this, &LibraryPage::rescanRequested);
    ctaLay->addWidget(b1);
    ctaLay->addWidget(b2);
    ctaLay->addWidget(b3);
    ctaLay->addStretch();
    topRow->addWidget(ctaCard, 1);

    vbox->addLayout(topRow);

    // Z Diagonal & Bottom Strip: Asymmetric 2-column alternating showcase rows
    auto *diagGrid = new QGridLayout();
    diagGrid->setSpacing(14);
    const int limit = qMin(m_tracks.size(), 8);
    for (int i = 0; i < limit; ++i) {
        const Track &t = m_tracks[i];
        auto *card = new QFrame(m_zContainer);
        card->setObjectName(QStringLiteral("ZShowcaseCard"));
        auto *hl = new QHBoxLayout(card);
        hl->setContentsMargins(14, 12, 14, 12);
        hl->setSpacing(12);

        auto *num = new QLabel(QStringLiteral("%1").arg(i + 1, 2, 10, QLatin1Char('0')), card);
        num->setStyleSheet(QStringLiteral("font-family:'Cascadia Mono','Consolas',monospace; font-size:16px; font-weight:700;"));
        hl->addWidget(num);

        auto *cov = new QLabel(card);
        cov->setFixedSize(56, 56);
        cov->setScaledContents(true);
        cov->setPixmap(coverFor(t, 112));
        hl->addWidget(cov);

        auto *mid = new QVBoxLayout();
        mid->setSpacing(2);
        auto *tl = new QLabel(t.displayTitle(), card);
        tl->setStyleSheet(QStringLiteral("font-weight: 700; font-size: 13px;"));
        auto *al = new QLabel(QStringLiteral("%1 · %2").arg(t.displayArtist(), t.formattedDuration()), card);
        al->setStyleSheet(QStringLiteral("color: #6B7280; font-size: 11px;"));
        mid->addWidget(tl);
        mid->addWidget(al);
        hl->addLayout(mid, 1);

        auto *pb = new QPushButton(QStringLiteral("▶"), card);
        pb->setFixedSize(34, 34);
        pb->setCursor(Qt::PointingHandCursor);
        connect(pb, &QPushButton::clicked, this, [this, i]() {
            emit playTrackRequested(m_tracks, i);
        });
        hl->addWidget(pb);

        diagGrid->addWidget(card, i / 2, i % 2);
    }
    vbox->addLayout(diagGrid);
    vbox->addStretch();
}
