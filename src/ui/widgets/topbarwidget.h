#pragma once

#include "ui/theme/thememanager.h"

#include <QLabel>
#include <QLineEdit>
#include <QPoint>
#include <QPushButton>
#include <QVector>
#include <QWidget>

enum class LibraryViewMode {
    FList = 0,
    Grid = 1,
    ZShowcase = 2
};

class TopBarWidget : public QWidget {
    Q_OBJECT
public:
    explicit TopBarWidget(QWidget *parent = nullptr);

    void setSearchHitCount(int count, bool activeQuery);
    void setActiveStyle(ArtStyle style);
    void setViewMode(LibraryViewMode mode);
    void focusSearch();
    void clearSearch();
    QString searchText() const { return m_searchInput->text(); }
    QLineEdit *searchInput() const { return m_searchInput; }

signals:
    void searchChanged(const QString &keyword);
    void importFolderRequested();
    void importFilesRequested();
    void styleSelected(ArtStyle style, const QPoint &globalOrigin);
    void viewModeChanged(LibraryViewMode mode);
    void dbSettingsRequested();
    void diagnosticsRequested();
    void toggleMascotRequested();

private:
    void refreshStylePills();
    void refreshViewButtons();
    void updateBrandIcon();

    QLabel *m_logoLabel = nullptr;
    QLineEdit *m_searchInput = nullptr;
    QLabel *m_hitBadge = nullptr;
    QPushButton *m_clearSearchBtn = nullptr;
    QVector<QPair<ArtStyle, QPushButton *>> m_styleButtons;
    QVector<QPair<LibraryViewMode, QPushButton *>> m_viewButtons;
    ArtStyle m_activeStyle = ArtStyle::Memphis;
    LibraryViewMode m_viewMode = LibraryViewMode::FList;
};
