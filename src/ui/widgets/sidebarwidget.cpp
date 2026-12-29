#include "ui/widgets/sidebarwidget.h"
#include "ui/theme/thememanager.h"

#include <QHBoxLayout>
#include <QPainter>
#include <QPixmap>
#include <QStyle>

namespace {

QPixmap makeAccentDot(const QColor &color, int size = 10)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter pt(&pm);
    pt.setRenderHint(QPainter::Antialiasing, true);
    pt.setPen(QPen(ThemeManager::instance().palette().border(), 1.0));
    pt.setBrush(color);
    pt.drawEllipse(QRectF(1, 1, size - 2, size - 2));
    return pm;
}

QLabel *makeSectionLabel(const QString &text, QWidget *parent)
{
    auto *lbl = new QLabel(text, parent);
    QFont f = lbl->font();
    f.setPointSize(9);
    f.setBold(true);
    lbl->setFont(f);
    lbl->setStyleSheet(QStringLiteral("color: #6B7280; padding: 6px 8px 2px 8px;"));
    return lbl;
}

} // namespace

SidebarWidget::SidebarWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("SidebarWidget"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedWidth(226);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 16, 14, 14);
    root->setSpacing(6);

    root->addWidget(makeSectionLabel(QStringLiteral("本地媒体库"), this));

    m_libraryBtn = new QPushButton(QStringLiteral("本地曲库"), this);
    m_libraryBtn->setObjectName(QStringLiteral("NavItem"));
    m_libraryBtn->setCursor(Qt::PointingHandCursor);
    m_libraryBtn->setIcon(QIcon(makeAccentDot(ThemeManager::instance().palette().primary(), 10)));
    auto *libBtnLay = new QHBoxLayout(m_libraryBtn);
    libBtnLay->setContentsMargins(0, 0, 10, 0);
    libBtnLay->addStretch();
    m_libraryCountLbl = new QLabel(QStringLiteral("0"), m_libraryBtn);
    m_libraryCountLbl->setStyleSheet(QStringLiteral(
        "font-family: 'Cascadia Mono','Consolas',monospace; font-size: 11px; font-weight: 700; color: #6B7280;"));
    libBtnLay->addWidget(m_libraryCountLbl);
    connect(m_libraryBtn, &QPushButton::clicked, this, [this]() {
        setActiveKey(QStringLiteral("library"));
        emit librarySelected();
    });
    root->addWidget(m_libraryBtn);

    root->addSpacing(8);
    root->addWidget(makeSectionLabel(QStringLiteral("内置歌单"), this));

    m_systemContainer = new QWidget(this);
    m_systemLayout = new QVBoxLayout(m_systemContainer);
    m_systemLayout->setContentsMargins(0, 0, 0, 0);
    m_systemLayout->setSpacing(4);
    root->addWidget(m_systemContainer);

    root->addSpacing(8);
    root->addWidget(makeSectionLabel(QStringLiteral("自建歌单"), this));

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    QPalette svp = scroll->viewport()->palette();
    svp.setColor(QPalette::Window, Qt::transparent);
    svp.setColor(QPalette::Base, Qt::transparent);
    scroll->viewport()->setPalette(svp);
    scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    m_customContainer = new QWidget(scroll);
    m_customContainer->setObjectName(QStringLiteral("ScrollContent"));
    m_customContainer->setAutoFillBackground(false);
    m_customLayout = new QVBoxLayout(m_customContainer);
    m_customLayout->setContentsMargins(0, 0, 0, 0);
    m_customLayout->setSpacing(4);
    m_customLayout->addStretch();
    scroll->setWidget(m_customContainer);
    root->addWidget(scroll, 1);

    auto *newBtn = new QPushButton(QStringLiteral("+ 新建歌单"), this);
    newBtn->setCursor(Qt::PointingHandCursor);
    connect(newBtn, &QPushButton::clicked, this, &SidebarWidget::createPlaylistRequested);
    root->addWidget(newBtn);

    connect(&ThemeManager::instance(), &ThemeManager::styleChanged, this, [this]() {
        m_libraryBtn->setIcon(QIcon(makeAccentDot(ThemeManager::instance().palette().primary(), 10)));
        rebuildPlaylistSection();
    });
}

void SidebarWidget::updateLibraryCount(int count)
{
    m_libraryCount = count;
    m_libraryCountLbl->setText(QString::number(count));
}

void SidebarWidget::setPlaylists(const QVector<Playlist> &playlists)
{
    m_playlists = playlists;
    rebuildPlaylistSection();
}

void SidebarWidget::setActiveKey(const QString &key)
{
    m_activeKey = key;
    refreshActiveStates();
}

QPushButton *SidebarWidget::makeNavRow(const QString &key, const QString &label, int count,
                                       const QColor &dotColor, QWidget *parent)
{
    auto *btn = new QPushButton(label, parent);
    btn->setObjectName(QStringLiteral("NavItem"));
    btn->setCursor(Qt::PointingHandCursor);
    btn->setIcon(QIcon(makeAccentDot(dotColor, 10)));
    btn->setToolTip(label);

    auto *hl = new QHBoxLayout(btn);
    hl->setContentsMargins(0, 0, 10, 0);
    hl->addStretch();
    auto *cnt = new QLabel(QString::number(count), btn);
    cnt->setStyleSheet(QStringLiteral(
        "font-family: 'Cascadia Mono','Consolas',monospace; font-size: 11px; color: #6B7280;"));
    hl->addWidget(cnt);

    connect(btn, &QPushButton::clicked, this, [this, key]() {
        setActiveKey(key);
        emit playlistSelected(key);
    });
    return btn;
}

void SidebarWidget::rebuildPlaylistSection()
{
    auto clearLayout = [](QVBoxLayout *lay) {
        while (QLayoutItem *item = lay->takeAt(0)) {
            if (QWidget *w = item->widget()) {
                w->deleteLater();
            }
            delete item;
        }
    };

    clearLayout(m_systemLayout);
    clearLayout(m_customLayout);
    m_navButtons.clear();
    m_navButtons.append(qMakePair(QStringLiteral("library"), m_libraryBtn));

    for (const Playlist &p : m_playlists) {
        const QColor dot(p.accentColorHex.isEmpty() ? QStringLiteral("#18A89B") : p.accentColorHex);
        if (p.isSystem) {
            auto *btn = makeNavRow(p.id, p.name, p.trackIds.size(), dot, m_systemContainer);
            m_systemLayout->addWidget(btn);
            m_navButtons.append(qMakePair(p.id, btn));
        } else {
            auto *btn = makeNavRow(p.id, p.name, p.trackIds.size(), dot, m_customContainer);
            m_customLayout->addWidget(btn);
            m_navButtons.append(qMakePair(p.id, btn));
        }
    }
    m_customLayout->addStretch();
    refreshActiveStates();
}

void SidebarWidget::refreshActiveStates()
{
    for (const auto &pair : m_navButtons) {
        const bool active = (pair.first == m_activeKey);
        pair.second->setProperty("active", active);
        pair.second->style()->unpolish(pair.second);
        pair.second->style()->polish(pair.second);
    }
}
