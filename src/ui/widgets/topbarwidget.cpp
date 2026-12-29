#include "ui/widgets/topbarwidget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QStyle>
#include <QVBoxLayout>

namespace {

QPixmap makeMiniLogo(const StylePalette &p, int size = 34)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter pt(&pm);
    pt.setRenderHint(QPainter::Antialiasing, true);

    pt.setBrush(p.primary());
    pt.setPen(QPen(p.border(), p.borderWidth > 0 ? 1.8 : 0.0));
    pt.drawRoundedRect(QRectF(1.5, 1.5, size - 3.0, size - 3.0), size * 0.32, size * 0.32);

    pt.setBrush(Qt::NoBrush);
    pt.setPen(QPen(QColor(255, 255, 255), 2.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    // Two smiling eyes
    pt.drawArc(QRectF(size * 0.25, size * 0.28, size * 0.18, size * 0.16), 10 * 16, 160 * 16);
    pt.drawArc(QRectF(size * 0.57, size * 0.28, size * 0.18, size * 0.16), 10 * 16, 160 * 16);
    // Soundwave smile line
    QPainterPath wave;
    wave.moveTo(size * 0.18, size * 0.58);
    wave.lineTo(size * 0.28, size * 0.58);
    wave.quadTo(size * 0.50, size * 0.80, size * 0.72, size * 0.58);
    wave.lineTo(size * 0.82, size * 0.58);
    pt.drawPath(wave);
    return pm;
}

QPixmap makeColorDot(const QColor &col, int sz = 8)
{
    QPixmap pm(sz, sz);
    pm.fill(Qt::transparent);
    QPainter pt(&pm);
    pt.setRenderHint(QPainter::Antialiasing, true);
    pt.setPen(Qt::NoPen);
    pt.setBrush(col);
    pt.drawEllipse(QRectF(0.5, 0.5, sz - 1.0, sz - 1.0));
    return pm;
}

} // namespace

TopBarWidget::TopBarWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("TopBarWidget"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedHeight(64);

    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(18, 10, 18, 10);
    lay->setSpacing(10);

    // Left: Brand smiling-wave mark + Title
    m_logoLabel = new QLabel(this);
    m_logoLabel->setFixedSize(34, 34);
    lay->addWidget(m_logoLabel);

    auto *brandCol = new QVBoxLayout();
    brandCol->setSpacing(0);
    brandCol->setContentsMargins(0, 0, 8, 0);
    auto *titleLbl = new QLabel(QStringLiteral("乐乐声场"), this);
    QFont tf = titleLbl->font();
    tf.setPointSize(13);
    tf.setBold(true);
    titleLbl->setFont(tf);
    auto *subLbl = new QLabel(QStringLiteral("LELE PULSE STUDIO"), this);
    QFont sf = subLbl->font();
    sf.setPointSize(7);
    sf.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
    subLbl->setFont(sf);
    subLbl->setStyleSheet(QStringLiteral("color: #6B7280;"));
    brandCol->addWidget(titleLbl);
    brandCol->addWidget(subLbl);
    lay->addLayout(brandCol);

    // Center: Real-time Trie search box with hit badge
    auto *searchWrap = new QWidget(this);
    auto *searchLay = new QHBoxLayout(searchWrap);
    searchLay->setContentsMargins(0, 0, 0, 0);
    searchLay->setSpacing(6);

    m_searchInput = new QLineEdit(searchWrap);
    m_searchInput->setObjectName(QStringLiteral("SearchInput"));
    m_searchInput->setPlaceholderText(QStringLiteral("实时前缀检索曲名 / 歌手 / 专辑..."));
    m_searchInput->setMinimumWidth(220);
    m_searchInput->setMaximumWidth(340);
    m_searchInput->setClearButtonEnabled(false);
    connect(m_searchInput, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_clearSearchBtn->setVisible(!text.isEmpty());
        emit searchChanged(text);
    });
    searchLay->addWidget(m_searchInput, 1);

    m_clearSearchBtn = new QPushButton(QStringLiteral("清除"), searchWrap);
    m_clearSearchBtn->setObjectName(QStringLiteral("GhostButton"));
    m_clearSearchBtn->setFixedHeight(28);
    m_clearSearchBtn->hide();
    connect(m_clearSearchBtn, &QPushButton::clicked, this, [this]() {
        m_searchInput->clear();
    });
    searchLay->addWidget(m_clearSearchBtn);

    m_hitBadge = new QLabel(QStringLiteral("Trie"), searchWrap);
    m_hitBadge->setObjectName(QStringLiteral("HitBadge"));
    m_hitBadge->setAlignment(Qt::AlignCenter);
    searchLay->addWidget(m_hitBadge);

    lay->addWidget(searchWrap, 1);

    // Right: Import actions
    auto *importFolderBtn = new QPushButton(QStringLiteral("导入目录"), this);
    importFolderBtn->setObjectName(QStringLiteral("PrimaryButton"));
    importFolderBtn->setCursor(Qt::PointingHandCursor);
    connect(importFolderBtn, &QPushButton::clicked, this, &TopBarWidget::importFolderRequested);
    lay->addWidget(importFolderBtn);

    auto *importFilesBtn = new QPushButton(QStringLiteral("添加文件"), this);
    importFilesBtn->setCursor(Qt::PointingHandCursor);
    connect(importFilesBtn, &QPushButton::clicked, this, &TopBarWidget::importFilesRequested);
    lay->addWidget(importFilesBtn);

    // 5-Style Switcher Pills
    auto *styleFrame = new QFrame(this);
    styleFrame->setObjectName(QStringLiteral("SegmentGroup"));
    auto *styleLay = new QHBoxLayout(styleFrame);
    styleLay->setContentsMargins(4, 2, 4, 2);
    styleLay->setSpacing(2);
    for (ArtStyle st : ThemeManager::allStyles()) {
        const StylePalette &sp = ThemeManager::paletteFor(st);
        auto *btn = new QPushButton(sp.shortName, styleFrame);
        btn->setObjectName(QStringLiteral("StylePill"));
        btn->setCursor(Qt::PointingHandCursor);
        btn->setIcon(QIcon(makeColorDot(sp.primary(), 8)));
        btn->setIconSize(QSize(8, 8));
        btn->setToolTip(QStringLiteral("切换至 %1").arg(sp.name));
        connect(btn, &QPushButton::clicked, this, [this, st, btn]() {
            const QPoint origin = btn->mapToGlobal(btn->rect().center());
            emit styleSelected(st, origin);
        });
        styleLay->addWidget(btn);
        m_styleButtons.append(qMakePair(st, btn));
    }
    lay->addWidget(styleFrame);

    // 3-Way View Mode Toggle (F-List / Grid / Z-Showcase)
    auto *viewFrame = new QFrame(this);
    viewFrame->setObjectName(QStringLiteral("SegmentGroup"));
    auto *viewLay = new QHBoxLayout(viewFrame);
    viewLay->setContentsMargins(2, 2, 2, 2);
    viewLay->setSpacing(0);
    const QVector<QPair<LibraryViewMode, QString>> modes = {
        {LibraryViewMode::FList, QStringLiteral("F型列表")},
        {LibraryViewMode::Grid, QStringLiteral("网格")},
        {LibraryViewMode::ZShowcase, QStringLiteral("Z型展陈")}
    };
    for (const auto &pair : modes) {
        auto *btn = new QPushButton(pair.second, viewFrame);
        btn->setObjectName(QStringLiteral("SegmentBtn"));
        btn->setCursor(Qt::PointingHandCursor);
        connect(btn, &QPushButton::clicked, this, [this, mode = pair.first]() {
            setViewMode(mode);
            emit viewModeChanged(mode);
        });
        viewLay->addWidget(btn);
        m_viewButtons.append(qMakePair(pair.first, btn));
    }
    lay->addWidget(viewFrame);

    // DB Settings button
    auto *dbBtn = new QPushButton(QStringLiteral("存储"), this);
    dbBtn->setCursor(Qt::PointingHandCursor);
    dbBtn->setToolTip(QStringLiteral("数据库持久化设置（SQLite / MySQL）"));
    connect(dbBtn, &QPushButton::clicked, this, &TopBarWidget::dbSettingsRequested);
    lay->addWidget(dbBtn);

    updateBrandIcon();
    refreshStylePills();
    refreshViewButtons();

    connect(&ThemeManager::instance(), &ThemeManager::styleChanged, this, [this](ArtStyle st) {
        m_activeStyle = st;
        updateBrandIcon();
        refreshStylePills();
    });
}

void TopBarWidget::updateBrandIcon()
{
    m_logoLabel->setPixmap(makeMiniLogo(ThemeManager::instance().palette(), 34));
}

void TopBarWidget::setSearchHitCount(int count, bool activeQuery)
{
    if (!activeQuery) {
        m_hitBadge->setText(QStringLiteral("Trie"));
        m_hitBadge->setToolTip(QStringLiteral("前缀树索引就绪（Ctrl+K / Ctrl+F 快速聚焦）"));
    } else {
        m_hitBadge->setText(QStringLiteral("%1 命中").arg(count));
        m_hitBadge->setToolTip(QStringLiteral("Trie 前缀检索命中 %1 首本地曲目").arg(count));
    }
}

void TopBarWidget::setActiveStyle(ArtStyle style)
{
    m_activeStyle = style;
    updateBrandIcon();
    refreshStylePills();
}

void TopBarWidget::setViewMode(LibraryViewMode mode)
{
    m_viewMode = mode;
    refreshViewButtons();
}

void TopBarWidget::focusSearch()
{
    m_searchInput->setFocus();
    m_searchInput->selectAll();
}

void TopBarWidget::clearSearch()
{
    m_searchInput->clear();
}

void TopBarWidget::refreshStylePills()
{
    for (const auto &pair : m_styleButtons) {
        const bool active = (pair.first == m_activeStyle);
        pair.second->setProperty("active", active);
        pair.second->style()->unpolish(pair.second);
        pair.second->style()->polish(pair.second);
    }
}

void TopBarWidget::refreshViewButtons()
{
    for (const auto &pair : m_viewButtons) {
        const bool active = (pair.first == m_viewMode);
        pair.second->setProperty("active", active);
        pair.second->style()->unpolish(pair.second);
        pair.second->style()->polish(pair.second);
    }
}
