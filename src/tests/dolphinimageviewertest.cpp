#include "dolphinimageviewer.h"
#include "dolphin_generalsettings.h"
#include "settings/viewer/viewersettingspage.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KIO/FileUndoManager>
#include <KIO/ListJob>
#include <KMessageWidget>
#include <KParts/ReadOnlyPart>
#include <KSharedConfig>

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QGraphicsWidget>
#include <QImage>
#include <QImageReader>
#include <QMimeDatabase>
#include <QPainter>
#include <QScreen>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QTreeWidget>
#include <QWheelEvent>

class DolphinImageViewerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        if (!DolphinImageViewer::supportsMimeType(QStringLiteral("image/png"))) {
            QSKIP("Gwenview's image KPart is not installed.");
        }
    }

    void init()
    {
        GeneralSettings::setImageViewerOpenFullscreen(false);
        GeneralSettings::setImageViewerEnlargeSmallerImages(false);
        GeneralSettings::setImageViewerKeepZoomAndPosition(true);
        GeneralSettings::self()->save();
        KConfigGroup shortcuts(KSharedConfig::openConfig(QStringLiteral("dolphinplusrc")), QStringLiteral("ImageViewer Shortcuts"));
        shortcuts.deleteGroup();
        shortcuts.sync();
    }

    void testTrashImage()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("first.png")));
        const QUrl middle = QUrl::fromLocalFile(directory.filePath(QStringLiteral("middle.png")));
        const QUrl last = QUrl::fromLocalFile(directory.filePath(QStringLiteral("last.png")));
        for (const QUrl &url : {first, middle, last}) {
            QVERIFY(image.save(url.toLocalFile()));
        }
        const QUrl folder = QUrl::fromLocalFile(directory.path());
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({first, middle, last}, middle, folder));
        viewer.show();
        QSignalSpy returned(&viewer, &DolphinImageViewer::returnToFileRequested);
        QSignalSpy recorded(KIO::FileUndoManager::self(), &KIO::FileUndoManager::jobRecordingFinished);
        auto *trash = viewer.actionCollection()->action(QStringLiteral("viewer_trash"));
        auto *next = viewer.actionCollection()->action(QStringLiteral("viewer_next"));
        auto *previous = viewer.actionCollection()->action(QStringLiteral("viewer_previous"));
        QCOMPARE(trash->shortcut(), QKeySequence(Qt::Key_Delete));
        QVERIFY(!trash->autoRepeat());
        viewer.activateWindow();
        QTRY_VERIFY(viewer.isActiveWindow());
        QTest::keyClick(&viewer, Qt::Key_Delete);
        QVERIFY(!trash->isEnabled());
        QVERIFY(!next->isEnabled());
        QVERIFY(!previous->isEnabled());
        QVERIFY(!viewer.close());
        QVERIFY(!viewer.setImages({first}, first, folder));
        trash->trigger();
        next->trigger();
        QTRY_COMPARE(viewer.currentUrl(), last);
        QVERIFY(!QFileInfo::exists(middle.toLocalFile()));
        QVERIFY(QFileInfo::exists(first.toLocalFile()));
        QVERIFY(QFileInfo::exists(last.toLocalFile()));
        QTRY_COMPARE(recorded.count(), 1);
        const QString trashFiles = qEnvironmentVariable("XDG_DATA_HOME", QDir::homePath() + QStringLiteral("/.local/share")) + QStringLiteral("/Trash/files/");
        QCOMPARE(QImage(trashFiles + QStringLiteral("middle.png")), image);
        QVERIFY(trash->isEnabled());
        previous->trigger();
        QCOMPARE(viewer.currentUrl(), first);
        next->trigger();
        QCOMPARE(viewer.currentUrl(), last);
        trash->trigger();
        QTRY_COMPARE(viewer.currentUrl(), first);
        QVERIFY(!QFileInfo::exists(last.toLocalFile()));
        QCOMPARE(QImage(trashFiles + QStringLiteral("last.png")), image);
        QCOMPARE(returned.count(), 0);
        trash->trigger();
        QTRY_COMPARE(returned.count(), 1);
        QVERIFY(viewer.currentUrl().isEmpty());
        QCOMPARE(returned.first().at(0).toUrl(), QUrl());
        QCOMPARE(returned.first().at(1).toUrl(), folder);
        QVERIFY(!viewer.isVisible());
        QVERIFY(!QFileInfo::exists(first.toLocalFile()));
        QCOMPARE(QImage(trashFiles + QStringLiteral("first.png")), image);
        QCOMPARE(recorded.count(), 3);
        QSignalSpy undone(KIO::FileUndoManager::self(), &KIO::FileUndoManager::undoJobFinished);
        KIO::FileUndoManager::self()->undo();
        QTRY_COMPARE(undone.count(), 1);
        QCOMPARE(QImage(first.toLocalFile()), image);
    }

    void testTrashFailure()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QUrl url = QUrl::fromLocalFile(directory.filePath(QStringLiteral("missing.png")));
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::green);
        QVERIFY(image.save(url.toLocalFile()));
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({url}, url, QUrl::fromLocalFile(directory.path())));
        auto *part = viewer.findChild<KParts::ReadOnlyPart *>();
        QSignalSpy loaded(part, QOverload<>::of(&KParts::ReadOnlyPart::completed));
        viewer.show();
        QTRY_VERIFY(!loaded.isEmpty());
        QVERIFY(QFile::remove(url.toLocalFile()));
        QSignalSpy returned(&viewer, &DolphinImageViewer::returnToFileRequested);
        auto *trash = viewer.actionCollection()->action(QStringLiteral("viewer_trash"));
        trash->trigger();
        QTRY_VERIFY(trash->isEnabled());
        QCOMPARE(viewer.currentUrl(), url);
        QCOMPARE(returned.count(), 0);
        QVERIFY(viewer.isVisible());
        auto *message = viewer.findChild<KMessageWidget *>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(message);
        QVERIFY(!message->isHidden());
        QCOMPARE(message->messageType(), KMessageWidget::Error);
        QVERIFY(message->text().contains(QStringLiteral("missing.png")));
        QVERIFY(!viewer.findChild<QTimer *>(QStringLiteral("viewer_navigation_message_timer"))->isActive());
    }

    void testExr()
    {
        const auto mimeType = QMimeDatabase().mimeTypeForFile(QStringLiteral("image.exr"), QMimeDatabase::MatchExtension);
        const bool hasDecoder = QImageReader::supportedMimeTypes().contains("image/x-exr");
        QCOMPARE(DolphinImageViewer::supportsMimeType(mimeType.name()), hasDecoder);
        if (!hasDecoder) {
            QSKIP("The OpenEXR image decoder is not installed.");
        }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QUrl imageUrl = QUrl::fromLocalFile(directory.filePath(QStringLiteral("image.exr")));
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(imageUrl.toLocalFile(), "exr"));
        QCOMPARE(QMimeDatabase().mimeTypeForFile(imageUrl.toLocalFile()).name(), mimeType.name());
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({imageUrl}, imageUrl));
        viewer.show();
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(viewer.rect().center()), QColor(Qt::red));
    }

    void testDisplayAndReturn()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::red);
        const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("first.png")));
        const QUrl second = QUrl::fromLocalFile(directory.filePath(QStringLiteral("second.png")));
        QVERIFY(image.save(first.toLocalFile()));
        image.fill(Qt::green);
        QVERIFY(image.save(second.toLocalFile()));

        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY2(viewer.errorString().isEmpty(), qPrintable(viewer.errorString()));
        QVERIFY(DolphinImageViewer::supportsMimeType(QStringLiteral("image/png")));
        QVERIFY(!DolphinImageViewer::supportsMimeType(QStringLiteral("text/plain")));
        auto *part = viewer.findChild<KParts::ReadOnlyPart *>();
        QVERIFY(part);
        QSignalSpy loaded(part, QOverload<>::of(&KParts::ReadOnlyPart::completed));
        QSignalSpy returned(&viewer, &DolphinImageViewer::returnToFileRequested);
        QVERIFY(viewer.setImages({second, first}, second));
        viewer.show();
        QTRY_VERIFY(!loaded.isEmpty());
        QCOMPARE(viewer.currentUrl(), second);
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(viewer.rect().center()), QColor(Qt::green));
        const QString screenshotDirectory = qEnvironmentVariable("DOLPHINPLUS_VIEWER_SCREENSHOT_DIR");
        for (const QSize &size : {QSize(1280, 800), QSize(480, 720)}) {
            viewer.resize(size);
            QTRY_COMPARE(viewer.grab().toImage().pixelColor(viewer.rect().center()), QColor(Qt::green));
            for (const QPoint &point :
                 {QPoint(10, 10), QPoint(size.width() - 10, 10), QPoint(10, size.height() - 10), QPoint(size.width() - 10, size.height() - 10)}) {
                QTRY_COMPARE(viewer.grab().toImage().pixelColor(point), QColor(Qt::black));
            }
            if (!screenshotDirectory.isEmpty()) {
                QVERIFY(QDir().mkpath(screenshotDirectory));
                QVERIFY(viewer.grab().save(screenshotDirectory + QStringLiteral("/viewer-%1x%2.png").arg(size.width()).arg(size.height())));
            }
        }

        auto *zoomIn = part->actionCollection()->action(QStringLiteral("view_zoom_in"));
        auto *actualSize = viewer.actionCollection()->action(QStringLiteral("viewer_actual_size"));
        auto *fit = viewer.actionCollection()->action(QStringLiteral("viewer_fit"));
        QVERIFY(zoomIn);
        QVERIFY(actualSize);
        QVERIFY(fit);
        QSignalSpy zoomed(zoomIn, &QAction::triggered);
        QSignalSpy actualSizeTriggered(actualSize, &QAction::triggered);
        QSignalSpy fitTriggered(fit, &QAction::triggered);
        QTest::keyClick(part->widget(), Qt::Key_1);
        QCOMPARE(actualSizeTriggered.count(), 1);
        QTest::keyClick(part->widget(), Qt::Key_0);
        QCOMPARE(fitTriggered.count(), 1);
        QWheelEvent zoomWheel(QPointF(40, 30), QPointF(40, 30), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(part->widget(), &zoomWheel);
        QCOMPARE(zoomed.count(), 1);
        QCOMPARE(viewer.currentUrl(), second);

        QWheelEvent halfStep(QPointF(40, 30), QPointF(40, 30), QPoint(), QPoint(0, -60), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(part->widget(), &halfStep);
        QCOMPARE(viewer.currentUrl(), second);
        QApplication::sendEvent(part->widget(), &halfStep);
        QCOMPARE(viewer.currentUrl(), first);
        QTest::keyClick(part->widget(), Qt::Key_Left);
        QCOMPARE(viewer.currentUrl(), second);
        QTest::keyClick(part->widget(), Qt::Key_Left);
        QCOMPARE(viewer.currentUrl(), second);
        QTest::keyClick(part->widget(), Qt::Key_Right);
        QCOMPARE(viewer.currentUrl(), first);
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(viewer.rect().center()), QColor(Qt::red));
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(QPoint(10, 10)), QColor(Qt::black));
        QTest::keyClick(part->widget(), Qt::Key_Right);
        QCOMPARE(viewer.currentUrl(), first);
        QTest::keyClick(part->widget(), Qt::Key_F11);
        QVERIFY(viewer.isFullScreen());
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(QPoint(10, 10)), QColor(Qt::black));
        QTest::keyClick(part->widget(), Qt::Key_F11);
        QVERIFY(!viewer.isFullScreen());
        QTest::keyClick(part->widget(), Qt::Key_Return);
        QCOMPARE(returned.count(), 1);
        QCOMPARE(returned.first().first().toUrl(), first);
        QVERIFY(!viewer.isVisible());
    }

    void testDoubleClickReturns_data()
    {
        QTest::addColumn<bool>("fullscreen");
        QTest::addColumn<bool>("background");
        QTest::newRow("windowed-image") << false << false;
        QTest::newRow("windowed-background") << false << true;
        QTest::newRow("fullscreen-image") << true << false;
        QTest::newRow("fullscreen-background") << true << true;
    }

    void testDoubleClickReturns()
    {
        QFETCH(bool, fullscreen);
        QFETCH(bool, background);
        QTemporaryDir directory;
        const QUrl imageUrl = QUrl::fromLocalFile(directory.filePath(QStringLiteral("image.png")));
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(imageUrl.toLocalFile()));
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({imageUrl}, imageUrl, imageUrl.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash)));
        viewer.showViewer();
        if (fullscreen) {
            viewer.actionCollection()->action(QStringLiteral("viewer_fullscreen"))->trigger();
        }
        QTRY_VERIFY(viewer.isActiveWindow());
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(viewer.rect().center()), QColor(Qt::red));
        auto *graphicsView = viewer.findChild<QGraphicsView *>();
        QVERIFY(graphicsView);
        auto *viewport = graphicsView->viewport();
        const QPoint position = background ? QPoint(10, 10) : viewport->rect().center();
        QSignalSpy returned(&viewer, &DolphinImageViewer::returnToFileRequested);
        QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, position);
        QVERIFY(viewer.isVisible());
        QCOMPARE(returned.count(), 0);
        QTest::mouseDClick(viewport, Qt::LeftButton, Qt::NoModifier, position);
        QTRY_VERIFY(!viewer.isVisible());
        QCOMPARE(returned.count(), 1);
        QCOMPARE(returned.first().at(0).toUrl(), imageUrl);
        QCOMPARE(returned.first().at(1).toUrl(), imageUrl.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash));
    }

    void testFirstAndLastImage()
    {
        QTemporaryDir directory;
        const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("first.png")));
        const QUrl last = QUrl::fromLocalFile(directory.filePath(QStringLiteral("last.png")));
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QVERIFY(image.save(first.toLocalFile()));
        QVERIFY(image.save(last.toLocalFile()));
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({first, last}, first));
        viewer.showViewer();
        QTRY_VERIFY(viewer.isActiveWindow());
        QTest::keyClick(&viewer, Qt::Key_End);
        QCOMPARE(viewer.currentUrl(), last);
        QTest::keyClick(&viewer, Qt::Key_Home);
        QCOMPARE(viewer.currentUrl(), first);
        QCOMPARE(viewer.actionCollection()->action(QStringLiteral("viewer_first"))->shortcuts(), QList<QKeySequence>{QKeySequence(Qt::Key_Home)});
        QCOMPARE(viewer.actionCollection()->action(QStringLiteral("viewer_last"))->shortcuts(), QList<QKeySequence>{QKeySequence(Qt::Key_End)});
        ViewerSettingsPage preferences;
        auto *actions = preferences.findChild<KActionCollection *>();
        actions->action(QStringLiteral("viewer_first"))->setShortcuts({QKeySequence(Qt::Key_F)});
        actions->action(QStringLiteral("viewer_last"))->setShortcuts({QKeySequence(Qt::Key_L)});
        preferences.applySettings();
        QTest::keyClick(&viewer, Qt::Key_End);
        QCOMPARE(viewer.currentUrl(), first);
        QTest::keyClick(&viewer, Qt::Key_L);
        QCOMPARE(viewer.currentUrl(), last);
        QTest::keyClick(&viewer, Qt::Key_Home);
        QCOMPARE(viewer.currentUrl(), last);
        QTest::keyClick(&viewer, Qt::Key_F);
        QCOMPARE(viewer.currentUrl(), first);
    }

    void testFolderNotificationOverlay_data()
    {
        QTest::addColumn<bool>("fullscreen");
        QTest::newRow("windowed") << false;
        QTest::newRow("fullscreen") << true;
    }

    void testFolderNotificationOverlay()
    {
        QFETCH(bool, fullscreen);
        QTemporaryDir directory;
        QDir root(directory.path());
        QVERIFY(root.mkdir(QStringLiteral("folder 1")));
        QVERIFY(root.mkdir(QStringLiteral("folder 2")));
        QImage image(800, 600, QImage::Format_RGB32);
        image.fill(Qt::cyan);
        const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("folder 1/image.png")));
        const QUrl second = QUrl::fromLocalFile(directory.filePath(QStringLiteral("folder 2/image.png")));
        QVERIFY(image.save(first.toLocalFile()));
        QVERIFY(image.save(second.toLocalFile()));

        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({first}, first, first.adjusted(QUrl::RemoveFilename)));
        viewer.resize(640, 480);
        viewer.showViewer();
        if (fullscreen) {
            viewer.actionCollection()->action(QStringLiteral("viewer_fullscreen"))->trigger();
            QTRY_COMPARE(viewer.size(), viewer.screen()->geometry().size());
        }
        auto *part = viewer.findChild<KParts::ReadOnlyPart *>();
        QVERIFY(part);
        QTRY_VERIFY(part->widget()->isVisible());
        QTRY_COMPARE(part->widget()->size(), viewer.size());
        const QRect imageGeometry = part->widget()->geometry();
        auto *message = viewer.findChild<KMessageWidget *>(QString(), Qt::FindDirectChildrenOnly);
        auto *timer = viewer.findChild<QTimer *>(QStringLiteral("viewer_navigation_message_timer"));
        QVERIFY(message);
        QVERIFY(timer);
        auto *next = viewer.actionCollection()->action(QStringLiteral("viewer_next"));
        auto *previousFolder = viewer.actionCollection()->action(QStringLiteral("viewer_previous_sibling"));
        next->trigger();
        QTRY_COMPARE(viewer.currentUrl(), second);
        QVERIFY(message->isVisible());
        QVERIFY(!message->isCloseButtonVisible());
        QCOMPARE(part->widget()->geometry(), imageGeometry);
        QVERIFY(viewer.rect().contains(message->geometry()));
        QCOMPARE(timer->interval(), 3000);
        QVERIFY(timer->isActive());

        QTimer::singleShot(1000, previousFolder, &QAction::trigger);
        QTRY_COMPARE(viewer.currentUrl(), first);
        QCOMPARE(message->text(), QStringLiteral("Now viewing folder: folder 1"));
        QElapsedTimer elapsed;
        elapsed.start();
        QTRY_VERIFY_WITH_TIMEOUT(message->isHidden(), 4000);
        QVERIFY(elapsed.elapsed() >= 2800);
        QCOMPARE(part->widget()->geometry(), imageGeometry);
    }

    void testSiblingImageNavigation_data()
    {
        QTest::addColumn<bool>("useSymlink");
        QTest::newRow("directories") << false;
        QTest::newRow("symlink-to-external-directory") << true;
    }

    void testSiblingImageNavigation()
    {
        QFETCH(bool, useSymlink);
        QTemporaryDir directory;
        QTemporaryDir external;
        QDir root(directory.path());
        for (const QString &name :
             {QStringLiteral("Folder 1"), QStringLiteral("folder 2"), QStringLiteral("Folder 3"), QStringLiteral("Folder 10 #%"), QStringLiteral(".hidden")}) {
            if (useSymlink && name == QLatin1String("Folder 10 #%")) {
                QVERIFY(QFile::link(external.path(), directory.filePath(name)));
            } else {
                QVERIFY(root.mkdir(name));
            }
        }
        QVERIFY(root.mkpath(QStringLiteral("Folder 3/nested")));
        QFile textFile(directory.filePath(QStringLiteral("Folder 3/notes.txt")));
        QVERIFY(textFile.open(QIODevice::WriteOnly));
        QCOMPARE(textFile.write("not an image"), 12);
        textFile.close();
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::cyan);
        const auto imageUrl = [&directory, &image](const QString &path) {
            const QString filename = directory.filePath(path);
            return image.save(filename) ? QUrl::fromLocalFile(filename) : QUrl();
        };
        const QUrl first = imageUrl(QStringLiteral("Folder 1/image.png"));
        const QUrl middleFirst = imageUrl(QStringLiteral("folder 2/image 2.png"));
        const QUrl middleLast = imageUrl(QStringLiteral("folder 2/image 10.png"));
        const QUrl last = imageUrl(QStringLiteral("Folder 10 #%/image.png"));
        QVERIFY(!imageUrl(QStringLiteral(".hidden/image.png")).isEmpty());
        QVERIFY(!imageUrl(QStringLiteral("Folder 3/.hidden.png")).isEmpty());
        QVERIFY(!imageUrl(QStringLiteral("Folder 3/nested/image.png")).isEmpty());
        QVERIFY(!first.isEmpty());
        QVERIFY(!middleFirst.isEmpty());
        QVERIFY(!middleLast.isEmpty());
        QVERIFY(!last.isEmpty());
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({first}, first, first.adjusted(QUrl::RemoveFilename)));
        auto *message = viewer.findChild<KMessageWidget *>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(message);
        QVERIFY(message->isHidden());
        auto *next = viewer.actionCollection()->action(QStringLiteral("viewer_next"));
        auto *previous = viewer.actionCollection()->action(QStringLiteral("viewer_previous"));
        auto *nextFolder = viewer.actionCollection()->action(QStringLiteral("viewer_next_sibling"));
        auto *previousFolder = viewer.actionCollection()->action(QStringLiteral("viewer_previous_sibling"));
        QVERIFY(nextFolder->shortcuts().isEmpty());
        QVERIFY(previousFolder->shortcuts().isEmpty());
        next->trigger();
        QVERIFY(!next->isEnabled());
        QVERIFY(!nextFolder->isEnabled());
        next->trigger();
        QTRY_COMPARE(viewer.currentUrl(), middleFirst);
        QVERIFY(!message->isHidden());
        QCOMPARE(message->messageType(), KMessageWidget::Information);
        QCOMPARE(message->text(), QStringLiteral("Now viewing folder: folder 2"));
        next->trigger();
        QCOMPARE(viewer.currentUrl(), middleLast);
        QVERIFY(message->isHidden());
        next->trigger();
        QTRY_COMPARE(viewer.currentUrl(), last);
        QVERIFY(!message->isHidden());
        QCOMPARE(message->text(), QStringLiteral("Now viewing folder: Folder 10 #%"));
        previous->trigger();
        QTRY_COMPARE(viewer.currentUrl(), middleLast);
        QVERIFY(!message->isHidden());
        QCOMPARE(message->text(), QStringLiteral("Now viewing folder: folder 2"));
        previousFolder->trigger();
        QTRY_COMPARE(viewer.currentUrl(), first);
        QVERIFY(!message->isHidden());
        QCOMPARE(message->text(), QStringLiteral("Now viewing folder: Folder 1"));
        nextFolder->trigger();
        QTRY_COMPARE(viewer.currentUrl(), middleFirst);
        QVERIFY(!message->isHidden());
        QCOMPARE(message->text(), QStringLiteral("Now viewing folder: folder 2"));
        nextFolder->trigger();
        QTRY_COMPARE(viewer.currentUrl(), last);
        next->trigger();
        QTRY_VERIFY(next->isEnabled());
        QCOMPARE(viewer.currentUrl(), last);
        QVERIFY(!message->isHidden());
        QCOMPARE(message->text(), QStringLiteral("No further sibling folder with supported images."));
        ViewerSettingsPage preferences;
        auto *actions = preferences.findChild<KActionCollection *>();
        actions->action(QStringLiteral("viewer_previous_sibling"))->setShortcuts({QKeySequence(Qt::Key_P)});
        actions->action(QStringLiteral("viewer_next_sibling"))->setShortcuts({QKeySequence(Qt::Key_N)});
        preferences.applySettings();
        ViewerSettingsPage reopened;
        QCOMPARE(reopened.findChild<KActionCollection *>()->action(QStringLiteral("viewer_previous_sibling"))->shortcuts(),
                 QList<QKeySequence>{QKeySequence(Qt::Key_P)});
        QCOMPARE(reopened.findChild<KActionCollection *>()->action(QStringLiteral("viewer_next_sibling"))->shortcuts(),
                 QList<QKeySequence>{QKeySequence(Qt::Key_N)});
        viewer.showViewer();
        QTRY_VERIFY(viewer.isActiveWindow());
        QTest::keyClick(&viewer, Qt::Key_P);
        QTRY_COMPARE(viewer.currentUrl(), middleFirst);
        QTest::keyClick(&viewer, Qt::Key_N);
        QTRY_COMPARE(viewer.currentUrl(), last);
        QTest::keyClick(&viewer, Qt::Key_P);
        QTRY_COMPARE(viewer.currentUrl(), middleFirst);
        previous->trigger();
        QTRY_COMPARE(viewer.currentUrl(), first);
        previous->trigger();
        QTRY_VERIFY(previous->isEnabled());
        QCOMPARE(viewer.currentUrl(), first);
        next->trigger();
        viewer.actionCollection()->action(QStringLiteral("viewer_first"))->trigger();
        QTRY_VERIFY(viewer.findChildren<KIO::ListJob *>().isEmpty());
        QCOMPARE(viewer.currentUrl(), first);
        next->trigger();
        QVERIFY(viewer.setImages({last}, last, last.adjusted(QUrl::RemoveFilename)));
        QTRY_VERIFY(viewer.findChildren<KIO::ListJob *>().isEmpty());
        QCOMPARE(viewer.currentUrl(), last);
        QVERIFY(viewer.setImages({first}, first, first.adjusted(QUrl::RemoveFilename)));
        next->trigger();
        QSignalSpy returned(&viewer, &DolphinImageViewer::returnToFileRequested);
        viewer.close();
        QTRY_VERIFY(viewer.findChildren<KIO::ListJob *>().isEmpty());
        QCOMPARE(returned.count(), 1);
        QCOMPARE(returned.first().at(0).toUrl(), first);
        QCOMPARE(returned.first().at(1).toUrl(), first.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash));
    }

    void testOverviewHiddenInFit()
    {
        GeneralSettings::setImageViewerKeepZoomAndPosition(false);
        QTemporaryDir directory;
        const QUrl imageUrl = QUrl::fromLocalFile(directory.filePath(QStringLiteral("portrait.png")));
        const QUrl nextUrl = QUrl::fromLocalFile(directory.filePath(QStringLiteral("next.png")));
        QImage image(1600, 2400, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(imageUrl.toLocalFile()));
        QVERIFY(image.save(nextUrl.toLocalFile()));
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        viewer.resize(640, 480);
        QVERIFY(viewer.setImages({imageUrl}, imageUrl));
        viewer.showViewer();
        QTRY_VERIFY(viewer.isActiveWindow());
        auto *part = viewer.findChild<KParts::ReadOnlyPart *>();
        auto *graphicsView = qobject_cast<QGraphicsView *>(part->widget());
        QVERIFY(graphicsView);
        const auto findOverview = [graphicsView]() -> QGraphicsObject * {
            for (auto *item : graphicsView->scene()->items()) {
                if (auto *object = item->toGraphicsObject(); object && object->inherits("Gwenview::BirdEyeView")) {
                    return object;
                }
            }
            return nullptr;
        };
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(viewer.rect().center()), QColor(Qt::red));
        QTRY_VERIFY(findOverview());
        auto *overview = findOverview();
        QTRY_VERIFY(!overview->isVisible());
        viewer.actionCollection()->action(QStringLiteral("viewer_actual_size"))->trigger();
        QTRY_VERIFY(overview->isVisible() && overview->opacity() > 0);
        viewer.actionCollection()->action(QStringLiteral("viewer_fit"))->trigger();
        QVERIFY(!overview->isVisible());
        QTest::mouseMove(graphicsView->viewport(), QPoint(500, 300));
        QVERIFY(!overview->isVisible());
        viewer.resize(480, 720);
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(QPoint(20, 360)), QColor(Qt::red));
        QTRY_VERIFY(viewer.actionCollection()->action(QStringLiteral("viewer_fit"))->isChecked());
        QVERIFY(!overview->isVisible());
        viewer.actionCollection()->action(QStringLiteral("viewer_zoom_in"))->trigger();
        QTRY_VERIFY(overview->isVisible() && overview->opacity() > 0);
        QVERIFY(viewer.setImages({imageUrl}, imageUrl));
        QVERIFY(!overview->isVisible());
        viewer.actionCollection()->action(QStringLiteral("viewer_actual_size"))->trigger();
        QTRY_VERIFY(overview->isVisible() && overview->opacity() > 0);
        QVERIFY(viewer.setImages({nextUrl}, nextUrl));
        QVERIFY(findOverview());
        QVERIFY(!findOverview()->isVisible());
    }

    void testFullscreenCursorIdle()
    {
        QTemporaryDir directory;
        const QUrl imageUrl = QUrl::fromLocalFile(directory.filePath(QStringLiteral("image.png")));
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(imageUrl.toLocalFile()));
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({imageUrl}, imageUrl));
        viewer.showViewer();
        QTRY_VERIFY(viewer.isActiveWindow());
        auto *part = viewer.findChild<KParts::ReadOnlyPart *>();
        auto *graphicsView = qobject_cast<QGraphicsView *>(part->widget());
        QVERIFY(graphicsView);
        auto *viewport = graphicsView->viewport();
        auto *timer = viewer.findChild<QTimer *>(QStringLiteral("viewer_cursor_hide_timer"));
        QVERIFY(timer);
        QCOMPARE(timer->interval(), 2000);
        QTest::mouseMove(viewport, QPoint(10, 10));
        QVERIFY(!timer->isActive());
        QVERIFY(viewport->cursor().shape() != Qt::BlankCursor);
        viewer.actionCollection()->action(QStringLiteral("viewer_fullscreen"))->trigger();
        QTRY_VERIFY(viewer.isFullScreen() && viewer.isActiveWindow());
        QElapsedTimer idle;
        idle.start();
        QTest::mouseMove(viewport, QPoint(20, 20));
        QVERIFY(timer->isActive());
        QTRY_COMPARE_WITH_TIMEOUT(viewport->cursor().shape(), Qt::BlankCursor, 3500);
        QVERIFY(idle.elapsed() >= 2000);
        QVERIFY(!QApplication::overrideCursor());
        viewport->setCursor(Qt::CrossCursor);
        QCOMPARE(viewport->cursor().shape(), Qt::BlankCursor);
        QWidget otherWindow;
        QVERIFY(otherWindow.cursor().shape() != Qt::BlankCursor);
        QTest::mouseMove(viewport, QPoint(30, 30));
        QVERIFY(viewport->cursor().shape() != Qt::BlankCursor);
        QVERIFY(timer->isActive());
        QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(30, 30));
        QVERIFY(!timer->isActive());
        QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, QPoint(30, 30));
        QVERIFY(timer->isActive());
        QTRY_COMPARE_WITH_TIMEOUT(viewport->cursor().shape(), Qt::BlankCursor, 3500);
        viewer.showNormal();
        QVERIFY(viewport->cursor().shape() != Qt::BlankCursor);
        QVERIFY(!timer->isActive());
        viewer.showFullScreen();
        QTRY_VERIFY(viewer.isActiveWindow());
        QTest::mouseMove(viewport, QPoint(40, 40));
        QVERIFY(timer->isActive());
        QDialog dialog(&viewer);
        dialog.setModal(true);
        dialog.show();
        dialog.activateWindow();
        QTRY_VERIFY(dialog.isActiveWindow());
        QVERIFY(viewport->cursor().shape() != Qt::BlankCursor);
        QVERIFY(!timer->isActive());
        QVERIFY(dialog.cursor().shape() != Qt::BlankCursor);
        dialog.close();
        viewer.showViewer();
        QTRY_VERIFY(viewer.isActiveWindow());
        QTest::mouseMove(viewport, QPoint(50, 50));
        QVERIFY(timer->isActive());
        viewer.close();
        QVERIFY(!timer->isActive());
        QVERIFY(viewport->cursor().shape() != Qt::BlankCursor);
    }

    void testKeepZoomAndPosition_data()
    {
        QTest::addColumn<QSize>("secondSize");
        QTest::addColumn<bool>("keepZoomAndPosition");
        QTest::addColumn<qreal>("zoom");
        QTest::newRow("same-size") << QSize(1600, 1200) << true << 2.0;
        QTest::newRow("different-size") << QSize(3200, 2400) << true << 2.0;
        QTest::newRow("portrait") << QSize(1200, 2400) << true << 2.0;
        QTest::newRow("actual-size") << QSize(3200, 2400) << true << 1.0;
        QTest::newRow("fit") << QSize(3200, 2400) << true << 0.0;
        QTest::newRow("reset-to-fit") << QSize(3200, 2400) << false << 2.0;
    }

    void testKeepZoomAndPosition()
    {
        QFETCH(QSize, secondSize);
        QFETCH(bool, keepZoomAndPosition);
        QFETCH(qreal, zoom);
        GeneralSettings::setImageViewerKeepZoomAndPosition(keepZoomAndPosition);
        QTemporaryDir directory;
        const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("first.png")));
        const QUrl second = QUrl::fromLocalFile(directory.filePath(QStringLiteral("second.png")));
        QImage image(1600, 1200, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(first.toLocalFile()));
        image = QImage(secondSize, QImage::Format_RGB32);
        image.fill(Qt::green);
        {
            QPainter painter(&image);
            painter.fillRect(0, qRound(secondSize.height() * 0.55), secondSize.width(), secondSize.height(), Qt::blue);
        }
        QVERIFY(image.save(second.toLocalFile()));
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({first, second}, first));
        viewer.resize(640, 480);
        viewer.showViewer();
        const auto centerColor = [&viewer]() {
            const QImage screenshot = viewer.grab().toImage();
            return screenshot.pixelColor(screenshot.rect().center());
        };
        QTRY_COMPARE(centerColor(), QColor(Qt::red));
        auto *graphicsView = viewer.findChild<QGraphicsView *>();
        QVERIFY(graphicsView);
        QGraphicsObject *controller = nullptr;
        for (auto *item : graphicsView->scene()->items()) {
            auto *object = item->toGraphicsObject();
            if (!object) {
                continue;
            }
            if (object->inherits("Gwenview::DocumentView")) {
                controller = object;
            }
        }
        QVERIFY(controller);
        QVERIFY(controller->setProperty("zoom", zoom > 0 ? zoom : 2.0));
        if (zoom > 0) {
            QCOMPARE(controller->property("zoom").toDouble(), zoom);
            QVERIFY(controller->setProperty("position", QPoint(800, 1600)));
        } else {
            viewer.actionCollection()->action(QStringLiteral("viewer_fit"))->trigger();
        }
        const QPoint position = controller->property("position").toPoint();
        if (zoom > 0) {
            QVERIFY(position.y() > 0);
        }
        const QSizeF viewportSize = controller->property("size").toSizeF();
        const QPoint expectedPosition(qRound((position.x() + viewportSize.width() / 2) * secondSize.width() / 1600.0 - viewportSize.width() / 2),
                                      qRound((position.y() + viewportSize.height() / 2) * secondSize.height() / 1200.0 - viewportSize.height() / 2));
        viewer.actionCollection()->action(QStringLiteral("viewer_next"))->trigger();
        QTRY_COMPARE(centerColor(), QColor(keepZoomAndPosition && zoom > 0 ? Qt::blue : Qt::green));
        if (keepZoomAndPosition && zoom > 0) {
            QCOMPARE(controller->property("zoom").toDouble(), zoom);
            QCOMPARE(controller->property("position").toPoint(), expectedPosition);
            QCOMPARE(viewer.actionCollection()->action(QStringLiteral("viewer_actual_size"))->isChecked(), zoom == 1.0);
        } else {
            QVERIFY(viewer.actionCollection()->action(QStringLiteral("viewer_fit"))->isChecked());
            QVERIFY(controller->property("zoom").toDouble() < 1.0);
        }
        viewer.actionCollection()->action(QStringLiteral("viewer_previous"))->trigger();
        QTRY_COMPARE(centerColor(), QColor(Qt::red));
        if (keepZoomAndPosition && zoom > 0) {
            QCOMPARE(controller->property("zoom").toDouble(), zoom);
            QCOMPARE(controller->property("position").toPoint(), position);
        }
    }

    void testZoomModesAreExclusive()
    {
        QTemporaryDir directory;
        const QUrl imageUrl = QUrl::fromLocalFile(directory.filePath(QStringLiteral("small.png")));
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(imageUrl.toLocalFile()));
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({imageUrl}, imageUrl));
        viewer.show();
        auto *part = viewer.findChild<KParts::ReadOnlyPart *>();
        QVERIFY(part);
        auto *actualSize = viewer.actionCollection()->action(QStringLiteral("viewer_actual_size"));
        auto *fit = viewer.actionCollection()->action(QStringLiteral("viewer_fit"));
        QVERIFY(actualSize);
        QVERIFY(fit);
        QTRY_VERIFY(actualSize->isEnabled());
        actualSize->trigger();
        QTRY_VERIFY(actualSize->isChecked());
        fit->trigger();
        QTRY_VERIFY(fit->isChecked());
        QVERIFY(!actualSize->isChecked());
        fit->trigger();
        QVERIFY(fit->isChecked());
        QVERIFY(!actualSize->isChecked());
        actualSize->trigger();
        actualSize->trigger();
        QVERIFY(actualSize->isChecked());
        QVERIFY(!fit->isChecked());
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(viewer.rect().center()), QColor(Qt::red));
        QVERIFY(viewer.setImages({imageUrl}, imageUrl));
        fit->trigger();
        QVERIFY(fit->isChecked());
        QVERIFY(!actualSize->isChecked());
    }

    void testFitPreferencesAndShortcuts()
    {
        QTemporaryDir directory;
        const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("small.png")));
        const QUrl second = QUrl::fromLocalFile(directory.filePath(QStringLiteral("large.png")));
        QImage small(80, 60, QImage::Format_RGB32);
        small.fill(Qt::green);
        QVERIFY(small.save(first.toLocalFile()));
        QImage large(1600, 1200, QImage::Format_RGB32);
        large.fill(Qt::red);
        QVERIFY(large.save(second.toLocalFile()));
        DolphinImageViewer viewer;
        viewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(viewer.setImages({first, second}, first));
        viewer.resize(640, 480);
        viewer.showViewer();
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(viewer.rect().center()), QColor(Qt::green));
        const QPoint outerPoint(100, 100);
        QVERIFY(viewer.grab().toImage().pixelColor(outerPoint) != QColor(Qt::green));

        ViewerSettingsPage preferences;
        auto *fullscreen = preferences.findChild<QCheckBox *>(QStringLiteral("viewer_open_fullscreen"));
        auto *fitPolicy = preferences.findChild<QComboBox *>(QStringLiteral("viewer_fit_policy"));
        auto *keepZoomAndPosition = preferences.findChild<QCheckBox *>(QStringLiteral("viewer_keep_zoom_position"));
        auto *actions = preferences.findChild<KActionCollection *>();
        QVERIFY(fullscreen);
        QVERIFY(fitPolicy);
        QVERIFY(keepZoomAndPosition);
        QVERIFY(keepZoomAndPosition->isChecked());
        QVERIFY(actions);
        fitPolicy->setCurrentIndex(1);
        fullscreen->setChecked(true);
        keepZoomAndPosition->setChecked(false);
        actions->action(QStringLiteral("viewer_next"))->setShortcuts({QKeySequence(Qt::Key_N)});
        preferences.applySettings();
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(outerPoint), QColor(Qt::green));
        QVERIFY(viewer.actionCollection()->action(QStringLiteral("viewer_fit"))->isChecked());
        QVERIFY(!viewer.actionCollection()->action(QStringLiteral("viewer_actual_size"))->isChecked());
        viewer.resize(800, 600);
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(QPoint(720, 300)), QColor(Qt::green));

        QTest::keyClick(&viewer, Qt::Key_Right);
        QCOMPARE(viewer.currentUrl(), first);
        QTest::keyClick(&viewer, Qt::Key_N);
        QCOMPARE(viewer.currentUrl(), second);
        QTRY_COMPARE(viewer.grab().toImage().pixelColor(viewer.rect().center()), QColor(Qt::red));

        ViewerSettingsPage reopened;
        QVERIFY(!reopened.findChild<QCheckBox *>(QStringLiteral("viewer_keep_zoom_position"))->isChecked());
        QVERIFY(reopened.findChild<QCheckBox *>(QStringLiteral("viewer_open_fullscreen"))->isChecked());
        QCOMPARE(reopened.findChild<QComboBox *>(QStringLiteral("viewer_fit_policy"))->currentIndex(), 1);
        QCOMPARE(reopened.findChild<KActionCollection *>()->action(QStringLiteral("viewer_next"))->shortcuts(), QList<QKeySequence>{QKeySequence(Qt::Key_N)});
        DolphinImageViewer nextViewer;
        nextViewer.setAttribute(Qt::WA_DeleteOnClose, false);
        QVERIFY(nextViewer.setImages({first}, first));
        nextViewer.showViewer();
        QVERIFY(nextViewer.isFullScreen());
        nextViewer.close();

        preferences.restoreDefaults();
        preferences.applySettings();
        QVERIFY(GeneralSettings::imageViewerKeepZoomAndPosition());
        QVERIFY(!GeneralSettings::imageViewerOpenFullscreen());
        QVERIFY(!GeneralSettings::imageViewerEnlargeSmallerImages());
        QCOMPARE(viewer.actionCollection()->action(QStringLiteral("viewer_next"))->shortcuts(), QList<QKeySequence>{QKeySequence(Qt::Key_Right)});
    }

    void testPreferencesIsolationAndCancel()
    {
        const QString gwenviewPath = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/gwenviewrc");
        const QByteArray original("[ImageView]\nEnlargeSmallerImages=true\nApplyExifOrientation=true\n");
        QFile gwenviewConfig(gwenviewPath);
        QVERIFY(gwenviewConfig.open(QIODevice::WriteOnly));
        QCOMPARE(gwenviewConfig.write(original), original.size());
        gwenviewConfig.close();
        {
            ViewerSettingsPage preferences;
            preferences.resize(700, 560);
            preferences.show();
            auto *tree = preferences.findChild<QTreeWidget *>();
            QVERIFY(tree);
            QTRY_VERIFY(tree->topLevelItemCount() > 0);
            const QString screenshots = qEnvironmentVariable("DOLPHINPLUS_VIEWER_SCREENSHOT_DIR");
            if (!screenshots.isEmpty()) {
                QVERIFY(QDir().mkpath(screenshots));
                QVERIFY(preferences.grab().save(screenshots + QStringLiteral("/viewer-preferences.png")));
            }
            preferences.findChild<QCheckBox *>(QStringLiteral("viewer_open_fullscreen"))->setChecked(true);
            preferences.findChild<QCheckBox *>(QStringLiteral("viewer_keep_zoom_position"))->setChecked(false);
            preferences.findChild<QComboBox *>(QStringLiteral("viewer_fit_policy"))->setCurrentIndex(1);
            preferences.findChild<KActionCollection *>()->action(QStringLiteral("viewer_next"))->setShortcuts({QKeySequence(Qt::Key_N)});
        }
        QVERIFY(!GeneralSettings::imageViewerOpenFullscreen());
        QVERIFY(!GeneralSettings::imageViewerEnlargeSmallerImages());
        ViewerSettingsPage preferences;
        QVERIFY(GeneralSettings::imageViewerKeepZoomAndPosition());
        QCOMPARE(preferences.findChild<KActionCollection *>()->action(QStringLiteral("viewer_next"))->shortcuts(),
                 QList<QKeySequence>{QKeySequence(Qt::Key_Right)});
        preferences.findChild<QComboBox *>(QStringLiteral("viewer_fit_policy"))->setCurrentIndex(1);
        preferences.applySettings();
        QVERIFY(gwenviewConfig.open(QIODevice::ReadOnly));
        QCOMPARE(gwenviewConfig.readAll(), original);
        preferences.restoreDefaults();
        preferences.applySettings();
    }

    void testMissingImageAndOwnerLifetime()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QUrl valid = QUrl::fromLocalFile(directory.filePath(QStringLiteral("valid.png")));
        const QUrl missing = QUrl::fromLocalFile(directory.filePath(QStringLiteral("missing.png")));
        const QUrl corrupt = QUrl::fromLocalFile(directory.filePath(QStringLiteral("corrupt.png")));
        QImage image(80, 60, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QVERIFY(image.save(valid.toLocalFile()));
        QFile corruptFile(corrupt.toLocalFile());
        QVERIFY(corruptFile.open(QIODevice::WriteOnly));
        QCOMPARE(corruptFile.write("not an image"), 12);
        corruptFile.close();

        auto *owner = new QWidget;
        QPointer<DolphinImageViewer> viewer = new DolphinImageViewer(owner);
        QVERIFY(viewer->setImages({missing, corrupt, valid}, missing));
        viewer->showViewer();
        QTRY_VERIFY(viewer->isActiveWindow());
        QCOMPARE(viewer->currentUrl(), missing);
        QTest::keyClick(viewer, Qt::Key_Right);
        QCOMPARE(viewer->currentUrl(), corrupt);
        QTest::keyClick(viewer, Qt::Key_Right);
        QCOMPARE(viewer->currentUrl(), valid);
        QTRY_COMPARE(viewer->grab().toImage().pixelColor(viewer->rect().center()), QColor(Qt::blue));
        delete owner;
        QTRY_VERIFY(viewer.isNull());
    }
};

QTEST_MAIN(DolphinImageViewerTest)

#include "dolphinimageviewertest.moc"