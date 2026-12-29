#pragma once

#include "core/models/playlist.h"

#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

class SidebarWidget : public QWidget {
    Q_OBJECT
public:
    explicit SidebarWidget(QWidget *parent = nullptr);

    void updateLibraryCount(int count);
    void setPlaylists(const QVector<Playlist> &playlists);
    void setActiveKey(const QString &key); // "library" or playlistId

signals:
    void librarySelected();
    void playlistSelected(const QString &playlistId);
    void createPlaylistRequested();

private:
    void rebuildPlaylistSection();
    void refreshActiveStates();
    QPushButton *makeNavRow(const QString &key, const QString &label, int count, const QColor &dotColor, QWidget *parent);

    QString m_activeKey = QStringLiteral("library");
    int m_libraryCount = 0;
    QVector<Playlist> m_playlists;

    QPushButton *m_libraryBtn = nullptr;
    QLabel *m_libraryCountLbl = nullptr;
    QWidget *m_systemContainer = nullptr;
    QVBoxLayout *m_systemLayout = nullptr;
    QWidget *m_customContainer = nullptr;
    QVBoxLayout *m_customLayout = nullptr;
    QVector<QPair<QString, QPushButton *>> m_navButtons;
};
