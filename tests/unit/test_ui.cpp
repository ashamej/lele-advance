#include "ui/pages/nowplayingoverlay.h"
#include "ui/pages/playlistpage.h"
#include "ui/theme/thememanager.h"
#include "ui/widgets/clickablebarslider.h"
#include "ui/widgets/playerdockwidget.h"
#include "ui/widgets/topbarwidget.h"

#include <QApplication>
#include <QFrame>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QtTest/QtTest>

namespace {

QRect rectIn(QWidget *widget, QWidget *ancestor)
{
    return QRect(widget->mapTo(ancestor, QPoint(0, 0)), widget->size());
}

QList<QWidget *> collectControls(QWidget *root)
{
    QList<QWidget *> controls;
    const auto addVisible = [&](QWidget *widget) {
        if (widget && widget->isVisible()) {
            controls.append(widget);
        }
    };
    for (QPushButton *button : root->findChildren<QPushButton *>()) {
        addVisible(button);
    }
    for (QLineEdit *edit : root->findChildren<QLineEdit *>()) {
        addVisible(edit);
    }
    for (ClickableBarSlider *slider : root->findChildren<ClickableBarSlider *>()) {
        addVisible(slider);
    }
    for (QLabel *label : root->findChildren<QLabel *>(QStringLiteral("HitBadge"))) {
        addVisible(label);
    }
    for (QFrame *frame : root->findChildren<QFrame *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (frame->objectName() == QLatin1String("SegmentGroup")) {
            addVisible(frame);
        }
    }
    return controls;
}

QHash<QWidget *, QRect> snapshotControls(const QList<QWidget *> &controls, QWidget *root)
{
    QHash<QWidget *, QRect> snapshot;
    for (QWidget *widget : controls) {
        snapshot.insert(widget, rectIn(widget, root));
    }
    return snapshot;
}

QString widgetKey(const QWidget *widget)
{
    return QStringLiteral("%1(%2)")
        .arg(QString::fromLatin1(widget->metaObject()->className()),
             widget->objectName().isEmpty()
                 ? QStringLiteral("unnamed")
                 : widget->objectName());
}

} // namespace

class UiGeometryTest : public QObject {
    Q_OBJECT

private slots:
    void stylesShareChromeGeometry()
    {
        const StylePalette &reference = ThemeManager::paletteFor(ArtStyle::Memphis);
        for (ArtStyle style : ThemeManager::allStyles()) {
            const StylePalette &palette = ThemeManager::paletteFor(style);
            QCOMPARE(palette.borderWidth, reference.borderWidth);
            QCOMPARE(palette.radiusCard, reference.radiusCard);
            QCOMPARE(palette.radiusButton, reference.radiusButton);
            QCOMPARE(palette.radiusInput, reference.radiusInput);
        }
    }

    void topBarControlsKeepTheirGeometryAcrossStyles()
    {
        TopBarWidget topBar;
        topBar.resize(1380, 64);
        topBar.show();
        QVERIFY(QTest::qWaitForWindowExposed(&topBar));
        QCoreApplication::processEvents();

        const QList<QWidget *> controls = collectControls(&topBar);
        QVERIFY(controls.size() >= 13);
        QHash<QWidget *, QRect> baseline;

        for (ArtStyle style : ThemeManager::allStyles()) {
            ThemeManager::instance().setStyle(style);
            topBar.setStyleSheet(ThemeManager::instance().buildStyleSheet());
            topBar.setActiveStyle(style);
            QCoreApplication::processEvents();

            const QHash<QWidget *, QRect> current = snapshotControls(controls, &topBar);
            if (baseline.isEmpty()) {
                baseline = current;
                continue;
            }
            for (QWidget *widget : controls) {
                const QRect expected = baseline.value(widget);
                const QRect actual = current.value(widget);
                QVERIFY2(actual == expected,
                         qPrintable(QStringLiteral("%1 moved or resized after switching style %2: "
                                                   "expected (%3,%4 %5x%6), got (%7,%8 %9x%10)")
                                        .arg(widgetKey(widget))
                                        .arg(static_cast<int>(style))
                                        .arg(expected.x()).arg(expected.y())
                                        .arg(expected.width()).arg(expected.height())
                                        .arg(actual.x()).arg(actual.y())
                                        .arg(actual.width()).arg(actual.height())));
            }
        }
    }

    void topBarFitsMinimumWindowWidth()
    {
        TopBarWidget topBar;
        topBar.show();
        topBar.resize(1080, 64);
        QCoreApplication::processEvents();

        QCOMPARE(topBar.width(), 1080);
        for (QWidget *widget : collectControls(&topBar)) {
            const QRect rect = rectIn(widget, &topBar);
            QVERIFY2(topBar.rect().contains(rect),
                     qPrintable(QStringLiteral("%1 overflows the 1080 px header: "
                                               "x=%2 y=%3 w=%4 h=%5")
                                    .arg(widgetKey(widget))
                                    .arg(rect.x()).arg(rect.y())
                                    .arg(rect.width()).arg(rect.height())));
        }
    }

    void dockTransportNeverOverlapsSeekBar()
    {
        PlayerDockWidget dock;
        dock.resize(1096, 112);
        dock.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dock));
        QCoreApplication::processEvents();

        auto *progress = dock.findChild<ClickableBarSlider *>(QStringLiteral("ProgressSlider"));
        auto *play = dock.findChild<QPushButton *>(QStringLiteral("PlayCircleButton"));
        QVERIFY(progress);
        QVERIFY(play);

        QVector<QPushButton *> transport;
        for (QPushButton *button : dock.findChildren<QPushButton *>()) {
            if (button == play || button->text() == QStringLiteral("|◀")
                || button->text() == QStringLiteral("▶|")) {
                transport.append(button);
            }
        }
        QCOMPARE(transport.size(), 3);

        for (ArtStyle style : ThemeManager::allStyles()) {
            ThemeManager::instance().setStyle(style);
            dock.setStyleSheet(ThemeManager::instance().buildStyleSheet());
            QCoreApplication::processEvents();

            const QRect seekRect = rectIn(progress, &dock);
            for (QPushButton *button : transport) {
                const QRect buttonRect = rectIn(button, &dock);
                QVERIFY2(!seekRect.intersects(buttonRect),
                         qPrintable(QStringLiteral("seek hit area (%1,%2 %3x%4) overlaps %5 (%6,%7 %8x%9)")
                                        .arg(seekRect.x()).arg(seekRect.y())
                                        .arg(seekRect.width()).arg(seekRect.height())
                                        .arg(button->text())
                                        .arg(buttonRect.x()).arg(buttonRect.y())
                                        .arg(buttonRect.width()).arg(buttonRect.height())));
                QVERIFY2(seekRect.top() - buttonRect.bottom() >= 2,
                         "seek bar must keep a visible gap below the transport buttons");
            }
            QVERIFY(dock.rect().contains(seekRect));
        }
    }

    void stageControlsKeepTheirGeometryAcrossStyles()
    {
        QWidget host;
        host.resize(1380, 860);
        auto *stage = new NowPlayingOverlay(nullptr, &host);
        stage->setGeometry(0, 0, 1380, 860);
        host.show();
        stage->show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        QCoreApplication::processEvents();

        const QList<QWidget *> controls = collectControls(stage);
        QVERIFY(controls.size() >= 16);
        QHash<QWidget *, QRect> baseline;

        for (ArtStyle style : ThemeManager::allStyles()) {
            ThemeManager::instance().setStyle(style);
            host.setStyleSheet(ThemeManager::instance().buildStyleSheet());
            stage->setActiveStyle(style);
            QCoreApplication::processEvents();

            const QHash<QWidget *, QRect> current = snapshotControls(controls, stage);
            if (baseline.isEmpty()) {
                baseline = current;
                continue;
            }
            for (QWidget *widget : controls) {
                const QRect expected = baseline.value(widget);
                const QRect actual = current.value(widget);
                QVERIFY2(actual == expected,
                         qPrintable(QStringLiteral("%1 moved or resized after switching style %2: "
                                                   "expected (%3,%4 %5x%6), got (%7,%8 %9x%10)")
                                        .arg(widgetKey(widget))
                                        .arg(static_cast<int>(style))
                                        .arg(expected.x()).arg(expected.y())
                                        .arg(expected.width()).arg(expected.height())
                                        .arg(actual.x()).arg(actual.y())
                                        .arg(actual.width()).arg(actual.height())));
            }
        }

        auto *progress = stage->findChild<ClickableBarSlider *>(QStringLiteral("ProgressSlider"));
        auto *play = stage->findChild<QPushButton *>(QStringLiteral("PlayCircleButton"));
        QVERIFY(progress);
        QVERIFY(play);
        QVERIFY(!rectIn(progress, stage).intersects(rectIn(play, stage)));
    }

    void removingLastTrackFromPlaylistDoesNotCrash()
    {
        PlaylistPage page(nullptr);
        page.resize(1000, 680);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));

        Playlist recent;
        recent.id = QLatin1String(Playlist::kRecentId);
        recent.name = QStringLiteral("最近播放");
        recent.isSystem = true;

        Track t;
        t.id = QStringLiteral("trk-last-1");
        t.filePath = QStringLiteral("C:/DemoMusic/last.flac");
        t.title = QStringLiteral("Last Track");
        t.artist = QStringLiteral("Artist");
        t.album = QStringLiteral("Album");
        t.durationMs = 180000;
        recent.trackIds = {t.id};

        page.setPlaylistData(recent, {t}, {}, t.id);
        QCoreApplication::processEvents();

        int removeEmitted = 0;
        QObject::connect(&page, &PlaylistPage::removeFromPlaylistRequested,
                         &page, [&](const QString &pid, const QString &tid) {
                             QCOMPARE(pid, QLatin1String(Playlist::kRecentId));
                             QCOMPARE(tid, t.id);
                             ++removeEmitted;
                             Playlist empty = recent;
                             empty.trackIds.clear();
                             // Mirror playlistContentChanged + playlistsChanged double refresh
                             page.setPlaylistData(empty, {}, {}, QString());
                             page.setPlaylistData(empty, {}, {}, QString());
                         });

        QPushButton *removeBtn = nullptr;
        for (QPushButton *btn : page.findChildren<QPushButton *>()) {
            if (btn->text() == QStringLiteral("移出")) {
                removeBtn = btn;
                break;
            }
        }
        QVERIFY(removeBtn != nullptr);
        removeBtn->click();
        QCoreApplication::processEvents();

        QCOMPARE(removeEmitted, 1);
        bool foundEmptyLabel = false;
        for (QLabel *lbl : page.findChildren<QLabel *>()) {
            if (lbl->text().contains(QStringLiteral("该歌单暂无曲目"))) {
                foundEmptyLabel = true;
                break;
            }
        }
        QVERIFY(foundEmptyLabel);
    }

    void removingLastQueueItemFromStageDoesNotCrash()
    {
        QWidget host;
        host.resize(1280, 800);
        auto *stage = new NowPlayingOverlay(nullptr, &host);
        stage->setGeometry(0, 0, 1280, 800);
        stage->showQueueTab(true);
        host.show();
        stage->show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));

        Track t;
        t.id = QStringLiteral("trk-q-1");
        t.filePath = QStringLiteral("C:/DemoMusic/q.mp3");
        t.title = QStringLiteral("Queue Track");
        t.artist = QStringLiteral("Artist");
        t.durationMs = 120000;

        stage->setQueue({t}, 0);
        QCoreApplication::processEvents();

        int removeEmitted = 0;
        QObject::connect(stage, &NowPlayingOverlay::removeQueueItemRequested,
                         stage, [&](int idx) {
                             QCOMPARE(idx, 0);
                             ++removeEmitted;
                             stage->setQueue({}, -1);
                         });

        auto *queueList = stage->findChild<QListWidget *>();
        QVERIFY(queueList != nullptr);
        QCOMPARE(queueList->count(), 1);

        QPushButton *rmBtn = nullptr;
        for (QPushButton *btn : queueList->findChildren<QPushButton *>()) {
            if (btn->text() == QStringLiteral("×")) {
                rmBtn = btn;
                break;
            }
        }
        QVERIFY(rmBtn != nullptr);
        rmBtn->click();
        QCoreApplication::processEvents();

        QCOMPARE(removeEmitted, 1);
        QCOMPARE(queueList->count(), 0);
    }
};

QTEST_MAIN(UiGeometryTest)

#include "test_ui.moc"
