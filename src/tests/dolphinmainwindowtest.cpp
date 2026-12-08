/*
 * SPDX-FileCopyrightText: 2017 Elvis Angelaccio <elvis.angelaccio@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "dolphinmainwindow.h"
#include "dolphin_detailsmodesettings.h"
#include "dolphin_generalsettings.h"
#include "dolphinimageviewer.h"
#include "dolphinnewfilemenu.h"
#include "dolphintabpage.h"
#include "dolphintabwidget.h"
#include "dolphinviewcontainer.h"
#include "filterbar/filterbar.h"
#include "kitemviews/kfileitemmodel.h"
#include "kitemviews/kfileitemmodelrolesupdater.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistheader.h"
#include "kitemviews/kitemlistselectionmanager.h"
#include "kitemviews/kitemlistwidget.h"
#include "kitemviews/kstandarditemlistwidget.h"
#include "search/bar.h"
#include "settings/interface/folderstabssettingspage.h"
#include "settings/viewmodes/generalviewsettingspage.h"
#include "settings/viewmodes/viewmodesettings.h"
#include "settings/viewpropertiesdialog.h"
#include "testdir.h"
#include "views/dolphinitemlistview.h"
#include "views/viewproperties.h"
#include "views/zoomlevelinfo.h"

#include <KActionCollection>
#include <KConfig>
#include <KConfigGroup>
#include <KConfigGui>
#include <KFileItem>
#include <KIO/ListJob>
#include <KProtocolManager>
#include <KSharedConfig>
#include <KStandardAction>

#include <KMessageWidget>
#include <QAccessible>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDomDocument>
#include <QFileSystemWatcher>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPixmap>
#include <QPushButton>
#include <QScopeGuard>
#include <QScopedPointer>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QTimer>
#include <QToolButton>
#include <QUrlQuery>
#include <QWindow>

#include "testhelpers.h"

#include <algorithm>
#include <set>
#include <unordered_set>

class DolphinMainWindowTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();
    void testSyncDesktopAndPhoneUi();
    void testClosingTabsWithSearchBoxVisible();
    void testLeavingASearchRestoresTheFolderViewProperties();
    void testOpeningOnASearchUrlUsesTheSearchViewProperties();
    void testActiveViewAfterClosingSplitView_data();
    void testActiveViewAfterClosingSplitView();
    void testUpdateWindowTitleAfterClosingSplitView();
    void testUpdateWindowTitleAfterChangingSplitView();
    void testOpenInNewTabTitle();
    void testNewFileMenuEnabled_data();
    void testNewFileMenuEnabled();
    void testCreateDirectoryFocus_data();
    void testCreateDirectoryFocus();
    void testGroupFiles();
    void testCreateSubdirectory();
    void testCreateFileAction();
    void testCreateFileActionRequiresWritePermission();
    void testWindowTitle_data();
    void testWindowTitle();
    void testFocusLocationBar();
    void testFocusPlacesPanel();
    void testFocusOtherView();
    void testPlacesPanelWidthResistance();
    void testGoActions();
    void testSiblingNavigation();
    void testRequestedTabIsActivated();
    void testRequestedTabIsActivated_data();
    void testContainsTypeToFind();
    void testContainsTypeToFind_data();
    void testFolderCovers();
    void testSortBar_data();
    void testSortBar();
    void testSortBarPreferences();
    void testSortBarFields();
    void testPreferredViewMode_data();
    void testPreferredViewMode();
    void testDisplayStyleFallbackAndMedia_data();
    void testDisplayStyleFallbackAndMedia();
    void testPreferredViewPreferences();
    void testSiblingNavigationCancellation();
    void testSiblingNavigationSplitView();
    void testSiblingNavigationSymlink();
    void testImageViewerReturn();
    void testImageViewerSiblingReturn_data();
    void testImageViewerSiblingReturn();
    void testImageViewerCancellation();
    void testImageViewerRemovedFileAndTabClosure();
    void testExecutableScriptTerminal();
    void testOpenFiles();
    void testAccessibilityTree();
    void testAutoSaveSession();
    void testInlineRename();
    void testThumbnailAfterRename();
    void testViewModeAfterDynamicView();
    void testActivationAndTabTitleAfterRenameOpeningFolder();
    void testActiveViewAfterTabSwitchWithSplitView();
    void testActiveViewFollowsTheActivatedView();
    void cleanupTestCase();

private:
    bool createDirectory(QAction *action, const QString &name);

    QScopedPointer<DolphinMainWindow> m_mainWindow;
};

void DolphinMainWindowTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    TestHelpers::disableAnimations();
    // Use fullWidth statusbar during testing, to test out most of the features.
    GeneralSettings *settings = GeneralSettings::self();
    settings->setShowStatusBar(GeneralSettings::EnumShowStatusBar::FullWidth);
    settings->setShowZoomSlider(true);
    settings->save();

    // to save us from kxmlgui / KLocalized warning
    KLocalizedString::setApplicationDomain({"dolphin"});
}

void DolphinMainWindowTest::init()
{
    m_mainWindow.reset(new DolphinMainWindow());
}

/**
 * It is too easy to forget that most changes in dolphinui.rc should be mirrored in dolphinuiforphones.rc. This test makes sure that these two files stay
 * mostly identical. Differences between those files need to be explicitly added as exceptions to this test. So if you land here after changing either
 * dolphinui.rc or dolphinuiforphones.rc, then resolve this test failure either by making the exact same change to the other ui.rc file, or by adding the
 * changed object to the `exceptions` variable below.
 */
void DolphinMainWindowTest::testSyncDesktopAndPhoneUi()
{
    std::unordered_set<QString> exceptions{{QStringLiteral("version"), QStringLiteral("ToolBar")}};

    QDomDocument desktopUi;
    QFile desktopUiXmlFile(":/kxmlgui5/dolphinplus/dolphinui.rc");
    QVERIFY2(desktopUiXmlFile.open(QIODevice::ReadOnly), qPrintable(QStringLiteral("couldn't open %1").arg(desktopUiXmlFile.fileName())));
    desktopUi.setContent(&desktopUiXmlFile);
    desktopUiXmlFile.close();

    QDomDocument phoneUi;
    QFile phoneUiXmlFile(":/kxmlgui5/dolphinplus/dolphinuiforphones.rc");
    QVERIFY2(phoneUiXmlFile.open(QIODevice::ReadOnly), qPrintable(QStringLiteral("couldn't open %1").arg(phoneUiXmlFile.fileName())));
    phoneUi.setContent(&phoneUiXmlFile);
    phoneUiXmlFile.close();

    QDomElement desktopUiElement = desktopUi.documentElement();
    QDomElement phoneUiElement = phoneUi.documentElement();

    auto nextUiElement = [&exceptions](QDomElement uiElement) -> QDomElement {
        QDomNode nextUiNode{uiElement};
        do {
            // If the current node is an exception, we skip its children as well.
            if (exceptions.count(nextUiNode.nodeName()) == 0) {
                auto firstChild{nextUiNode.firstChild()};
                if (!firstChild.isNull()) {
                    nextUiNode = firstChild;
                    continue;
                }
            }
            auto nextSibling{nextUiNode.nextSibling()};
            if (!nextSibling.isNull()) {
                nextUiNode = nextSibling;
                continue;
            }
            auto parent{nextUiNode.parentNode()};
            while (true) {
                if (parent.isNull()) {
                    return QDomElement();
                }
                auto nextParentSibling{parent.nextSibling()};
                if (!nextParentSibling.isNull()) {
                    nextUiNode = nextParentSibling;
                    break;
                }
                parent = parent.parentNode();
            }
        } while (
            !nextUiNode.isNull()
            && (nextUiNode.toElement().isNull() || exceptions.count(nextUiNode.nodeName()))); // We loop until we either give up finding an element or find one.
        if (nextUiNode.isNull()) {
            return QDomElement();
        }
        return nextUiNode.toElement();
    };

    int totalComparisonsCount{0};
    do {
        QVERIFY2(desktopUiElement.tagName() == phoneUiElement.tagName(),
                 qPrintable(QStringLiteral("Node mismatch: dolphinui.rc/%1::%2 and dolphinuiforphones.rc/%3::%4")
                                .arg(desktopUiElement.parentNode().toElement().tagName(),
                                     desktopUiElement.tagName(),
                                     phoneUiElement.parentNode().toElement().tagName(),
                                     phoneUiElement.tagName())));
        QCOMPARE(desktopUiElement.text(), phoneUiElement.text());
        const auto desktopUiElementAttributes = desktopUiElement.attributes();
        const auto phoneUiElementAttributes = phoneUiElement.attributes();
        for (int i = 0; i < desktopUiElementAttributes.count(); i++) {
            QVERIFY2(phoneUiElementAttributes.count() >= i,
                     qPrintable(QStringLiteral("Attribute mismatch: dolphinui.rc/%1::%2 has more attributes than dolphinuiforphones.rc/%3::%4")
                                    .arg(desktopUiElement.parentNode().toElement().tagName(),
                                         desktopUiElement.tagName(),
                                         phoneUiElement.parentNode().toElement().tagName(),
                                         phoneUiElement.tagName())));
            if (exceptions.count(desktopUiElementAttributes.item(i).nodeName())) {
                continue;
            }
            QCOMPARE(desktopUiElementAttributes.item(i).nodeName(), phoneUiElementAttributes.item(i).nodeName());
            QCOMPARE(desktopUiElementAttributes.item(i).nodeValue(), phoneUiElementAttributes.item(i).nodeValue());
            totalComparisonsCount++;
        }
        QVERIFY2(desktopUiElementAttributes.count() == phoneUiElementAttributes.count(),
                 qPrintable(QStringLiteral("Attribute mismatch: dolphinui.rc/%1::%2 has fewer attributes than dolphinuiforphones.rc/%3::%4. %5 < %6")
                                .arg(desktopUiElement.parentNode().toElement().tagName(),
                                     desktopUiElement.tagName(),
                                     phoneUiElement.parentNode().toElement().tagName(),
                                     phoneUiElement.tagName())
                                .arg(phoneUiElementAttributes.count(), desktopUiElementAttributes.count())));

        desktopUiElement = nextUiElement(desktopUiElement);
        phoneUiElement = nextUiElement(phoneUiElement);
        totalComparisonsCount++;
    } while (!desktopUiElement.isNull() || !phoneUiElement.isNull());
    QVERIFY2(totalComparisonsCount > 200, qPrintable(QStringLiteral("There were only %1 comparisons. Did the test run correctly?").arg(totalComparisonsCount)));
}

// See https://bugs.kde.org/show_bug.cgi?id=379135
void DolphinMainWindowTest::testClosingTabsWithSearchBoxVisible()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
    // Without this call the searchbox doesn't get FocusIn events.
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);

    // Show search box on first tab.
    tabWidget->currentTabPage()->activeViewContainer()->setSearchBarVisible(true);

    tabWidget->openNewActivatedTab(QUrl::fromLocalFile(QDir::homePath()));
    QCOMPARE(tabWidget->count(), 2);

    // Triggers the crash in bug #379135.
    tabWidget->closeTab();
    QCOMPARE(tabWidget->count(), 1);
}

// A search reads and writes its own view properties, under "search". Only the search bar put the
// view back on the folder's, so leaving a search by navigating left every later folder displayed
// and saved with the properties of the search. See bug 526398.
void DolphinMainWindowTest::testLeavingASearchRestoresTheFolderViewProperties()
{
    TestDir dir;
    dir.createDir("folder");
    const QUrl folderUrl = dir.url();

    m_mainWindow->openDirectories({folderUrl}, false);
    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);
    auto *container = tabWidget->currentTabPage()->activeViewContainer();
    QVERIFY(container);
    QCOMPARE(container->view()->viewPropertiesContext(), QString());

    QUrl searchUrl;
    searchUrl.setScheme(QStringLiteral("filenamesearch"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("search"), QStringLiteral("folder"));
    query.addQueryItem(QStringLiteral("url"), folderUrl.toString());
    searchUrl.setQuery(query);
    if (!KProtocolManager::supportsListing(searchUrl)) {
        QSKIP("The filenamesearch worker is not installed, so the view never opens the search url.");
    }

    // Run a search the way the search bar does.
    container->setSearchBarVisible(true);
    auto *searchBar = container->findChild<Search::Bar *>();
    QVERIFY(searchBar);
    QVERIFY(QMetaObject::invokeMethod(searchBar, "urlChangeRequested", Qt::DirectConnection, Q_ARG(QUrl, searchUrl)));
    QTRY_COMPARE(container->view()->viewPropertiesContext(), QStringLiteral("search"));

    // Leave it the way the reporter did, with the shortcut rather than the search bar.
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->trigger();

    QTRY_COMPARE(container->url(), folderUrl);
    QCOMPARE(container->view()->viewPropertiesContext(), QString());
}

// A tab opened straight onto a search url, as session restore does, shows a search before any
// navigation has happened.
void DolphinMainWindowTest::testOpeningOnASearchUrlUsesTheSearchViewProperties()
{
    TestDir dir;
    dir.createDir("folder");

    QUrl searchUrl;
    searchUrl.setScheme(QStringLiteral("filenamesearch"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("search"), QStringLiteral("folder"));
    query.addQueryItem(QStringLiteral("url"), dir.url().toString());
    searchUrl.setQuery(query);
    if (!KProtocolManager::supportsListing(searchUrl)) {
        QSKIP("The filenamesearch worker is not installed, so the view never opens the search url.");
    }

    m_mainWindow->openDirectories({searchUrl}, false);
    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);
    auto *container = tabWidget->currentTabPage()->activeViewContainer();
    QVERIFY(container);

    QCOMPARE(container->view()->viewPropertiesContext(), QStringLiteral("search"));
}

void DolphinMainWindowTest::testActiveViewAfterClosingSplitView_data()
{
    QTest::addColumn<bool>("closeLeftView");

    QTest::newRow("close left view") << true;
    QTest::newRow("close right view") << false;
}

void DolphinMainWindowTest::testActiveViewAfterClosingSplitView()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);
    QVERIFY(tabWidget->currentTabPage()->primaryViewContainer());
    QVERIFY(!tabWidget->currentTabPage()->secondaryViewContainer());

    // Open split view.
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
    QVERIFY(tabWidget->currentTabPage()->splitViewEnabled());
    QVERIFY(tabWidget->currentTabPage()->secondaryViewContainer());

    // Make sure the right view is the active one.
    auto leftViewContainer = tabWidget->currentTabPage()->primaryViewContainer();
    auto rightViewContainer = tabWidget->currentTabPage()->secondaryViewContainer();
    QVERIFY(!leftViewContainer->isActive());
    QVERIFY(rightViewContainer->isActive());

    QFETCH(bool, closeLeftView);
    if (closeLeftView) {
        // Activate left view.
        leftViewContainer->setActive(true);
        QVERIFY(leftViewContainer->isActive());
        QVERIFY(!rightViewContainer->isActive());

        // Close left view. The secondary view (which was on the right) will become the primary one and must be active.
        m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
        QVERIFY(!leftViewContainer->isActive());
        QVERIFY(rightViewContainer->isActive());
        QCOMPARE(rightViewContainer, tabWidget->currentTabPage()->activeViewContainer());
    } else {
        // Close right view. The left view will become active.
        m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
        QVERIFY(leftViewContainer->isActive());
        QVERIFY(!rightViewContainer->isActive());
        QCOMPARE(leftViewContainer, tabWidget->currentTabPage()->activeViewContainer());
    }
}

// Test case for bug #385111
void DolphinMainWindowTest::testUpdateWindowTitleAfterClosingSplitView()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);
    QVERIFY(tabWidget->currentTabPage()->primaryViewContainer());
    QVERIFY(!tabWidget->currentTabPage()->secondaryViewContainer());

    // Open split view.
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
    QVERIFY(tabWidget->currentTabPage()->splitViewEnabled());
    QVERIFY(tabWidget->currentTabPage()->secondaryViewContainer());

    // Make sure the right view is the active one.
    auto leftViewContainer = tabWidget->currentTabPage()->primaryViewContainer();
    auto rightViewContainer = tabWidget->currentTabPage()->secondaryViewContainer();
    QVERIFY(!leftViewContainer->isActive());
    QVERIFY(rightViewContainer->isActive());

    // Activate left view.
    leftViewContainer->setActive(true);
    QVERIFY(leftViewContainer->isActive());
    QVERIFY(!rightViewContainer->isActive());

    // Close split view. The secondary view (which was on the right) will become the primary one and must be active.
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
    QVERIFY(!leftViewContainer->isActive());
    QVERIFY(rightViewContainer->isActive());
    QCOMPARE(rightViewContainer, tabWidget->currentTabPage()->activeViewContainer());

    // Change URL and make sure we emit the currentUrlChanged signal (which triggers the window title update).
    QSignalSpy currentUrlChangedSpy(tabWidget, &DolphinTabWidget::currentUrlChanged);
    tabWidget->currentTabPage()->activeViewContainer()->setUrl(QUrl::fromLocalFile(QDir::rootPath()));
    QCOMPARE(currentUrlChangedSpy.count(), 1);
}

// Test case for bug #402641
void DolphinMainWindowTest::testUpdateWindowTitleAfterChangingSplitView()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);

    // Open split view.
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
    QVERIFY(tabWidget->currentTabPage()->splitViewEnabled());

    auto leftViewContainer = tabWidget->currentTabPage()->primaryViewContainer();
    auto rightViewContainer = tabWidget->currentTabPage()->secondaryViewContainer();

    // Store old window title.
    const auto oldTitle = m_mainWindow->windowTitle();

    // Change URL in the right view and make sure the title gets updated.
    rightViewContainer->setUrl(QUrl::fromLocalFile(QDir::rootPath()));
    QVERIFY(m_mainWindow->windowTitle() != oldTitle);

    // Activate back the left view and check whether the old title gets restored.
    leftViewContainer->setActive(true);
    QCOMPARE(m_mainWindow->windowTitle(), oldTitle);
}

// Test case for bug #397910
void DolphinMainWindowTest::testOpenInNewTabTitle()
{
    const QUrl homePathUrl{QUrl::fromLocalFile(QDir::homePath())};
    m_mainWindow->openDirectories({homePathUrl}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);

    const QUrl tempPathUrl{QUrl::fromLocalFile(QDir::tempPath())};
    tabWidget->openNewTab(tempPathUrl);
    QCOMPARE(tabWidget->count(), 2);
    QVERIFY(tabWidget->tabText(0) != tabWidget->tabText(1));

    QVERIFY2(!tabWidget->tabIcon(0).isNull() && !tabWidget->tabIcon(1).isNull(), "Tabs are supposed to have icons.");
    QCOMPARE(KIO::iconNameForUrl(homePathUrl), tabWidget->tabIcon(0).name());
    QCOMPARE(KIO::iconNameForUrl(tempPathUrl), tabWidget->tabIcon(1).name());
}

void DolphinMainWindowTest::testNewFileMenuEnabled_data()
{
    QTest::addColumn<QUrl>("activeViewUrl");
    QTest::addColumn<bool>("expectedEnabled");

    QTest::newRow("home") << QUrl::fromLocalFile(QDir::homePath()) << true;
    QTest::newRow("root") << QUrl::fromLocalFile(QDir::rootPath()) << false;
    QTest::newRow("trash") << QUrl::fromUserInput(QStringLiteral("trash:/")) << false;
}

void DolphinMainWindowTest::testNewFileMenuEnabled()
{
    QFETCH(QUrl, activeViewUrl);
    m_mainWindow->openDirectories({activeViewUrl}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    auto newFileMenu = m_mainWindow->findChild<DolphinNewFileMenu *>("new_menu");
    QVERIFY(newFileMenu);

    QFETCH(bool, expectedEnabled);
    QTRY_COMPARE(newFileMenu->isEnabled(), expectedEnabled);
}

bool DolphinMainWindowTest::createDirectory(QAction *action, const QString &name)
{
    if (!QTest::qWaitFor([this, action] {
            return action->isEnabled() && !m_mainWindow->m_newFileMenu->isCreateDirectoryRunning();
        })) {
        return false;
    }
    action->trigger();
    if (!QTest::qWaitFor([] {
            return QApplication::activeModalWidget() != nullptr;
        })) {
        return false;
    }
    QWidget *dialog = QApplication::activeModalWidget()->focusWidget();
    if (!dialog) {
        return false;
    }
    QTest::keyClicks(dialog, name);
    QTest::keyClick(dialog, Qt::Key_Enter);
    return QTest::qWaitFor([] {
        return QApplication::activeModalWidget() == nullptr;
    });
}

void DolphinMainWindowTest::testCreateDirectoryFocus_data()
{
    QTest::addColumn<DolphinView::Mode>("viewMode");

    QTest::newRow("icons") << DolphinView::IconsView;
    QTest::newRow("expandable details") << DolphinView::DetailsView;
}

/**
 * A new directory gets selected and focused in every view mode, even if something else was selected before.
 */
void DolphinMainWindowTest::testCreateDirectoryFocus()
{
    QFETCH(DolphinView::Mode, viewMode);

    QScopedPointer<TestDir> testDir{new TestDir()};
    testDir->createFile("selected-file");
    const QUrl selectedFileUrl = QUrl::fromLocalFile(testDir->url().toLocalFile() + "/selected-file");
    // sorts before "selected-file", so inserting it shifts the index of the pre-selected item
    const QUrl newDirectoryUrl = QUrl::fromLocalFile(testDir->url().toLocalFile() + "/new-directory");

    // this setting is global and persisted, so restore it even when the test aborts early
    const bool expandableFoldersBefore = DetailsModeSettings::expandableFolders();
    auto restoreExpandableFolders = qScopeGuard([expandableFoldersBefore] {
        DetailsModeSettings::setExpandableFolders(expandableFoldersBefore);
        DetailsModeSettings::self()->save();
    });
    DetailsModeSettings::setExpandableFolders(true);
    DetailsModeSettings::self()->save();

    m_mainWindow->openDirectories({QDir::cleanPath(testDir->url().toString())}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    DolphinView *view = m_mainWindow->m_activeViewContainer->view();
    view->setViewMode(viewMode);
    QCOMPARE(view->m_view->supportsItemExpanding(), viewMode == DolphinView::DetailsView);

    QTRY_COMPARE(view->items().count(), 1);

    KItemListSelectionManager *selectionManager = view->m_container->controller()->selectionManager();
    const auto currentItemUrl = [view, selectionManager]() {
        return view->m_model->fileItem(selectionManager->currentItem()).url();
    };

    // a pre-existing selection used to prevent the new directory from being selected
    view->forceUrlsSelection(selectedFileUrl, {selectedFileUrl});
    view->updateViewState();
    QCOMPARE(view->selectedItems().urlList(), QList<QUrl>{selectedFileUrl});
    QCOMPARE(currentItemUrl(), selectedFileUrl);

    QAction *createDirectoryAction = m_mainWindow->actionCollection()->action(QStringLiteral("create_dir"));
    QVERIFY(createDirectoryAction);
    QVERIFY(createDirectory(createDirectoryAction, QStringLiteral("new-directory")));

    QTRY_COMPARE(view->items().count(), 2);

    QTRY_COMPARE(view->selectedItems().urlList(), QList<QUrl>{newDirectoryUrl});
    QTRY_COMPARE(currentItemUrl(), newDirectoryUrl);
}

void DolphinMainWindowTest::testGroupFiles()
{
    TestDir directory;
    directory.createFile(QStringLiteral("file.txt"));
    directory.createDir(QStringLiteral("folder"));
    directory.createFile(QStringLiteral("folder/child.txt"));
    m_mainWindow->openDirectories({directory.url()}, false);
    m_mainWindow->show();
    auto *view = m_mainWindow->activeViewContainer()->view();
    QTRY_COMPARE(view->itemsCount(), 2);
    auto *action = m_mainWindow->actionCollection()->action(QStringLiteral("group_files"));
    QVERIFY(action);
    QTRY_VERIFY(!action->isEnabled());
    const QList<QUrl> selected{QUrl::fromLocalFile(directory.filePath(QStringLiteral("file.txt"))),
                               QUrl::fromLocalFile(directory.filePath(QStringLiteral("folder")))};
    view->forceUrlsSelection(selected.first(), selected);
    view->updateViewState();
    QTRY_VERIFY(action->isEnabled());
    QVERIFY(createDirectory(action, QStringLiteral("Grouped")));
    QTRY_VERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/file.txt"))));
    QTRY_VERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/folder/child.txt"))));
    QVERIFY(!QFile::exists(directory.filePath(QStringLiteral("file.txt"))));
    QVERIFY(!QFile::exists(directory.filePath(QStringLiteral("folder"))));
    QTRY_COMPARE(view->selectedItems().urlList(), QList<QUrl>{QUrl::fromLocalFile(directory.filePath(QStringLiteral("Grouped")))});
    directory.createFile(QStringLiteral("more.txt"));
    QTRY_COMPARE(view->itemsCount(), 2);
    const QUrl more = QUrl::fromLocalFile(directory.filePath(QStringLiteral("more.txt")));
    view->forceUrlsSelection(more, {more});
    view->updateViewState();
    QTRY_VERIFY(action->isEnabled());
    action->trigger();
    QTRY_VERIFY(QApplication::activeModalWidget());
    auto *dialog = QApplication::activeModalWidget();
    auto *name = dialog->findChild<QLineEdit *>();
    auto *message = dialog->findChild<KMessageWidget *>();
    auto *buttons = dialog->findChild<QDialogButtonBox *>();
    QVERIFY(name);
    QVERIFY(message);
    QVERIFY(buttons);
    auto *accept = buttons->button(QDialogButtonBox::Ok);
    QVERIFY(accept);
    name->setText(QStringLiteral("more.txt"));
    QTRY_VERIFY(message->isVisible());
    QTRY_COMPARE(message->messageType(), KMessageWidget::Error);
    QTRY_VERIFY(!accept->isEnabled());
    name->setText(QStringLiteral("Grouped"));
    QTRY_COMPARE(message->messageType(), KMessageWidget::Information);
    QVERIFY(message->isVisible());
    QTRY_VERIFY(!message->isShowAnimationRunning());
    QVERIFY(message->text().contains(QStringLiteral("already exists")));
    QTRY_VERIFY(accept->isEnabled());
    QVERIFY(QFile::exists(more.toLocalFile()));
    const QString screenshots = qEnvironmentVariable("DOLPHINPLUS_TEST_SCREENSHOT_DIR");
    if (!screenshots.isEmpty()) {
        QVERIFY(dialog->grab().save(QDir(screenshots).filePath(QStringLiteral("group-existing-folder.png"))));
    }
    accept->click();
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QTRY_VERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/more.txt"))));
    QVERIFY(!QFile::exists(more.toLocalFile()));
    QVERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/file.txt"))));
    QVERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/folder/child.txt"))));
    QTRY_COMPARE(view->itemsCount(), 1);
    QTRY_VERIFY(view->selectedItems().isEmpty());
    QCOMPARE(view->url(), directory.url());
    auto *undo = m_mainWindow->actionCollection()->action(QStringLiteral("edit_undo"));
    QVERIFY(undo);
    QTRY_VERIFY(undo->isEnabled());
    undo->trigger();
    QTRY_VERIFY(QFile::exists(more.toLocalFile()));
    QVERIFY(!QFile::exists(directory.filePath(QStringLiteral("Grouped/more.txt"))));
    QVERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/file.txt"))));
    QVERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/folder/child.txt"))));
    QTRY_COMPARE(view->itemsCount(), 2);
    view->forceUrlsSelection(more, {more});
    view->updateViewState();
    QTRY_VERIFY(action->isEnabled());
    QVERIFY(createDirectory(action, QStringLiteral("Grouped")));
    QTRY_VERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/more.txt"))));
    QTRY_COMPARE(view->itemsCount(), 1);
    QTRY_VERIFY(view->selectedItems().isEmpty());
    QCOMPARE(view->url(), directory.url());
    const QUrl groupUrl = QUrl::fromLocalFile(directory.filePath(QStringLiteral("Grouped")));
    view->forceUrlsSelection(groupUrl, {groupUrl});
    view->updateViewState();
    QTRY_VERIFY(action->isEnabled());
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_G));
    m_mainWindow->QWidget::activateWindow();
    view->setFocus();
    QTRY_COMPARE(QApplication::activeWindow(), m_mainWindow.data());
    QTest::keyClick(view, Qt::Key_G, Qt::ControlModifier | Qt::AltModifier);
    QTRY_VERIFY(QApplication::activeModalWidget());
    QCOMPARE(QApplication::activeModalWidget()->windowTitle(), QStringLiteral("Group Files"));
    QTest::keyClick(QApplication::activeModalWidget(), Qt::Key_Escape);
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QTRY_VERIFY(action->isEnabled());
    QCOMPARE(QDir(directory.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), QStringList{QStringLiteral("Grouped")});
    QVERIFY(createDirectory(action, QStringLiteral("Outer")));
    QTRY_VERIFY(QFile::exists(directory.filePath(QStringLiteral("Outer/Grouped/folder/child.txt"))));
    QTRY_COMPARE(view->selectedItems().urlList(), QList<QUrl>{QUrl::fromLocalFile(directory.filePath(QStringLiteral("Outer")))});
    QTRY_VERIFY(undo->isEnabled());
    undo->trigger();
    QTRY_VERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/folder/child.txt"))));
    QVERIFY(!QFile::exists(directory.filePath(QStringLiteral("Outer/Grouped"))));
    const QUrl grouped = QUrl::fromLocalFile(directory.filePath(QStringLiteral("Grouped")));
    view->forceUrlsSelection(grouped, {grouped});
    view->updateViewState();
    QTRY_VERIFY(action->isEnabled());
    QVERIFY(createDirectory(action, QStringLiteral("Grouped")));
    QTRY_VERIFY(!m_mainWindow->findChild<KNewFileMenu *>(QStringLiteral("group_files_menu")));
    QVERIFY(!QFile::exists(directory.filePath(QStringLiteral("Grouped/Grouped"))));
    QVERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/file.txt"))));
    QVERIFY(QFile::exists(directory.filePath(QStringLiteral("Grouped/more.txt"))));
}

void DolphinMainWindowTest::testCreateSubdirectory()
{
    QScopedPointer<TestDir> testDir{new TestDir()};
    testDir->createDir("parent");
    testDir->createFile("a-file");
    const QUrl parentUrl = QUrl::fromLocalFile(testDir->url().toLocalFile() + "/parent");
    const QUrl fileUrl = QUrl::fromLocalFile(testDir->url().toLocalFile() + "/a-file");

    m_mainWindow->openDirectories({QDir::cleanPath(testDir->url().toString())}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif

    DolphinView *view = m_mainWindow->m_activeViewContainer->view();
    QTRY_COMPARE(view->items().count(), 2);

    QAction *createSubdir = m_mainWindow->actionCollection()->action(QStringLiteral("create_subdir"));
    QVERIFY(createSubdir);
    QAction *createInView = m_mainWindow->actionCollection()->action(QStringLiteral("create_dir"));
    QVERIFY(createInView);

    QVERIFY(createSubdir->shortcut().isEmpty());

    // With nothing selected there is no subfolder to create in, so this acts like create_dir.
    QTRY_VERIFY(createSubdir->isEnabled());
    QVERIFY(createDirectory(createSubdir, QStringLiteral("no-selection")));
    QTRY_VERIFY(QFileInfo::exists(testDir->url().toLocalFile() + QStringLiteral("/no-selection")));

    view->forceUrlsSelection(fileUrl, {fileUrl});
    view->updateViewState();
    QTRY_COMPARE(view->selectedItems().urlList(), QList<QUrl>{fileUrl});
    QTRY_VERIFY(!createSubdir->isEnabled());

    view->forceUrlsSelection(parentUrl, {parentUrl});
    view->updateViewState();
    QTRY_COMPARE(view->selectedItems().urlList(), QList<QUrl>{parentUrl});
    QTRY_VERIFY(createSubdir->isEnabled());

    QVERIFY(createDirectory(createSubdir, QStringLiteral("child")));
    QTRY_VERIFY(QFileInfo::exists(parentUrl.toLocalFile() + QStringLiteral("/child")));

    QTRY_VERIFY(!view->selectedItems().isEmpty());

    QVERIFY(createDirectory(createInView, QStringLiteral("sibling")));
    QTRY_VERIFY(QFileInfo::exists(testDir->url().toLocalFile() + QStringLiteral("/sibling")));
    QVERIFY(!QFileInfo::exists(parentUrl.toLocalFile() + QStringLiteral("/sibling")));
    QVERIFY(!QFileInfo::exists(parentUrl.toLocalFile() + QStringLiteral("/child/sibling")));
}

void DolphinMainWindowTest::testCreateFileAction()
{
    QScopedPointer<TestDir> testDir{new TestDir()};
    QString testDirUrl(QDir::cleanPath(testDir->url().toString()));
    m_mainWindow->openDirectories({testDirUrl}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->items().count(), 0);

    auto createFileAction = m_mainWindow->actionCollection()->action(QStringLiteral("create_file"));
    QTRY_COMPARE(createFileAction->isEnabled(), true);

    createFileAction->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_N));

    QSignalSpy createFileActionSpy(createFileAction, &QAction::triggered);

    QTest::keyClick(QApplication::activeWindow(), Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);

    QTRY_COMPARE(createFileActionSpy.count(), 1);

    QTRY_VERIFY(QApplication::activeModalWidget() != nullptr);

    auto newFileDialog = QApplication::activeModalWidget()->focusWidget();
    QTest::keyClick(newFileDialog, Qt::Key_X);
    QTest::keyClick(newFileDialog, Qt::Key_Y);
    QTest::keyClick(newFileDialog, Qt::Key_Z);
    QTest::keyClick(newFileDialog, Qt::Key_Enter);

    QTRY_COMPARE(m_mainWindow->m_activeViewContainer->view()->items().count(), 1);

    QFile file(testDir->url().toLocalFile() + "/xyz.txt");
    QVERIFY(file.exists());
    QCOMPARE(file.size(), 0);
}

void DolphinMainWindowTest::testCreateFileActionRequiresWritePermission()
{
    QScopedPointer<TestDir> testDir{new TestDir()};
    QString testDirUrl(QDir::cleanPath(testDir->url().toString()));
    auto testDirAsFile = QFile(testDir->url().toLocalFile());

    // make test dir read only
    QVERIFY(testDirAsFile.setPermissions(QFileDevice::ReadOwner));

    m_mainWindow->openDirectories({testDirUrl}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    QTRY_VERIFY_WITH_TIMEOUT(QApplication::activeWindow() != nullptr, 100);

    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->items().count(), 0);

    auto createFileAction = m_mainWindow->actionCollection()->action(QStringLiteral("create_file"));
    QTRY_COMPARE(createFileAction->isEnabled(), false);

    createFileAction->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_N));
    QTest::keyClick(QApplication::activeWindow(), Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);

    QTRY_COMPARE(QApplication::activeModalWidget(), nullptr);

    QTRY_COMPARE(m_mainWindow->m_activeViewContainer->view()->items().count(), 0);

    QTRY_COMPARE(createFileAction->isEnabled(), false);

    QVERIFY(m_mainWindow->isVisible());
}

void DolphinMainWindowTest::testWindowTitle_data()
{
    QTest::addColumn<QUrl>("activeViewUrl");
    QTest::addColumn<QString>("expectedWindowTitle");

    // The English locale is forced in main(), so these titles are compared verbatim.
    QTest::newRow("home") << QUrl::fromLocalFile(QDir::homePath()) << QStringLiteral("Home");
    QTest::newRow("home with trailing slash") << QUrl::fromLocalFile(QStringLiteral("%1/").arg(QDir::homePath())) << QStringLiteral("Home");
    QTest::newRow("trash") << QUrl::fromUserInput(QStringLiteral("trash:/")) << QStringLiteral("Trash");
}

void DolphinMainWindowTest::testWindowTitle()
{
    QFETCH(QUrl, activeViewUrl);
    m_mainWindow->openDirectories({activeViewUrl}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    QFETCH(QString, expectedWindowTitle);
    QCOMPARE(m_mainWindow->windowTitle(), expectedWindowTitle);
}

void DolphinMainWindowTest::testFocusLocationBar()
{
    const QUrl homePathUrl{QUrl::fromLocalFile(QDir::homePath())};
    m_mainWindow->openDirectories({homePathUrl}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(QApplication::activeWindow() != nullptr, 100);

    QAction *replaceLocationAction = m_mainWindow->actionCollection()->action(QStringLiteral("replace_location"));
    replaceLocationAction->trigger();
    QVERIFY(m_mainWindow->activeViewContainer()->urlNavigator()->isAncestorOf(QApplication::focusWidget()));
    replaceLocationAction->trigger();
    QVERIFY(m_mainWindow->activeViewContainer()->view()->hasFocus());

    QAction *editableLocationAction = m_mainWindow->actionCollection()->action(QStringLiteral("editable_location"));
    editableLocationAction->trigger();
    QVERIFY(m_mainWindow->activeViewContainer()->urlNavigator()->isAncestorOf(QApplication::focusWidget()));
    QVERIFY(m_mainWindow->activeViewContainer()->urlNavigator()->isUrlEditable());
    editableLocationAction->trigger();
    QVERIFY(!m_mainWindow->activeViewContainer()->urlNavigator()->isUrlEditable());

    replaceLocationAction->trigger();
    QVERIFY(m_mainWindow->activeViewContainer()->urlNavigator()->isAncestorOf(QApplication::focusWidget()));

    // Pressing Escape multiple times should eventually move the focus back to the active view.
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape); // Focus might not go the view yet because it toggles the editable state of the location bar.
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
    QVERIFY(m_mainWindow->activeViewContainer()->view()->hasFocus());
}

void DolphinMainWindowTest::testFocusPlacesPanel()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());
    m_mainWindow->windowHandle()->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(m_mainWindow.data()));

    QWidget *placesPanel = reinterpret_cast<QWidget *>(m_mainWindow->m_placesPanel);
    QAction *showPlacesPanelAction = m_mainWindow->actionCollection()->action(QStringLiteral("show_places_panel"));
    if (!showPlacesPanelAction->isChecked()) {
        showPlacesPanelAction->trigger();
        // trigger() moves focus to the panel; restore it so the test starts from a defined state.
        m_mainWindow->activeViewContainer()->view()->setFocus();
    }
    QVERIFY2(QTest::qWaitFor(
                 [&]() {
                     return placesPanel && placesPanel->isVisible() && placesPanel->width() > 0 && placesPanel->height() > 0;
                 },
                 5000),
             "The test couldn't be initialised properly. The places panel should be visible.");

    QAction *focusPlacesPanelAction = m_mainWindow->actionCollection()->action(QStringLiteral("focus_places_panel"));

    focusPlacesPanelAction->trigger();
    QVERIFY(placesPanel->hasFocus());

    focusPlacesPanelAction->trigger();
    QVERIFY2(m_mainWindow->activeViewContainer()->isAncestorOf(QApplication::focusWidget()),
             "Triggering focus_places_panel while the panel already has focus should return the focus to the view.");

    focusPlacesPanelAction->trigger();
    QVERIFY(placesPanel->hasFocus());

    showPlacesPanelAction->trigger();
    QVERIFY(!placesPanel->isVisible());
    QVERIFY2(m_mainWindow->activeViewContainer()->isAncestorOf(QApplication::focusWidget()),
             "Hiding the Places panel while it has focus should return the focus to the view.");

    showPlacesPanelAction->trigger();
    QVERIFY(placesPanel->isVisible());
    QVERIFY2(placesPanel->hasFocus(), "Enabling the Places panel should move keyboard focus there.");

    /// Test that activating a place always moves focus to the view.
    QTest::keyClick(QApplication::focusWidget(), Qt::Key::Key_Enter);
    QVERIFY2(m_mainWindow->activeViewContainer()->isAncestorOf(QApplication::focusWidget()),
             "Activating a place should move focus to the view that loads that place.");

    focusPlacesPanelAction->trigger();
    QVERIFY(placesPanel->hasFocus());

    QTest::keyClick(QApplication::focusWidget(), Qt::Key::Key_Enter);
    QVERIFY2(m_mainWindow->activeViewContainer()->isAncestorOf(QApplication::focusWidget()),
             "Activating a place should move focus to the view even if the view already has that place loaded.");
}

void DolphinMainWindowTest::testFocusOtherView()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
    QVERIFY(m_mainWindow->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(QApplication::activeWindow() != nullptr, 100);

    QAction *const focusOtherViewAction = m_mainWindow->actionCollection()->action(QStringLiteral("focus_inactive_split_view"));

    /** Triggering the "Focus Other View" action when there is no other view should create such a view and focus it. */
    QVERIFY(!m_mainWindow->m_tabWidget->currentTabPage()->splitViewEnabled());
    const DolphinViewContainer *const previouslyActiveView = m_mainWindow->activeViewContainer();
    QVERIFY(previouslyActiveView->isAncestorOf(QApplication::focusWidget()));
    focusOtherViewAction->trigger();
    QVERIFY(m_mainWindow->m_tabWidget->currentTabPage()->splitViewEnabled());
    QVERIFY(!previouslyActiveView->isAncestorOf(QApplication::focusWidget()));

    const DolphinViewContainer *const otherView = m_mainWindow->activeViewContainer();
    QVERIFY(previouslyActiveView != otherView);
    QVERIFY(otherView->isAncestorOf(QApplication::focusWidget()));

    /** "Focus Other View" and "Split" have the same behaviour when there is only one view. Make sure their default keyboard shortcuts stay similar. */
    QVERIFY(focusOtherViewAction->shortcut().toString().contains(m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->shortcut().toString())
            || focusOtherViewAction->shortcut().toString().contains(
                m_mainWindow->actionCollection()->action(QStringLiteral("split_view_menu"))->shortcut().toString()));

    /** Test the typical usage of "Focus Other View" */
    QVERIFY(previouslyActiveView != otherView);
    QVERIFY(otherView->isAncestorOf(QApplication::focusWidget()));
    focusOtherViewAction->trigger();
    QVERIFY(previouslyActiveView->isAncestorOf(QApplication::focusWidget()));
    focusOtherViewAction->trigger();
    QVERIFY(otherView->isAncestorOf(QApplication::focusWidget()));
    focusOtherViewAction->trigger();
    QVERIFY(previouslyActiveView->isAncestorOf(QApplication::focusWidget()));
}

/**
 * The places panel will resize itself if any of the other widgets requires too much horizontal space
 * but a user never wants the size of the places panel to change unless they resized it themselves explicitly.
 */
void DolphinMainWindowTest::testPlacesPanelWidthResistance()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
    m_mainWindow->resize(800, m_mainWindow->height()); // make sure the size is sufficient so a places panel resize shouldn't be necessary.
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    QWidget *placesPanel = reinterpret_cast<QWidget *>(m_mainWindow->m_placesPanel);
    // ensure panel is visible even in a fresh env without a saved session.
    {
        QAction *showPlacesPanelAction = m_mainWindow->actionCollection()->action(QStringLiteral("show_places_panel"));
        if (!showPlacesPanelAction->isChecked()) {
            showPlacesPanelAction->trigger();
        }
    }
    QVERIFY2(QTest::qWaitFor(
                 [&]() {
                     return placesPanel && placesPanel->isVisible() && placesPanel->width() > 0;
                 },
                 5000),
             "The test couldn't be initialised properly. The places panel should be visible.");
    QApplication::processEvents();
    const int initialPlacesPanelWidth = placesPanel->width();

    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger(); // enable split view (starts animation)
    QApplication::processEvents();
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);

    m_mainWindow->actionCollection()->action(QStringLiteral("show_filter_bar"))->trigger();
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);

    // Make all selection mode bars appear and test for each that this doesn't affect the places panel's width.
    // One of the bottom bars (SelectionMode::BottomBar::GeneralContents) only shows up when at least one item is selected so we do that before we begin iterating.
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::SelectAll))->trigger();
    for (int selectionModeStates = SelectionMode::BottomBar::CopyContents; selectionModeStates != SelectionMode::BottomBar::RenameContents;
         selectionModeStates++) {
        const auto contents = static_cast<SelectionMode::BottomBar::Contents>(selectionModeStates);
        m_mainWindow->slotSetSelectionMode(true, contents);
        QApplication::processEvents(); // give time for a paint/resize
        QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);
    }

    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Find))->trigger();
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);

#if HAVE_BALOO
    m_mainWindow->actionCollection()->action(QStringLiteral("show_information_panel"))->setChecked(true); // toggle visible
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);
#endif

#if HAVE_TERMINAL
    m_mainWindow->actionCollection()->action(QStringLiteral("show_terminal_panel"))->setChecked(true); // toggle visible
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);
#endif

    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger(); // disable split view (starts animation)
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);

#if HAVE_BALOO
    m_mainWindow->actionCollection()->action(QStringLiteral("show_information_panel"))->trigger(); // toggle invisible
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);
#endif

#if HAVE_TERMINAL
    m_mainWindow->actionCollection()->action(QStringLiteral("show_terminal_panel"))->trigger(); // toggle invisible
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);
#endif

    m_mainWindow->showMaximized();
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);

    QApplication::processEvents(); // animations disabled via disableAnimations() in initTestCase()
    QCOMPARE(placesPanel->width(), initialPlacesPanelWidth);
}

void DolphinMainWindowTest::testFolderCovers()
{
    const auto previous = FolderCover::loadSettings();
    const auto restore = qScopeGuard([previous]() {
        FolderCover::saveSettings(previous);
    });
    FolderCover::Settings settings;
    settings.respectCustomIcons = false;
    FolderCover::saveSettings(settings);
    TestDir directory;
    directory.createDir(QStringLiteral("cover"));
    QImage source(300, 200, QImage::Format_RGB32);
    source.fill(Qt::red);
    QVERIFY(source.save(directory.filePath(QStringLiteral("cover/fanart.png"))));
    m_mainWindow->openDirectories({directory.url()}, false);
    auto *view = m_mainWindow->activeViewContainer()->view();
    view->setViewMode(DolphinView::IconsView);
    view->setZoomLevel(12);
    view->setPreviewsShown(true);
    view->readSettings();
    m_mainWindow->resize(960, 640);
    m_mainWindow->show();
    QTRY_COMPARE(view->itemsCount(), 1);
    auto *container = view->findChild<KItemListContainer *>();
    QVERIFY(container);
    auto *model = container->controller()->model();
    const auto cover = [model]() {
        return model->data(0).value("iconPixmap").value<QPixmap>().toImage();
    };
    QTRY_VERIFY(!cover().isNull());
    QCOMPARE(cover().pixelColor(cover().width() / 2, cover().height() / 2), QColor(Qt::red));
    const auto rendered = [view]() {
        const QImage screenshot = view->grab().toImage();
        int redPixels = 0;
        for (int row = 0; row < screenshot.height(); ++row) {
            for (int column = 0; column < screenshot.width(); ++column) {
                redPixels += screenshot.pixelColor(column, row) == QColor(Qt::red);
            }
        }
        return redPixels;
    };
    QTRY_VERIFY(rendered() > 1000);
    const QString screenshots = qEnvironmentVariable("DOLPHINPLUS_TEST_SCREENSHOT_DIR");
    if (!screenshots.isEmpty()) {
        QVERIFY(m_mainWindow->grab().save(screenshots + QStringLiteral("/folder-cover-view.png")));
    }
    settings.contentRect = QRect(0, 0, 128, 128);
    settings.radius = 0;
    FolderCover::saveSettings(settings);
    view->readSettings();
    QTRY_COMPARE(cover().pixelColor(5, 5), QColor(Qt::red));
    settings.mode = FolderCover::Mode::Disabled;
    FolderCover::saveSettings(settings);
    view->readSettings();
    QTRY_VERIFY(cover().isNull());
    QVERIFY(!QFile::exists(directory.filePath(QStringLiteral("cover/.folder.png"))));
    QVERIFY(!QFile::exists(directory.filePath(QStringLiteral("cover/.directory"))));
}

void DolphinMainWindowTest::testContainsTypeToFind_data()
{
    QTest::addColumn<int>("mode");
    QTest::newRow("icons") << int(DolphinView::IconsView);
    QTest::newRow("compact") << int(DolphinView::CompactView);
    QTest::newRow("details") << int(DolphinView::DetailsView);
}

void DolphinMainWindowTest::testContainsTypeToFind()
{
    QFETCH(int, mode);
    const bool previous = GeneralSettings::keyboardSearchMatchAnywhere();
    const auto restore = qScopeGuard([previous]() {
        GeneralSettings::setKeyboardSearchMatchAnywhere(previous);
        GeneralSettings::self()->save();
    });
    GeneralSettings::setKeyboardSearchMatchAnywhere(true);
    GeneralSettings::self()->save();
    TestDir directory;
    const QString firstName = QStringLiteral("build_unr\u00e9al.py");
    directory.createFiles({firstName, QStringLiteral("export_UNREAL.py"), QStringLiteral("notes.txt"), QStringLiteral("unreal.py")});
    m_mainWindow->openDirectories({directory.url()}, false);
    auto *view = m_mainWindow->activeViewContainer()->view();
    view->readSettings();
    view->setViewMode(static_cast<DolphinView::Mode>(mode));
    auto *container = view->findChild<KItemListContainer *>();
    QVERIFY(container);
    auto *controller = container->controller();
    QTRY_COMPARE(view->itemsCount(), 4);
    m_mainWindow->resize(960, 640);
    m_mainWindow->show();
    m_mainWindow->QWidget::activateWindow();
    QTRY_VERIFY(m_mainWindow->isActiveWindow());
    view->setFocus();
    QTRY_VERIFY(container->hasFocus());
    QTest::keyClicks(container, "unreal");
    auto *findBar = m_mainWindow->activeViewContainer()->findChild<FilterBar *>(QStringLiteral("type_find_feedback"));
    QVERIFY(findBar);
    auto *findLabel = qobject_cast<QLineEdit *>(findBar->inputWidget());
    QVERIFY(findLabel);
    QVERIFY(findLabel->isVisible());
    QVERIFY(findLabel->text().contains(QStringLiteral("unreal")));
    auto *graphicsView = qobject_cast<QGraphicsView *>(container->viewport());
    QVERIFY(graphicsView);
    const auto highlightedItems = [graphicsView]() {
        const QImage screenshot = graphicsView->viewport()->grab().toImage();
        int highlighted = 0;
        for (auto *item : graphicsView->scene()->items()) {
            auto *fileWidget = qobject_cast<KStandardItemListWidget *>(item->toGraphicsObject());
            if (!fileWidget || fileWidget->index() < 0) {
                continue;
            }
            const QRect bounds = graphicsView->mapFromScene(fileWidget->sceneBoundingRect()).boundingRect();
            const qreal scale = screenshot.devicePixelRatio();
            const QRect pixels(QPoint(qFloor(bounds.left() * scale), qFloor(bounds.top() * scale)),
                               QSize(qCeil(bounds.width() * scale), qCeil(bounds.height() * scale)));
            const QImage filename = screenshot.copy(pixels.intersected(screenshot.rect()));
            bool found = false;
            for (int row = 0; row < filename.height() && !found; ++row) {
                for (int column = 0; column < filename.width(); ++column) {
                    if (filename.pixelColor(column, row) == QColor(Qt::yellow)) {
                        found = true;
                        break;
                    }
                }
            }
            highlighted += found;
        }
        return highlighted;
    };
    QTRY_COMPARE(highlightedItems(), 3);
    const QString screenshotDirectory = qEnvironmentVariable("DOLPHINPLUS_TEST_SCREENSHOT_DIR");
    if (!screenshotDirectory.isEmpty()) {
        QVERIFY(m_mainWindow->grab().save(screenshotDirectory + QStringLiteral("/type-find-%1.png").arg(mode)));
    }
    QCOMPARE(view->selectedItems().size(), 1);
    QCOMPARE(view->selectedItems().first().name(), firstName);
    QCOMPARE(view->itemsCount(), 4);
    QTest::keyClick(container, Qt::Key_Tab);
    QCOMPARE(view->selectedItems().first().name(), QStringLiteral("export_UNREAL.py"));
    QVERIFY(container->hasFocus());
    QTest::keyClick(container, Qt::Key_Tab);
    QCOMPARE(view->selectedItems().first().name(), QStringLiteral("unreal.py"));
    QTest::keyClick(container, Qt::Key_Tab);
    QCOMPARE(view->selectedItems().first().name(), firstName);
    QTest::keyClicks(container, "x");
    QCOMPARE(findLabel->text(), QStringLiteral("unrealx"));
    QCOMPARE(view->selectedItems().first().name(), firstName);
    QTest::keyClick(container, Qt::Key_Backspace);
    QCOMPARE(view->url(), directory.url());
    QTest::keyClick(container, Qt::Key_Tab);
    QCOMPARE(view->selectedItems().first().name(), QStringLiteral("export_UNREAL.py"));
    QTest::mouseClick(findLabel, Qt::LeftButton);
    QTRY_VERIFY(findLabel->hasFocus());
    QVERIFY(controller->isPersistentKeyboardSearchActive());
    QCOMPARE(findLabel->text(), QStringLiteral("unreal"));
    QTest::keyClick(findLabel, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClicks(findLabel, "build");
    QCOMPARE(view->selectedItems().first().name(), firstName);
    QCOMPARE(view->itemsCount(), 4);
    QTRY_COMPARE(highlightedItems(), 1);
    QTest::keyClick(findLabel, Qt::Key_A, Qt::ControlModifier);
    QApplication::clipboard()->setText(QStringLiteral("unreal"));
    QTest::keyClick(findLabel, Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(findLabel->text(), QStringLiteral("unreal"));
    QTRY_COMPARE(highlightedItems(), 3);
    QTest::keyClick(findLabel, Qt::Key_Tab);
    QCOMPARE(view->selectedItems().first().name(), QStringLiteral("export_UNREAL.py"));
    QVERIFY(findLabel->hasFocus());
    QTest::keyClick(findLabel, Qt::Key_Backspace);
    QCOMPARE(findLabel->text(), QStringLiteral("unrea"));
    QCOMPARE(view->url(), directory.url());
    QTest::keyClick(findLabel, Qt::Key_Return);
    QTRY_VERIFY(container->hasFocus());
    QVERIFY(controller->isPersistentKeyboardSearchActive());
    QTest::keyClick(container, Qt::Key_Escape);
    QVERIFY(!controller->isSearchAsYouTypeActive());
    QVERIFY(!findLabel->isVisible());
    QTRY_COMPARE(highlightedItems(), 0);
    QCOMPARE(view->selectedItems().size(), 1);
    QTest::keyClick(container, Qt::Key_Tab);
    QTRY_VERIFY(!container->hasFocus());

    view->setFocus();
    QTest::keyClicks(container, "unreal");
    QVERIFY(controller->isPersistentKeyboardSearchActive());
    QTest::keyClick(container, Qt::Key_Down);
    QVERIFY(!controller->isSearchAsYouTypeActive());
    QVERIFY(!findLabel->isVisible());
    QTest::keyClicks(container, "unreal");
    QVERIFY(controller->isPersistentKeyboardSearchActive());
    QTest::keyClick(container, Qt::Key_Backtab, Qt::ShiftModifier);
    QTRY_VERIFY(!container->hasFocus());
    QVERIFY(!controller->isSearchAsYouTypeActive());
    QVERIFY(!findLabel->isVisible());

    auto *viewContainer = m_mainWindow->activeViewContainer();
    FilterBar *filterBar = nullptr;
    const auto bars = viewContainer->findChildren<FilterBar *>();
    for (auto *bar : bars) {
        if (bar != findBar) {
            filterBar = bar;
        }
    }
    QVERIFY(filterBar);
    auto *filterInput = qobject_cast<QLineEdit *>(filterBar->inputWidget());
    QVERIFY(filterInput);
    viewContainer->setFilterBarVisible(true);
    QTRY_VERIFY(filterInput->hasFocus());
    QTest::keyClicks(filterInput, "*.py");
    QTRY_COMPARE(view->itemsCount(), 3);
    view->setFocus();
    QTest::keyClicks(container, "unreal");
    QVERIFY(findLabel->isVisible());
    QVERIFY(!filterBar->isVisible());
    QCOMPARE(view->itemsCount(), 3);
    QCOMPARE(filterInput->text(), QStringLiteral("*.py"));
    QTest::mouseClick(findLabel, Qt::LeftButton);
    QTRY_VERIFY(findLabel->hasFocus());
    QTest::keyClick(findLabel, Qt::Key_Escape);
    QVERIFY(!controller->isPersistentKeyboardSearchActive());
    QVERIFY(filterBar->isVisible());
    QCOMPARE(filterInput->text(), QStringLiteral("*.py"));
    QTRY_VERIFY(container->hasFocus());
    QTest::keyClicks(container, "unreal");
    auto *closeFind = findBar->findChild<QToolButton *>(QStringLiteral("close_find_bar"));
    QVERIFY(closeFind);
    QTest::mouseClick(closeFind, Qt::LeftButton);
    QVERIFY(!controller->isPersistentKeyboardSearchActive());
    QVERIFY(!findLabel->isVisible());
    QVERIFY(filterBar->isVisible());
    QCOMPARE(filterInput->text(), QStringLiteral("*.py"));
    QCOMPARE(view->itemsCount(), 3);
    QTRY_VERIFY(container->hasFocus());
    viewContainer->setFilterBarVisible(false);
    QTRY_COMPARE(view->itemsCount(), 4);
    QTest::keyClicks(container, "unreal");
    QTest::mouseClick(findLabel, Qt::LeftButton);
    QTRY_VERIFY(findLabel->hasFocus());
    QTest::keyClick(findLabel, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(findLabel, Qt::Key_Backspace);
    QVERIFY(!findBar->isEnabled());
    QVERIFY(!controller->isPersistentKeyboardSearchActive());
    QTRY_VERIFY(container->hasFocus());

    FoldersTabsSettingsPage preferences(nullptr);
    auto *matchAnywhere = preferences.findChild<QCheckBox *>(QStringLiteral("keyboard_search_match_anywhere"));
    QVERIFY(matchAnywhere);
    QVERIFY(matchAnywhere->isChecked());
    matchAnywhere->setChecked(false);
    QVERIFY(GeneralSettings::keyboardSearchMatchAnywhere());
    preferences.applySettings();
    QVERIFY(!GeneralSettings::keyboardSearchMatchAnywhere());
    preferences.restoreDefaults();
    QVERIFY(matchAnywhere->isChecked());
    QVERIFY(!GeneralSettings::keyboardSearchMatchAnywhere());
    view->readSettings();
    view->setFocus();
    QTRY_VERIFY(container->hasFocus());
    QTest::keyClicks(container, "unreal");
    QCOMPARE(view->selectedItems().first().name(), QStringLiteral("unreal.py"));
    QVERIFY(!controller->isPersistentKeyboardSearchActive());
    QVERIFY(!findLabel->isVisible());
    QTest::keyClick(container, Qt::Key_Tab);
    QTRY_VERIFY(!container->hasFocus());
}

void DolphinMainWindowTest::testSortBar_data()
{
    QTest::addColumn<int>("mode");
    QTest::addColumn<bool>("rightToLeft");
    QTest::newRow("icons") << int(DolphinView::IconsView) << false;
    QTest::newRow("compact") << int(DolphinView::CompactView) << false;
    QTest::newRow("icons-rtl") << int(DolphinView::IconsView) << true;
    QTest::newRow("compact-rtl") << int(DolphinView::CompactView) << true;
}

void DolphinMainWindowTest::testSortBar()
{
    QFETCH(int, mode);
    QFETCH(bool, rightToLeft);
    const bool previous = GeneralSettings::showSortBar();
    const bool previousGlobal = GeneralSettings::globalViewProps();
    const auto restore = qScopeGuard([previous, previousGlobal]() {
        GeneralSettings::setShowSortBar(previous);
        GeneralSettings::setGlobalViewProps(previousGlobal);
        GeneralSettings::self()->save();
    });
    GeneralSettings::setGlobalViewProps(false);
    GeneralSettings::setShowSortBar(true);
    GeneralSettings::self()->save();
    TestDir directory;
    directory.createFile(QStringLiteral("alpha.txt"));
    directory.createFile(QStringLiteral("beta.txt"));
    for (int index = 0; index < 60; ++index) {
        directory.createFile(QStringLiteral("sample-%1.txt").arg(index, 3, 10, QLatin1Char('0')));
    }
    m_mainWindow->openDirectories({directory.url(), directory.url()}, true);
    m_mainWindow->resize(1400, 720);
    m_mainWindow->show();
    auto *tab = m_mainWindow->m_tabWidget->currentTabPage();
    auto *view = tab->primaryViewContainer()->view();
    auto *other = tab->secondaryViewContainer()->view();
    view->setLayoutDirection(rightToLeft ? Qt::RightToLeft : Qt::LeftToRight);
    view->setViewMode(DolphinView::Mode(mode));
    QTRY_COMPARE(view->itemsCount(), 62);
    auto *bar = view->findChild<QHeaderView *>(QStringLiteral("dolphin_sort_bar"));
    QVERIFY(bar);
    QVERIFY(bar->isVisible());
    QVERIFY(!view->m_view->isHeaderVisible());
    QTRY_COMPARE(view->m_sortBarArea->height(), bar->height());
    QCOMPARE(bar->count(), 4);
    const QList<QByteArray> fields{"text", "size", "modificationtime", "type"};
    for (int section = 0; section < fields.size(); ++section) {
        QCOMPARE(bar->model()->headerData(section, Qt::Horizontal, Qt::UserRole).toByteArray(), fields.at(section));
        QCOMPARE(bar->model()->headerData(section, Qt::Horizontal).toString(), view->m_model->roleDescription(fields.at(section)));
    }
    QVERIFY(bar->sectionSize(2) > bar->sectionSize(0));
    const auto clickSection = [bar](int section) {
        QTest::mouseClick(bar->viewport(),
                          Qt::LeftButton,
                          {},
                          QPoint(bar->sectionViewportPosition(section) + bar->sectionSize(section) / 2, bar->height() / 2));
    };
    view->setSortRole("text");
    view->setSortOrder(Qt::AscendingOrder);
    QTRY_COMPARE(view->items().first().name(), QStringLiteral("alpha.txt"));
    const int nameWidth = bar->sectionSize(0);
    const QByteArray otherRole = other->sortRole();
    const Qt::SortOrder otherOrder = other->sortOrder();
    other->setActive(true);
    clickSection(0);
    QCOMPARE(m_mainWindow->activeViewContainer(), tab->primaryViewContainer());
    QCOMPARE(view->sortOrder(), Qt::DescendingOrder);
    QTRY_COMPARE(view->items().last().name(), QStringLiteral("alpha.txt"));
    QCOMPARE(other->sortRole(), otherRole);
    QCOMPARE(other->sortOrder(), otherOrder);
    clickSection(1);
    QCOMPARE(view->sortRole(), QByteArray("size"));
    QCOMPARE(bar->sortIndicatorSection(), 1);
    QCOMPARE(bar->sectionSize(0), nameWidth);
    view->setSortRole("modificationtime");
    QCOMPARE(bar->sortIndicatorSection(), 2);
    QCOMPARE(bar->sortIndicatorOrder(), view->sortOrder());
    const QPoint barPosition = bar->pos();
    view->m_container->horizontalScrollBar()->setValue(view->m_container->horizontalScrollBar()->maximum());
    view->m_container->verticalScrollBar()->setValue(view->m_container->verticalScrollBar()->maximum());
    QCOMPARE(bar->pos(), barPosition);
    QVERIFY(bar->geometry().bottom() < view->m_container->geometry().top());
    const QString screenshots = qEnvironmentVariable("DOLPHINPLUS_TEST_SCREENSHOT_DIR");
    if (!screenshots.isEmpty()) {
        QVERIFY(m_mainWindow->grab().save(screenshots + QStringLiteral("/sort-bar-%1-%2.png").arg(mode).arg(rightToLeft)));
    }
    m_mainWindow->resize(820, 520);
    QTRY_VERIFY(view->width() < 500);
    QVERIFY(bar->geometry().bottom() < view->m_container->geometry().top());
    if (!screenshots.isEmpty()) {
        QVERIFY(m_mainWindow->grab().save(screenshots + QStringLiteral("/sort-bar-narrow-%1-%2.png").arg(mode).arg(rightToLeft)));
    }
    view->setViewMode(DolphinView::DetailsView);
    QVERIFY(!bar->isVisible());
    QVERIFY(view->m_view->isHeaderVisible());
    view->setViewMode(DolphinView::Mode(mode));
    QVERIFY(bar->isVisible());
    QCOMPARE(view->sortRole(), QByteArray("modificationtime"));
}

void DolphinMainWindowTest::testSortBarPreferences()
{
    const bool previous = GeneralSettings::showSortBar();
    const auto restore = qScopeGuard([previous]() {
        GeneralSettings::setShowSortBar(previous);
        GeneralSettings::self()->save();
    });
    GeneralSettings::setShowSortBar(true);
    GeneralSettings::self()->save();
    TestDir directory;
    m_mainWindow->openDirectories({directory.url()}, false);
    m_mainWindow->show();
    auto *view = m_mainWindow->activeViewContainer()->view();
    view->setViewMode(DolphinView::IconsView);
    auto *bar = view->findChild<QHeaderView *>(QStringLiteral("dolphin_sort_bar"));
    QVERIFY(bar && bar->isVisible());
    {
        GeneralViewSettingsPage cancelled(directory.url(), nullptr);
        auto *checkbox = cancelled.findChild<QCheckBox *>(QStringLiteral("show_sort_bar"));
        QVERIFY(checkbox && checkbox->isChecked());
        checkbox->setChecked(false);
    }
    QVERIFY(GeneralSettings::showSortBar());
    GeneralViewSettingsPage page(directory.url(), nullptr);
    auto *checkbox = page.findChild<QCheckBox *>(QStringLiteral("show_sort_bar"));
    QVERIFY(checkbox);
    QSignalSpy changed(&page, &SettingsPageBase::changed);
    checkbox->setChecked(false);
    QVERIFY(!changed.isEmpty());
    page.applySettings();
    view->readSettings();
    QVERIFY(!GeneralSettings::showSortBar());
    QVERIFY(!bar->isVisible());
    view->setViewMode(DolphinView::CompactView);
    QVERIFY(!bar->isVisible());
    view->setViewMode(DolphinView::DetailsView);
    QVERIFY(view->m_view->isHeaderVisible());
    GeneralViewSettingsPage reopened(directory.url(), nullptr);
    QVERIFY(!reopened.findChild<QCheckBox *>(QStringLiteral("show_sort_bar"))->isChecked());
    page.restoreDefaults();
    QVERIFY(checkbox->isChecked());
    QVERIFY(!GeneralSettings::showSortBar());
    page.applySettings();
    view->readSettings();
    view->setViewMode(DolphinView::IconsView);
    QVERIFY(bar->isVisible());
}

void DolphinMainWindowTest::testSortBarFields()
{
    const QStringList previous = GeneralSettings::sortBarRoles();
    const auto restore = qScopeGuard([previous]() {
        GeneralSettings::setSortBarRoles(previous);
        GeneralSettings::self()->save();
    });
    const QStringList defaults{QStringLiteral("text"), QStringLiteral("size"), QStringLiteral("modificationtime"), QStringLiteral("type")};
    QCOMPARE(GeneralSettings::self()->findItem(QStringLiteral("SortBarRoles"))->getDefault().toStringList(), defaults);
    GeneralSettings::setSortBarRoles(defaults);
    GeneralSettings::self()->save();
    TestDir directory;
    m_mainWindow->openDirectories({directory.url(), directory.url()}, true);
    m_mainWindow->resize(1400, 720);
    m_mainWindow->show();
    auto *tab = m_mainWindow->m_tabWidget->currentTabPage();
    auto *view = tab->primaryViewContainer()->view();
    auto *other = tab->secondaryViewContainer()->view();
    view->setViewMode(DolphinView::IconsView);
    other->setViewMode(DolphinView::DetailsView);
    const auto detailsFields = other->m_view->visibleRoles();
    auto *bar = view->findChild<QHeaderView *>(QStringLiteral("dolphin_sort_bar"));
    QVERIFY(bar);
    bool hasGroups = false;
    bool hasNameToggle = false;
    bool selected = false;
    const auto choose = [&](const QByteArray &role, bool reset, bool details = false) {
        selected = false;
        QTimer::singleShot(0, bar, [&]() {
            auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu) {
                return;
            }
            for (auto *action : menu->actions()) {
                hasGroups |= action->menu() != nullptr;
                hasNameToggle |= action->data().toByteArray() == "text";
            }
            const QString screenshots = qEnvironmentVariable("DOLPHINPLUS_TEST_SCREENSHOT_DIR");
            if (!screenshots.isEmpty()) {
                menu->grab().save(screenshots + QStringLiteral("/sort-header-menu.png"));
            }
            for (auto *action : menu->actions()) {
                if ((reset && action->objectName() == QLatin1String("restore_sort_bar_fields")) || (!reset && action->data().toByteArray() == role)) {
                    selected = true;
                    QTest::mouseClick(menu, Qt::LeftButton, {}, menu->actionGeometry(action).center());
                    return;
                }
            }
            menu->close();
        });
        if (details) {
            other->slotHeaderContextMenuRequested(other->mapToGlobal(QPoint(10, 10)));
        } else {
            Q_EMIT bar->customContextMenuRequested(QPoint(10, 10));
        }
    };
    choose("creationtime", false);
    QVERIFY(selected);
    QVERIFY(hasGroups);
    QVERIFY(!hasNameToggle);
    QCOMPARE(bar->count(), 5);
    QVERIFY(GeneralSettings::sortBarRoles().contains(QStringLiteral("creationtime")));
    QCOMPARE(other->m_view->visibleRoles(), detailsFields + QList<QByteArray>{"creationtime"});
    GeneralSettings::self()->load();
    QVERIFY(GeneralSettings::sortBarRoles().contains(QStringLiteral("creationtime")));
    DolphinView reopened(directory.url(), nullptr);
    reopened.setViewMode(DolphinView::CompactView);
    auto *reopenedHeader = reopened.findChild<QHeaderView *>(QStringLiteral("dolphin_sort_bar"));
    QCOMPARE(reopenedHeader->count(), 5);
    choose("size", false, true);
    QVERIFY(selected);
    QCOMPARE(bar->count(), 4);
    QVERIFY(!GeneralSettings::sortBarRoles().contains(QStringLiteral("size")));
    QCOMPARE(reopenedHeader->count(), 4);
    QVERIFY(!other->visibleRoles().contains("size"));
    choose("comment", false);
    QVERIFY(selected);
    choose("accesstime", false);
    QVERIFY(selected);
    m_mainWindow->resize(820, 520);
    QTRY_VERIFY(view->m_sortBarArea->horizontalScrollBar()->maximum() > 0);
    QCOMPARE(view->m_sortBarArea->height(), bar->height() + view->m_sortBarArea->horizontalScrollBar()->sizeHint().height());
    view->m_sortBarArea->horizontalScrollBar()->setValue(view->m_sortBarArea->horizontalScrollBar()->maximum());
    QVERIFY(bar->mapTo(view->m_sortBarArea->viewport(), QPoint(bar->length(), 0)).x() <= view->m_sortBarArea->viewport()->width());
    choose({}, true, true);
    QVERIFY(selected);
    QCOMPARE(GeneralSettings::sortBarRoles(), defaults);
    QCOMPARE(bar->count(), 4);
    QTRY_COMPARE(view->m_sortBarArea->height(), bar->height());
    QCOMPARE(other->m_view->visibleRoles(), detailsFields);

    other->m_view->header()->setAutomaticColumnResizing(false);
    other->m_view->header()->setColumnWidth("size", 137);
    auto reordered = detailsFields;
    reordered.move(1, 3);
    other->m_view->setVisibleRoles(reordered);
    Q_EMIT other->m_view->visibleRolesChanged(reordered, detailsFields);
    QCOMPARE(other->visibleRoles(), reordered);
    QCOMPARE(bar->model()->headerData(3, Qt::Horizontal, Qt::UserRole).toByteArray(), QByteArray("size"));
    QCOMPARE(ViewProperties(other->viewPropertiesUrl()).headerColumnWidths().at(3), 137);
    GeneralSettings::self()->load();
    TestDir destination;
    other->setUrl(destination.url());
    other->setViewMode(DolphinView::DetailsView);
    QCOMPARE(other->visibleRoles(), reordered);
    reopened.setViewMode(DolphinView::DetailsView);
    QCOMPARE(reopened.visibleRoles(), reordered);

    choose("creationtime", false, true);
    QVERIFY(selected);
    ViewPropertiesDialog properties(other);
    auto *fields = properties.findChild<QListWidget *>();
    QVERIFY(fields);
    const auto created = fields->findItems(other->m_model->roleDescription("creationtime"), Qt::MatchExactly);
    QCOMPARE(created.size(), 1);
    QCOMPARE(created.first()->checkState(), Qt::Checked);
    created.first()->setCheckState(Qt::Unchecked);
    properties.accept();
    QVERIFY(!GeneralSettings::sortBarRoles().contains(QStringLiteral("creationtime")));
    QCOMPARE(bar->count(), 4);
    choose({}, true, true);
    QVERIFY(selected);
    QCOMPARE(GeneralSettings::sortBarRoles(), defaults);
}

void DolphinMainWindowTest::testPreferredViewMode_data()
{
    QTest::addColumn<int>("preference");
    QTest::addColumn<int>("expectedMode");
    QTest::addColumn<bool>("global");
    for (bool global : {false, true}) {
        const char *suffix = global ? "-global" : "-local";
        QTest::addRow("last-used%s", suffix) << int(GeneralSettings::EnumPreferredViewMode::LastUsed) << int(DolphinView::DetailsView) << global;
        QTest::addRow("icons%s", suffix) << int(GeneralSettings::EnumPreferredViewMode::Icons)
                                         << int(global ? DolphinView::IconsView : DolphinView::DetailsView) << global;
        QTest::addRow("compact%s", suffix) << int(GeneralSettings::EnumPreferredViewMode::Compact)
                                           << int(global ? DolphinView::CompactView : DolphinView::DetailsView) << global;
        QTest::addRow("details%s", suffix) << int(GeneralSettings::EnumPreferredViewMode::Details) << int(DolphinView::DetailsView) << global;
    }
}

void DolphinMainWindowTest::testPreferredViewMode()
{
    QFETCH(int, preference);
    QFETCH(int, expectedMode);
    QFETCH(bool, global);
    const int previousPreference = GeneralSettings::preferredViewMode();
    const bool previousGlobal = GeneralSettings::globalViewProps();
    const bool previousDynamic = GeneralSettings::dynamicView();
    ViewProperties savedGlobal(QUrl::fromLocalFile(QDir::homePath()));
    savedGlobal.setAutoSaveEnabled(false);
    const auto restore = qScopeGuard([&]() {
        GeneralSettings::setPreferredViewMode(previousPreference);
        GeneralSettings::setGlobalViewProps(previousGlobal);
        GeneralSettings::setDynamicView(previousDynamic);
        GeneralSettings::self()->save();
        if (previousGlobal) {
            ViewProperties props(QUrl::fromLocalFile(QDir::homePath()));
            props.setDirProperties(savedGlobal);
        }
    });
    GeneralSettings::setPreferredViewMode(preference);
    GeneralSettings::setGlobalViewProps(global);
    GeneralSettings::setDynamicView(false);
    GeneralSettings::self()->save();
    TestDir directory;
    directory.createDir(QStringLiteral("child"));
    const QUrl child = QUrl::fromLocalFile(directory.filePath(QStringLiteral("child")));
    QPixmap image(16, 16);
    image.fill(Qt::red);
    QVERIFY(image.save(directory.filePath(QStringLiteral("child/image.png"))));
    for (const QUrl &url : {directory.url(), child}) {
        ViewProperties props(url);
        props.setViewMode(DolphinView::DetailsView);
    }
    m_mainWindow->openDirectories({directory.url()}, false);
    auto *container = m_mainWindow->activeViewContainer();
    auto *view = container->view();
    QCOMPARE(view->viewMode(), expectedMode);
    const auto temporaryMode = expectedMode == DolphinView::DetailsView ? DolphinView::CompactView : DolphinView::DetailsView;
    view->setViewMode(temporaryMode);
    QCOMPARE(view->viewMode(), temporaryMode);
    view->reload();
    QCOMPARE(view->viewMode(), temporaryMode);
    const bool lastUsed = preference == GeneralSettings::EnumPreferredViewMode::LastUsed;
    container->setUrl(child);
    QTRY_COMPARE(view->itemsCount(), 1);
    view->applyDynamicView();
    QCOMPARE(view->viewMode(), lastUsed && global ? int(temporaryMode) : expectedMode);
    container->setUrl(directory.url());
    QCOMPARE(view->viewMode(), lastUsed || !global ? int(temporaryMode) : expectedMode);
    view->setViewMode(temporaryMode);
    auto *originalTab = m_mainWindow->m_tabWidget->currentTabPage();
    auto *newTab = m_mainWindow->m_tabWidget->openNewTab(directory.url());
    QCOMPARE(newTab->primaryViewContainer()->view()->viewMode(), lastUsed || !global ? int(temporaryMode) : expectedMode);
    m_mainWindow->m_tabWidget->setCurrentIndex(m_mainWindow->m_tabWidget->indexOf(newTab));
    m_mainWindow->m_tabWidget->setCurrentIndex(m_mainWindow->m_tabWidget->indexOf(originalTab));
    QCOMPARE(view->viewMode(), temporaryMode);
    DolphinMainWindow newWindow;
    newWindow.openDirectories({directory.url()}, false);
    QCOMPARE(newWindow.activeViewContainer()->view()->viewMode(), lastUsed || !global ? int(temporaryMode) : expectedMode);
    GeneralSettings::self()->load();
    QCOMPARE(GeneralSettings::preferredViewMode(), preference);
}

void DolphinMainWindowTest::testDisplayStyleFallbackAndMedia_data()
{
    QTest::addColumn<bool>("remember");
    QTest::addColumn<bool>("dynamic");
    QTest::newRow("fixed") << false << false;
    QTest::newRow("fixed-media") << false << true;
    QTest::newRow("remembered") << true << false;
    QTest::newRow("remembered-media") << true << true;
}

void DolphinMainWindowTest::testDisplayStyleFallbackAndMedia()
{
    QFETCH(bool, remember);
    QFETCH(bool, dynamic);
    const int previousPreference = GeneralSettings::preferredViewMode();
    const bool previousGlobal = GeneralSettings::globalViewProps();
    const bool previousDynamic = GeneralSettings::dynamicView();
    const auto restore = qScopeGuard([&]() {
        GeneralSettings::setPreferredViewMode(previousPreference);
        GeneralSettings::setGlobalViewProps(previousGlobal);
        GeneralSettings::setDynamicView(previousDynamic);
        GeneralSettings::self()->save();
    });
    GeneralSettings::setPreferredViewMode(GeneralSettings::EnumPreferredViewMode::Details);
    GeneralSettings::setGlobalViewProps(false);
    GeneralSettings::setDynamicView(dynamic);
    TestDir directory;
    directory.createDir(QStringLiteral("plain"));
    directory.createDir(QStringLiteral("media"));
    directory.createDir(QStringLiteral("saved"));
    const QUrl plain = QUrl::fromLocalFile(directory.filePath(QStringLiteral("plain")));
    const QUrl media = QUrl::fromLocalFile(directory.filePath(QStringLiteral("media")));
    const QUrl saved = QUrl::fromLocalFile(directory.filePath(QStringLiteral("saved")));
    QPixmap image(16, 16);
    image.fill(Qt::red);
    QVERIFY(image.save(directory.filePath(QStringLiteral("media/image.png"))));
    QVERIFY(image.save(directory.filePath(QStringLiteral("saved/image.png"))));
    {
        ViewProperties props(saved);
        props.setViewMode(DolphinView::CompactView);
    }
    GeneralSettings::setGlobalViewProps(!remember);
    GeneralSettings::self()->save();
    m_mainWindow->openDirectories({plain}, false);
    auto *container = m_mainWindow->activeViewContainer();
    auto *view = container->view();
    QCOMPARE(view->viewMode(), DolphinView::DetailsView);
    if (remember) {
        GeneralSettings::setPreferredViewMode(GeneralSettings::EnumPreferredViewMode::Icons);
        QCOMPARE(ViewProperties(plain).viewMode(), DolphinView::IconsView);
        GeneralSettings::setPreferredViewMode(GeneralSettings::EnumPreferredViewMode::Details);
    }
    container->setUrl(media);
    QTRY_COMPARE(view->itemsCount(), 1);
    view->applyDynamicView();
    QCOMPARE(view->viewMode(), dynamic ? DolphinView::IconsView : DolphinView::DetailsView);
    container->setUrl(plain);
    QCOMPARE(view->viewMode(), DolphinView::DetailsView);
    container->setUrl(saved);
    QTRY_COMPARE(view->itemsCount(), 1);
    view->applyDynamicView();
    QCOMPARE(view->viewMode(), dynamic ? DolphinView::IconsView : remember ? DolphinView::CompactView : DolphinView::DetailsView);
    if (dynamic) {
        view->setViewMode(DolphinView::DetailsView);
        view->reload();
        QTRY_COMPARE(view->itemsCount(), 1);
        QCOMPARE(view->viewMode(), remember ? DolphinView::DetailsView : DolphinView::IconsView);
    }
}

void DolphinMainWindowTest::testPreferredViewPreferences()
{
    const int previous = GeneralSettings::preferredViewMode();
    const bool previousGlobal = GeneralSettings::globalViewProps();
    const bool previousDynamic = GeneralSettings::dynamicView();
    const auto restore = qScopeGuard([=]() {
        GeneralSettings::setPreferredViewMode(previous);
        GeneralSettings::setGlobalViewProps(previousGlobal);
        GeneralSettings::setDynamicView(previousDynamic);
        GeneralSettings::self()->save();
    });
    GeneralSettings::setPreferredViewMode(GeneralSettings::EnumPreferredViewMode::LastUsed);
    GeneralSettings::setGlobalViewProps(true);
    GeneralSettings::setDynamicView(false);
    GeneralSettings::self()->save();
    TestDir directory;
    {
        GeneralViewSettingsPage cancelled(directory.url(), nullptr);
        auto *combo = cancelled.findChild<QComboBox *>(QStringLiteral("preferred_view_mode"));
        QVERIFY(combo);
        QCOMPARE(combo->count(), 4);
        QCOMPARE(combo->currentData().toInt(), int(GeneralSettings::EnumPreferredViewMode::LastUsed));
        combo->setCurrentIndex(combo->findData(GeneralSettings::EnumPreferredViewMode::Icons));
        auto *remember = cancelled.findChild<QCheckBox *>(QStringLiteral("remember_display_style"));
        auto *dynamic = cancelled.findChild<QCheckBox *>(QStringLiteral("dynamic_view"));
        QVERIFY(remember);
        QVERIFY(dynamic);
        QVERIFY(dynamic->isEnabled());
        remember->setChecked(true);
        dynamic->setChecked(true);
    }
    QCOMPARE(GeneralSettings::preferredViewMode(), int(GeneralSettings::EnumPreferredViewMode::LastUsed));
    QVERIFY(GeneralSettings::globalViewProps());
    QVERIFY(!GeneralSettings::dynamicView());
    GeneralViewSettingsPage page(directory.url(), nullptr);
    auto *combo = page.findChild<QComboBox *>(QStringLiteral("preferred_view_mode"));
    QVERIFY(combo);
    QSignalSpy changed(&page, &SettingsPageBase::changed);
    combo->setCurrentIndex(combo->findData(GeneralSettings::EnumPreferredViewMode::Compact));
    auto *remember = page.findChild<QCheckBox *>(QStringLiteral("remember_display_style"));
    auto *dynamic = page.findChild<QCheckBox *>(QStringLiteral("dynamic_view"));
    QVERIFY(remember);
    QVERIFY(dynamic);
    QVERIFY(dynamic->isEnabled());
    remember->setChecked(true);
    dynamic->setChecked(true);
    QVERIFY(!changed.isEmpty());
    page.applySettings();
    GeneralSettings::self()->load();
    QCOMPARE(GeneralSettings::preferredViewMode(), int(GeneralSettings::EnumPreferredViewMode::Compact));
    QVERIFY(!GeneralSettings::globalViewProps());
    QVERIFY(GeneralSettings::dynamicView());
    GeneralViewSettingsPage reopened(directory.url(), nullptr);
    QVERIFY(reopened.findChild<QCheckBox *>(QStringLiteral("remember_display_style"))->isChecked());
    QVERIFY(reopened.findChild<QCheckBox *>(QStringLiteral("dynamic_view"))->isChecked());
    QVERIFY(reopened.findChild<QCheckBox *>(QStringLiteral("dynamic_view"))->isEnabled());
    QCOMPARE(reopened.findChild<QComboBox *>(QStringLiteral("preferred_view_mode"))->currentData().toInt(),
             int(GeneralSettings::EnumPreferredViewMode::Compact));
    page.restoreDefaults();
    QCOMPARE(combo->currentData().toInt(), int(GeneralSettings::EnumPreferredViewMode::LastUsed));
    QCOMPARE(GeneralSettings::preferredViewMode(), int(GeneralSettings::EnumPreferredViewMode::Compact));
    QVERIFY(!GeneralSettings::globalViewProps());
    QVERIFY(GeneralSettings::dynamicView());
    page.applySettings();
    QCOMPARE(GeneralSettings::preferredViewMode(), int(GeneralSettings::EnumPreferredViewMode::LastUsed));
    const QString screenshots = qEnvironmentVariable("DOLPHINPLUS_TEST_SCREENSHOT_DIR");
    if (!screenshots.isEmpty()) {
        page.show();
        QVERIFY(page.grab().save(QDir(screenshots).filePath(QStringLiteral("preferred-view-settings.png"))));
    }
}

void DolphinMainWindowTest::testRequestedTabIsActivated_data()
{
    QTest::addColumn<bool>("atEnd");
    QTest::newRow("after-current") << false;
    QTest::newRow("at-end") << true;
}

void DolphinMainWindowTest::testRequestedTabIsActivated()
{
    QFETCH(bool, atEnd);
    const bool previous = GeneralSettings::openNewTabAfterLastTab();
    const auto restore = qScopeGuard([previous]() {
        GeneralSettings::setOpenNewTabAfterLastTab(previous);
    });
    GeneralSettings::setOpenNewTabAfterLastTab(atEnd);
    TestDir directory;
    directory.createDir(QStringLiteral("child"));
    m_mainWindow->openDirectories({directory.url()}, false);
    auto *original = m_mainWindow->activeViewContainer();
    QTRY_COMPARE(original->view()->itemsCount(), 1);
    const QUrl child = QUrl::fromLocalFile(directory.filePath(QStringLiteral("child")));
    m_mainWindow->m_tabWidget->openNewTab(directory.url());
    QCOMPARE(m_mainWindow->activeViewContainer(), original);
    m_mainWindow->show();
    m_mainWindow->QWidget::activateWindow();
    QTRY_VERIFY(m_mainWindow->isActiveWindow());
    auto *container = original->view()->findChild<KItemListContainer *>();
    QVERIFY(container);
    auto *graphics = qobject_cast<QGraphicsView *>(container->viewport());
    QVERIFY(graphics);
    auto *itemView = container->controller()->view();
    QTRY_VERIFY(!itemView->itemContextRect(0).isEmpty());
    const QPoint position = graphics->mapFromScene(itemView->mapToScene(itemView->itemContextRect(0).center()));
    QTest::mouseClick(graphics->viewport(), Qt::MiddleButton, Qt::NoModifier, position);
    QTRY_COMPARE(m_mainWindow->m_tabWidget->count(), 3);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), atEnd ? 2 : 1);
    QVERIFY(m_mainWindow->activeViewContainer() != original);
    QCOMPARE(m_mainWindow->activeViewContainer()->url(), child);
    QCOMPARE(original->url(), directory.url());
}

void DolphinMainWindowTest::testSiblingNavigation()
{
    TestDir directory;
    for (const QString &name :
         {QStringLiteral("Folder 1"), QStringLiteral("folder 2"), QStringLiteral("Folder 10"), QStringLiteral("Folder 20 #%"), QStringLiteral(".hidden")}) {
        directory.createDir(name);
    }
    directory.createFile(QStringLiteral("Folder 3"));
    const auto folderUrl = [&directory](const QString &name) {
        return QUrl::fromLocalFile(directory.filePath(name));
    };
    const QUrl first = folderUrl(QStringLiteral("Folder 1"));
    const QUrl second = folderUrl(QStringLiteral("folder 2"));
    const QUrl third = folderUrl(QStringLiteral("Folder 10"));
    const QUrl last = folderUrl(QStringLiteral("Folder 20 #%"));
    m_mainWindow->openDirectories({first}, false);
    auto *container = m_mainWindow->activeViewContainer();
    auto *next = m_mainWindow->actionCollection()->action(QStringLiteral("go_next_sibling"));
    auto *previous = m_mainWindow->actionCollection()->action(QStringLiteral("go_previous_sibling"));
    QVERIFY(next);
    QVERIFY(previous);
    QVERIFY(next->shortcuts().isEmpty());
    QVERIFY(previous->shortcuts().isEmpty());
    QTRY_VERIFY(next->isEnabled());
    QTRY_VERIFY(!m_mainWindow->actionCollection()->action(QStringLiteral("stop"))->isEnabled());
    const int tabCount = m_mainWindow->m_tabWidget->count();
    const int historySize = container->urlNavigatorInternalWithHistory()->historySize();

    previous->trigger();
    QTRY_VERIFY(m_mainWindow->m_siblingNavigationJob.isNull());
    QCOMPARE(container->url(), first);
    QCOMPARE(container->urlNavigatorInternalWithHistory()->historySize(), historySize);

    next->trigger();
    const QPointer<KIO::ListJob> pendingJob = m_mainWindow->m_siblingNavigationJob;
    QVERIFY(pendingJob);
    QVERIFY(!next->isEnabled());
    QVERIFY(!previous->isEnabled());
    next->trigger();
    QCOMPARE(m_mainWindow->m_siblingNavigationJob, pendingJob);
    QTRY_COMPARE(container->url(), second);
    QTRY_VERIFY(next->isEnabled());
    QTRY_VERIFY(!m_mainWindow->actionCollection()->action(QStringLiteral("stop"))->isEnabled());
    QCOMPARE(m_mainWindow->m_tabWidget->count(), tabCount);
    QCOMPARE(m_mainWindow->activeViewContainer(), container);

    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->trigger();
    QTRY_COMPARE(container->url(), first);
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Forward))->trigger();
    QTRY_COMPARE(container->url(), second);
    next->trigger();
    QTRY_COMPARE(container->url(), third);
    next->trigger();
    QTRY_COMPARE(container->url(), last);
    next->trigger();
    QTRY_VERIFY(m_mainWindow->m_siblingNavigationJob.isNull());
    QCOMPARE(container->url(), last);
    previous->trigger();
    QTRY_COMPARE(container->url(), third);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), tabCount);

    container->setUrl(folderUrl(QStringLiteral(".hidden")));
    QVERIFY(!next->isEnabled());
    QVERIFY(!previous->isEnabled());
    container->setUrl(QUrl::fromLocalFile(QDir::rootPath()));
    QVERIFY(!next->isEnabled());
    QVERIFY(!previous->isEnabled());
    container->setUrl(QUrl(QStringLiteral("trash:/")));
    QVERIFY(!next->isEnabled());
    QVERIFY(!previous->isEnabled());
}

void DolphinMainWindowTest::testSiblingNavigationCancellation()
{
    TestDir directory;
    directory.createDir(QStringLiteral("Folder 1"));
    directory.createDir(QStringLiteral("Folder 2"));
    directory.createDir(QStringLiteral("Folder 3"));
    const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("Folder 1")));
    const QUrl third = QUrl::fromLocalFile(directory.filePath(QStringLiteral("Folder 3")));
    m_mainWindow->openDirectories({first}, false);
    auto *container = m_mainWindow->activeViewContainer();
    auto *next = m_mainWindow->actionCollection()->action(QStringLiteral("go_next_sibling"));
    next->trigger();
    QPointer<KIO::ListJob> cancelledJob = m_mainWindow->m_siblingNavigationJob;
    QVERIFY(cancelledJob);
    container->setUrl(third);
    QVERIFY(m_mainWindow->m_siblingNavigationJob.isNull());
    QTRY_VERIFY(cancelledJob.isNull());
    QCOMPARE(container->url(), third);
    QTRY_VERIFY(next->isEnabled());

    next->trigger();
    cancelledJob = m_mainWindow->m_siblingNavigationJob;
    QVERIFY(cancelledJob);
    m_mainWindow->m_tabWidget->openNewActivatedTab(first);
    QVERIFY(m_mainWindow->m_siblingNavigationJob.isNull());
    QTRY_VERIFY(cancelledJob.isNull());
    QCOMPARE(container->url(), third);
    QCOMPARE(m_mainWindow->activeViewContainer()->url(), first);
    QTRY_VERIFY(next->isEnabled());
}

void DolphinMainWindowTest::testSiblingNavigationSplitView()
{
    TestDir directory;
    directory.createDir(QStringLiteral("left/Folder 1"));
    directory.createDir(QStringLiteral("left/Folder 2"));
    directory.createDir(QStringLiteral("right/Other"));
    const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("left/Folder 1")));
    const QUrl second = QUrl::fromLocalFile(directory.filePath(QStringLiteral("left/Folder 2")));
    const QUrl other = QUrl::fromLocalFile(directory.filePath(QStringLiteral("right/Other")));
    m_mainWindow->openDirectories({first, other}, true);
    auto *tab = m_mainWindow->m_tabWidget->currentTabPage();
    auto *primary = tab->primaryViewContainer();
    auto *secondary = tab->secondaryViewContainer();
    QVERIFY(secondary);
    primary->setActive(true);
    QCOMPARE(m_mainWindow->activeViewContainer(), primary);
    auto *next = m_mainWindow->actionCollection()->action(QStringLiteral("go_next_sibling"));
    next->trigger();
    QTRY_COMPARE(primary->url(), second);
    QCOMPARE(secondary->url(), other);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 1);
    QVERIFY(tab->splitViewEnabled());

    primary->setUrl(first);
    next->trigger();
    const QPointer<KIO::ListJob> cancelledJob = m_mainWindow->m_siblingNavigationJob;
    QVERIFY(cancelledJob);
    secondary->setActive(true);
    QVERIFY(m_mainWindow->m_siblingNavigationJob.isNull());
    QTRY_VERIFY(cancelledJob.isNull());
    QCOMPARE(primary->url(), first);
    QCOMPARE(secondary->url(), other);
    QCOMPARE(m_mainWindow->activeViewContainer(), secondary);
    QTRY_VERIFY(next->isEnabled());
}

void DolphinMainWindowTest::testSiblingNavigationSymlink()
{
#ifndef Q_OS_UNIX
    QSKIP("This test requires directory symlinks.");
#else
    TestDir directory;
    TestDir target;
    directory.createDir(QStringLiteral("Folder 1"));
    directory.createDir(QStringLiteral("Folder 3"));
    const QString linkPath = directory.filePath(QStringLiteral("Folder 2"));
    QVERIFY(QFile::link(target.path(), linkPath));
    const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("Folder 1")));
    m_mainWindow->openDirectories({first}, false);
    auto *container = m_mainWindow->activeViewContainer();
    auto *next = m_mainWindow->actionCollection()->action(QStringLiteral("go_next_sibling"));
    next->trigger();
    QTRY_COMPARE(container->url(), QUrl::fromLocalFile(linkPath));
    next->trigger();
    QTRY_COMPARE(container->url(), QUrl::fromLocalFile(directory.filePath(QStringLiteral("Folder 3"))));
#endif
}

void DolphinMainWindowTest::testGoActions()
{
    QScopedPointer<TestDir> testDir{new TestDir()};
    testDir->createDir("a");
    testDir->createDir("b");
    testDir->createDir("b/b-1");
    testDir->createFile("b/b-2");
    testDir->createDir("c");
    const QUrl childDirUrl(QDir::cleanPath(testDir->url().toString() + "/b"));
    m_mainWindow->openDirectories({childDirUrl}, false); // Open "b" dir
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());
    QVERIFY(!m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Forward))->isEnabled());

    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Up))->trigger();
    /**
     * Now, after going "up" in the file hierarchy (to "testDir"), the folder one has emerged from ("b") should have keyboard focus.
     * This is especially important when a user wants to peek into multiple folders in quick succession.
     */
    QSignalSpy spyDirectoryLoadingCompleted(m_mainWindow->m_activeViewContainer->view(), &DolphinView::directoryLoadingCompleted);
    QVERIFY(spyDirectoryLoadingCompleted.wait());
    QVERIFY(QTest::qWaitFor([&]() {
        return !m_mainWindow->actionCollection()->action(QStringLiteral("stop"))->isEnabled();
    })); // "Stop" command should be disabled because it finished loading
    const QUrl parentDirUrl = m_mainWindow->activeViewContainer()->url();
    QVERIFY(parentDirUrl != childDirUrl);

    auto currentItemUrl = [this]() {
        const int currentIndex = m_mainWindow->m_activeViewContainer->view()->m_container->controller()->selectionManager()->currentItem();
        const KFileItem currentItem = m_mainWindow->m_activeViewContainer->view()->m_model->fileItem(currentIndex);
        return currentItem.url();
    };

    QTRY_COMPARE(currentItemUrl(), childDirUrl); // The item we just emerged from should now have keyboard focus.
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1); // …and it should be selected, too.
    // Pressing arrow keys should not only move the keyboard focus but also select the item.
    // We press "Down" to select "c" below and then "Up" so the folder "b" we just emerged from is selected for the first time.
    m_mainWindow->actionCollection()->action(QStringLiteral("compact"))->trigger();
    QTest::keyClick(m_mainWindow->activeViewContainer()->view()->m_container, Qt::Key::Key_Down, Qt::NoModifier);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1);
    QVERIFY2(currentItemUrl() != childDirUrl, "The current item didn't change after pressing the 'Down' key.");
    QTest::keyClick(m_mainWindow->activeViewContainer()->view()->m_container, Qt::Key::Key_Up, Qt::NoModifier);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1);
    QCOMPARE(currentItemUrl(), childDirUrl); // After pressing 'Down' and then 'Up' we should be back where we were.

    // Enter the child folder "b".
    QTest::keyClick(m_mainWindow->activeViewContainer()->view()->m_container, Qt::Key::Key_Enter, Qt::NoModifier);
    QVERIFY(spyDirectoryLoadingCompleted.wait());
    QCOMPARE(m_mainWindow->activeViewContainer()->url(), childDirUrl);
    QVERIFY(m_mainWindow->isUrlOpen(childDirUrl.toString()));

    // Go back to the parent folder.
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->trigger();
    QVERIFY(spyDirectoryLoadingCompleted.wait());
    QCOMPARE(m_mainWindow->activeViewContainer()->url(), parentDirUrl);
    QVERIFY(m_mainWindow->isUrlOpen(parentDirUrl.toString()));
    // Going 'Back' means that the view should be in the same state it was in when we left.
    QTRY_COMPARE(currentItemUrl(), childDirUrl); // The item we last interacted with in this location should still have keyboard focus.
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().constFirst().url(), childDirUrl); // It should still be selected.

    // Open a new tab for the "b" child dir and verify that this doesn't interfere with anything.
    QTest::keyClick(m_mainWindow->activeViewContainer()->view()->m_container, Qt::Key::Key_Enter, Qt::ControlModifier); // Open new inactive tab
    QVERIFY(m_mainWindow->m_tabWidget->count() == 2);
    QCOMPARE(m_mainWindow->activeViewContainer()->url(), parentDirUrl);
    QVERIFY(m_mainWindow->isUrlOpen(parentDirUrl.toString()));
    QVERIFY(!m_mainWindow->actionCollection()->action(QStringLiteral("undo_close_tab"))->isEnabled());

    // Go forward to the child folder.
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Forward))->trigger();
    QVERIFY(spyDirectoryLoadingCompleted.wait());
    QCOMPARE(m_mainWindow->activeViewContainer()->url(), childDirUrl);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 0); // There was no action in this view yet that would warrant a selection.
    QCOMPARE(currentItemUrl(), QUrl(QDir::cleanPath(testDir->url().toString() + "/b/b-1"))); // The first item in the view should have keyboard focus.

    // Press the 'Down' key in the child folder.
    QTest::keyClick(m_mainWindow->activeViewContainer()->view()->m_container, Qt::Key::Key_Down, Qt::NoModifier);
    // The second item in the view should have keyboard focus and be selected.
    const QUrl secondItemInChildFolderUrl{QDir::cleanPath(testDir->url().toString() + "/b/b-2")};
    QCOMPARE(currentItemUrl(), secondItemInChildFolderUrl);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().constFirst().url(), secondItemInChildFolderUrl);

    // Go back to the parent folder and then re-enter the child folder.
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->trigger();
    QVERIFY(spyDirectoryLoadingCompleted.wait());
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Forward))->trigger();
    QVERIFY(spyDirectoryLoadingCompleted.wait());
    QCOMPARE(m_mainWindow->activeViewContainer()->url(), childDirUrl);
    // The state of the view should be identical to how it was before we triggered "Back" and then "Forward".
    QTRY_COMPARE(currentItemUrl(), secondItemInChildFolderUrl);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().constFirst().url(), secondItemInChildFolderUrl);

    // Go back to the parent folder.
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->trigger();
    QVERIFY(spyDirectoryLoadingCompleted.wait());
    QCOMPARE(m_mainWindow->activeViewContainer()->url(), parentDirUrl);
    QVERIFY(m_mainWindow->isUrlOpen(parentDirUrl.toString()));

    // Close current tab and see if the "go" actions are correctly disabled in the remaining tab that was never active until now and shows the "b" dir
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Close))->trigger(); // Close current tab
    QVERIFY(m_mainWindow->m_tabWidget->count() == 1);
    QCOMPARE(m_mainWindow->activeViewContainer()->url(), childDirUrl);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 0); // There was no action in this tab yet that would warrant a selection.
    QVERIFY(!m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->isEnabled());
    QVERIFY(!m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Forward))->isEnabled());
    QVERIFY(m_mainWindow->actionCollection()->action(QStringLiteral("undo_close_tab"))->isEnabled());
}

void DolphinMainWindowTest::testImageViewerReturn()
{
    if (!DolphinImageViewer::supportsMimeType(QStringLiteral("image/png"))) {
        QSKIP("Gwenview's image KPart is not installed.");
    }
    TestDir directory;
    directory.createDir(QStringLiteral("other"));
    directory.createFile(QStringLiteral("notes.txt"));
    QImage image(80, 60, QImage::Format_RGB32);
    image.fill(Qt::red);
    for (const QString &name :
         {QStringLiteral("photo 1.png"), QStringLiteral("photo 2 #%.png"), QStringLiteral("photo 10.png"), QStringLiteral("hidden.png")}) {
        QVERIFY(image.save(directory.filePath(name)));
    }
    const QUrl other = QUrl::fromLocalFile(directory.filePath(QStringLiteral("other")));
    m_mainWindow->openDirectories({directory.url(), other}, true);
    m_mainWindow->show();
    auto *tab = m_mainWindow->m_tabWidget->currentTabPage();
    auto *origin = tab->primaryViewContainer();
    auto *secondary = tab->secondaryViewContainer();
    auto *view = origin->view();
    origin->setActive(true);
    QTRY_COMPARE(view->itemsCount(), 6);
    view->setNameFilter(QStringLiteral("photo"));
    view->setSortOrder(Qt::DescendingOrder);
    QTRY_COMPARE(view->itemsCount(), 3);
    const auto images = view->items();
    const int historySize = origin->urlNavigatorInternalWithHistory()->historySize();
    QSignalSpy reloads(view, &DolphinView::directoryLoadingStarted);
    QVERIFY(view->selectAndRevealUrl(images.first().url()));
    Q_EMIT view->itemActivated(images.first());
    QPointer<DolphinImageViewer> viewer = origin->m_imageViewer;
    QVERIFY(viewer);
    QCOMPARE(viewer->currentUrl(), images.first().url());
    QTRY_VERIFY(viewer->isActiveWindow());
    QVERIFY(viewer->windowHandle());
    QVERIFY(!viewer->windowHandle()->transientParent());
    m_mainWindow->QWidget::activateWindow();
    QTRY_COMPARE(QGuiApplication::focusWindow(), m_mainWindow->windowHandle());
    QVERIFY(viewer->isVisible());
    viewer->activateWindow();
    QTRY_COMPARE(QGuiApplication::focusWindow(), viewer->windowHandle());
    viewer->setFocus();
    QTest::keyClick(viewer, Qt::Key_Right);
    QCOMPARE(viewer->currentUrl(), images.at(1).url());
    secondary->setActive(true);
    m_mainWindow->m_tabWidget->openNewActivatedTab(other);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 1);
    viewer->activateWindow();
    QTRY_VERIFY(viewer->isActiveWindow());
    QTest::keyClick(viewer, Qt::Key_Return);
    QTRY_VERIFY(viewer.isNull());
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 0);
    QCOMPARE(m_mainWindow->activeViewContainer(), origin);
    QCOMPARE(view->selectedItems().urlList(), QList<QUrl>{images.at(1).url()});
    const auto *selection = view->m_container->controller()->selectionManager();
    QCOMPARE(view->m_model->fileItem(selection->currentItem()).url(), images.at(1).url());
    QCOMPARE(secondary->url(), other);
    QVERIFY(secondary->view()->selectedItems().isEmpty());
    QCOMPARE(origin->urlNavigatorInternalWithHistory()->historySize(), historySize);
    QCOMPARE(reloads.count(), 0);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 2);
}

void DolphinMainWindowTest::testImageViewerSiblingReturn_data()
{
    QTest::addColumn<bool>("roundTrip");
    QTest::addColumn<bool>("trashLast");
    QTest::newRow("sibling-folder") << false << false;
    QTest::newRow("original-folder-filtered-image") << true << false;
    QTest::newRow("trash-last-image-in-sibling-folder") << false << true;
}

void DolphinMainWindowTest::testImageViewerSiblingReturn()
{
    QFETCH(bool, roundTrip);
    QFETCH(bool, trashLast);
    if (!DolphinImageViewer::supportsMimeType(QStringLiteral("image/png"))) {
        QSKIP("Gwenview's image KPart is not installed.");
    }
    TestDir directory;
    directory.createDir(QStringLiteral("folder 1"));
    directory.createDir(QStringLiteral("folder 2 #%"));
    const QUrl firstFolder = QUrl::fromLocalFile(directory.filePath(QStringLiteral("folder 1")));
    const QUrl secondFolder = QUrl::fromLocalFile(directory.filePath(QStringLiteral("folder 2 #%")));
    const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("folder 1/photo.png")));
    const QUrl filtered = QUrl::fromLocalFile(directory.filePath(QStringLiteral("folder 1/extra.png")));
    const QUrl second = QUrl::fromLocalFile(directory.filePath(QStringLiteral("folder 2 #%/drawing.png")));
    QImage image(80, 60, QImage::Format_RGB32);
    image.fill(Qt::green);
    QVERIFY(image.save(first.toLocalFile()));
    QVERIFY(image.save(filtered.toLocalFile()));
    QVERIFY(image.save(second.toLocalFile()));
    m_mainWindow->openDirectories({firstFolder, directory.url()}, true);
    m_mainWindow->show();
    auto *tab = m_mainWindow->m_tabWidget->currentTabPage();
    auto *origin = tab->primaryViewContainer();
    auto *secondary = tab->secondaryViewContainer();
    auto *view = origin->view();
    origin->setActive(true);
    QTRY_COMPARE(view->itemsCount(), 2);
    view->setNameFilter(QStringLiteral("photo"));
    QTRY_COMPARE(view->itemsCount(), 1);
    QVERIFY(view->selectAndRevealUrl(first));
    Q_EMIT view->itemActivated(KFileItem(first));
    QPointer<DolphinImageViewer> viewer = origin->m_imageViewer;
    QVERIFY(viewer);
    viewer->actionCollection()->action(QStringLiteral("viewer_next"))->trigger();
    QTRY_COMPARE(viewer->currentUrl(), second);
    QCOMPARE(viewer->currentDirectory(), secondFolder);
    if (roundTrip) {
        viewer->actionCollection()->action(QStringLiteral("viewer_previous_sibling"))->trigger();
        QTRY_COMPARE(viewer->currentUrl(), filtered);
    }
    const QUrl expectedFolder = roundTrip ? firstFolder : secondFolder;
    const QUrl expectedImage = roundTrip ? filtered : second;
    QCOMPARE(origin->url(), firstFolder);
    const int historySize = origin->urlNavigatorInternalWithHistory()->historySize();
    QSignalSpy reloads(view, &DolphinView::directoryLoadingStarted);
    secondary->setActive(true);
    m_mainWindow->m_tabWidget->openNewActivatedTab(directory.url());
    viewer->activateWindow();
    QTRY_VERIFY(viewer->isActiveWindow());
    QTest::keyClick(viewer, trashLast ? Qt::Key_Delete : Qt::Key_Return);
    QTRY_VERIFY(viewer.isNull());
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 0);
    QCOMPARE(m_mainWindow->activeViewContainer(), origin);
    QCOMPARE(origin->url(), expectedFolder);
    if (trashLast) {
        QTRY_COMPARE(view->itemsCount(), 0);
        QVERIFY(view->selectedItems().isEmpty());
        QVERIFY(!QFileInfo::exists(expectedImage.toLocalFile()));
    } else {
        QTRY_COMPARE(view->selectedItems().urlList(), QList<QUrl>{expectedImage});
        const auto *selection = view->m_container->controller()->selectionManager();
        QCOMPARE(view->m_model->fileItem(selection->currentItem()).url(), expectedImage);
    }
    QVERIFY(view->nameFilter().isEmpty());
    QCOMPARE(secondary->url(), directory.url());
    QVERIFY(secondary->view()->selectedItems().isEmpty());
    QCOMPARE(m_mainWindow->m_tabWidget->tabPageAt(1)->activeViewContainer()->url(), directory.url());
    QCOMPARE(origin->urlNavigatorInternalWithHistory()->historySize(), historySize + (roundTrip ? 0 : 1));
    QCOMPARE(reloads.count(), roundTrip ? 0 : 1);
}

void DolphinMainWindowTest::testImageViewerCancellation()
{
    if (!DolphinImageViewer::supportsMimeType(QStringLiteral("image/png"))) {
        QSKIP("Gwenview's image KPart is not installed.");
    }
    TestDir directory;
    directory.createDir(QStringLiteral("other"));
    QImage image(80, 60, QImage::Format_RGB32);
    image.fill(Qt::blue);
    QVERIFY(image.save(directory.filePath(QStringLiteral("image.png"))));
    QVERIFY(image.save(directory.filePath(QStringLiteral("other/another.png"))));
    m_mainWindow->openDirectories({directory.url()}, false);
    auto *origin = m_mainWindow->activeViewContainer();
    auto *view = origin->view();
    QTRY_COMPARE(view->itemsCount(), 2);
    const KFileItem item(QUrl::fromLocalFile(directory.filePath(QStringLiteral("image.png"))));
    Q_EMIT view->itemActivated(item);
    QPointer<DolphinImageViewer> viewer = origin->m_imageViewer;
    QVERIFY(viewer);
    QSignalSpy returned(origin, &DolphinViewContainer::imageViewerReturnRequested);
    origin->setUrl(QUrl::fromLocalFile(directory.filePath(QStringLiteral("other"))));
    QVERIFY(viewer);
    QVERIFY(viewer->isVisible());
    QCOMPARE(returned.count(), 0);
    QCOMPARE(viewer->currentUrl(), item.url());

    QTRY_COMPARE(view->itemsCount(), 1);
    const KFileItem another(QUrl::fromLocalFile(directory.filePath(QStringLiteral("other/another.png"))));
    Q_EMIT view->itemActivated(another);
    QCOMPARE(origin->m_imageViewer.data(), viewer.data());
    QCOMPARE(viewer->currentUrl(), another.url());
    viewer->close();
    QTRY_VERIFY(viewer.isNull());
    QCOMPARE(returned.count(), 1);
    QTRY_COMPARE(view->selectedItems().urlList(), QList<QUrl>{another.url()});

    Q_EMIT view->itemActivated(another);
    viewer = origin->m_imageViewer;
    QVERIFY(viewer);
    QTRY_COMPARE(viewer->grab().toImage().pixelColor(viewer->rect().center()), QColor(Qt::blue));
    origin->setUrl(directory.url());
    QVERIFY(viewer->isVisible());
    viewer->close();
    QTRY_VERIFY(viewer.isNull());
    QCOMPARE(returned.count(), 1);
    QCOMPARE(origin->url(), directory.url());
}

void DolphinMainWindowTest::testImageViewerRemovedFileAndTabClosure()
{
    if (!DolphinImageViewer::supportsMimeType(QStringLiteral("image/png"))) {
        QSKIP("Gwenview's image KPart is not installed.");
    }
    TestDir directory;
    directory.createDir(QStringLiteral("other"));
    QImage image(80, 60, QImage::Format_RGB32);
    image.fill(Qt::yellow);
    const QUrl first = QUrl::fromLocalFile(directory.filePath(QStringLiteral("first.png")));
    const QUrl second = QUrl::fromLocalFile(directory.filePath(QStringLiteral("second.png")));
    QVERIFY(image.save(first.toLocalFile()));
    QVERIFY(image.save(second.toLocalFile()));
    m_mainWindow->openDirectories({directory.url()}, false);
    m_mainWindow->show();
    auto *origin = m_mainWindow->activeViewContainer();
    auto *view = origin->view();
    QTRY_COMPARE(view->itemsCount(), 3);
    QVERIFY(view->selectAndRevealUrl(first));
    Q_EMIT view->itemActivated(KFileItem(first));
    QPointer<DolphinImageViewer> viewer = origin->m_imageViewer;
    QVERIFY(viewer);
    Q_EMIT view->itemActivated(KFileItem(second));
    QCOMPARE(origin->m_imageViewer.data(), viewer.data());
    QCOMPARE(viewer->currentUrl(), second);
    QTRY_VERIFY(viewer->isActiveWindow());
    QVERIFY(QFile::remove(second.toLocalFile()));
    QTest::keyClick(viewer, Qt::Key_Escape);
    QTRY_VERIFY(viewer.isNull());
    QCOMPARE(view->selectedItems().urlList(), QList<QUrl>{first});

    Q_EMIT view->itemActivated(KFileItem(first));
    viewer = origin->m_imageViewer;
    QVERIFY(viewer);
    m_mainWindow->m_tabWidget->openNewActivatedTab(QUrl::fromLocalFile(directory.filePath(QStringLiteral("other"))));
    m_mainWindow->m_tabWidget->closeTab(0);
    QTRY_VERIFY(viewer.isNull());
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 1);
}

void DolphinMainWindowTest::testExecutableScriptTerminal()
{
    TestDir dir;
    const QString scriptPath = dir.filePath(QStringLiteral("script ' $; test.sh"));
    const QString terminalPath = dir.filePath(QStringLiteral("fake-terminal"));
    const QString resultPath = dir.filePath(QStringLiteral("result"));
    const QString terminalResultPath = dir.filePath(QStringLiteral("terminal-result"));
    dir.createFile(scriptPath, "#!/bin/sh\nprintf '%s' \"$PWD\" > \"$DOLPHINPLUS_SCRIPT_TEST_RESULT\"\n");
    dir.createFile(terminalPath, "#!/bin/sh\nprintf '%s' \"$1\" > \"$DOLPHINPLUS_TERMINAL_TEST_RESULT\"\nshift\nexec \"$@\"\n");
    QVERIFY(QFile::setPermissions(scriptPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
    QVERIFY(QFile::setPermissions(terminalPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));

    KConfigGroup scripts(KSharedConfig::openConfig(QStringLiteral("kiorc")), QStringLiteral("Executable scripts"));
    KConfigGroup terminal(KSharedConfig::openConfig(), QStringLiteral("General"));
    const bool hadScriptPreference = scripts.hasKey("behaviourOnLaunch");
    const QString oldScriptPreference = scripts.readEntry("behaviourOnLaunch", QString());
    const bool hadTerminalApplication = terminal.hasKey("TerminalApplication");
    const QString oldTerminalApplication = terminal.readEntry("TerminalApplication", QString());
    const bool hadTerminalService = terminal.hasKey("TerminalService");
    const QString oldTerminalService = terminal.readEntry("TerminalService", QString());
    const QByteArray oldResult = qgetenv("DOLPHINPLUS_SCRIPT_TEST_RESULT");
    const QByteArray oldTerminalResult = qgetenv("DOLPHINPLUS_TERMINAL_TEST_RESULT");
    const auto restore = qScopeGuard([&] {
        if (hadScriptPreference) {
            scripts.writeEntry("behaviourOnLaunch", oldScriptPreference);
        } else {
            scripts.deleteEntry("behaviourOnLaunch");
        }
        if (hadTerminalApplication) {
            terminal.writeEntry("TerminalApplication", oldTerminalApplication);
        } else {
            terminal.deleteEntry("TerminalApplication");
        }
        if (hadTerminalService) {
            terminal.writeEntry("TerminalService", oldTerminalService);
        } else {
            terminal.deleteEntry("TerminalService");
        }
        scripts.sync();
        terminal.sync();
        qputenv("DOLPHINPLUS_SCRIPT_TEST_RESULT", oldResult);
        qputenv("DOLPHINPLUS_TERMINAL_TEST_RESULT", oldTerminalResult);
    });
    scripts.writeEntry("behaviourOnLaunch", "alwaysAsk");
    scripts.sync();
    terminal.writeEntry("TerminalApplication", terminalPath);
    terminal.deleteEntry("TerminalService");
    terminal.sync();
    qputenv("DOLPHINPLUS_SCRIPT_TEST_RESULT", QFile::encodeName(resultPath));
    qputenv("DOLPHINPLUS_TERMINAL_TEST_RESULT", QFile::encodeName(terminalResultPath));

    m_mainWindow->openDirectories({dir.url()}, false);
    m_mainWindow->show();
    auto *container = m_mainWindow->activeViewContainer();
    const KFileItem item(QUrl::fromLocalFile(scriptPath));
    const auto activate = [&] {
        return QMetaObject::invokeMethod(container, "slotItemActivated", Qt::DirectConnection, Q_ARG(KFileItem, item));
    };

    QVERIFY(activate());
    QPointer<QDialog> dialog = container->findChild<QDialog *>(QStringLiteral("executableScriptDialog"));
    QVERIFY(dialog);
    QVERIFY(dialog->findChild<QPushButton *>(QStringLiteral("openScript")));
    QVERIFY(dialog->findChild<QPushButton *>(QStringLiteral("launchScript")));
    QVERIFY(dialog->findChild<QPushButton *>(QStringLiteral("launchScriptInTerminal")));
    dialog->reject();
    QTRY_VERIFY(dialog.isNull());
    QVERIFY(!QFile::exists(resultPath));
    QVERIFY(!QFile::exists(terminalResultPath));

    QVERIFY(activate());
    dialog = container->findChild<QDialog *>(QStringLiteral("executableScriptDialog"));
    QVERIFY(dialog);
    dialog->findChild<QPushButton *>(QStringLiteral("launchScriptInTerminal"))->click();
    QTRY_VERIFY(QFile::exists(resultPath));
    QFile result(resultPath);
    QVERIFY(result.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromUtf8(result.readAll()), dir.path());
    QFile terminalResult(terminalResultPath);
    QVERIFY(terminalResult.open(QIODevice::ReadOnly));
    QCOMPARE(terminalResult.readAll(), QByteArray("-e"));
    QTRY_VERIFY(dialog.isNull());

    QVERIFY(QFile::remove(resultPath));
    QVERIFY(QFile::remove(terminalResultPath));
    QVERIFY(activate());
    dialog = container->findChild<QDialog *>(QStringLiteral("executableScriptDialog"));
    QVERIFY(dialog);
    dialog->findChild<QPushButton *>(QStringLiteral("launchScript"))->click();
    QTRY_VERIFY(QFile::exists(resultPath));
    QVERIFY(!QFile::exists(terminalResultPath));
    QTRY_VERIFY(dialog.isNull());

    QVERIFY(QFile::remove(resultPath));
    QVERIFY(activate());
    dialog = container->findChild<QDialog *>(QStringLiteral("executableScriptDialog"));
    QVERIFY(dialog);
    QVERIFY(QFile::setPermissions(scriptPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
    dialog->findChild<QPushButton *>(QStringLiteral("launchScriptInTerminal"))->click();
    QTRY_VERIFY(dialog.isNull());
    QVERIFY(!QFile::exists(resultPath));
    QVERIFY(!QFile::exists(terminalResultPath));
    const auto messages = container->findChildren<KMessageWidget *>();
    QVERIFY(std::any_of(messages.cbegin(), messages.cend(), [](const KMessageWidget *message) {
        return message->messageType() == KMessageWidget::Error && message->text().contains(QStringLiteral("cannot be executed"));
    }));
    QVERIFY(QFile::setPermissions(scriptPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));

    scripts.writeEntry("behaviourOnLaunch", "execute");
    scripts.sync();
    QVERIFY(activate());
    QVERIFY(!container->findChild<QDialog *>(QStringLiteral("executableScriptDialog")));
    QTRY_VERIFY(QFile::exists(resultPath));
}

void DolphinMainWindowTest::testOpenFiles()
{
    QScopedPointer<TestDir> testDir{new TestDir()};
    QString testDirUrl(QDir::cleanPath(testDir->url().toString()));
    testDir->createDir("a");
    testDir->createDir("a/b");
    testDir->createDir("a/b/c");
    testDir->createDir("a/b/c/d");
    m_mainWindow->openDirectories({testDirUrl}, false);
    m_mainWindow->show();

    // We only see the unselected "a" folder in the test dir. There are no other tabs.
    QVERIFY(m_mainWindow->isUrlOpen(testDirUrl));
    QVERIFY(m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a"));
    QVERIFY(!m_mainWindow->isUrlOpen(testDirUrl + "/a"));
    QVERIFY(!m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a/b"));
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 1);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 0);
    QCOMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 0);

    // "a" is already in view, so "opening" "a" should simply select it without opening a new tab.
    m_mainWindow->openFiles({testDirUrl + "/a"}, false);
    QTRY_COMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 1);
    QVERIFY(m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a"));

    // "b" is not in view, so "opening" "b" should open a new active tab of the parent folder "a" and select "b" there.
    m_mainWindow->openFiles({testDirUrl + "/a/b"}, false);
    QTRY_VERIFY(m_mainWindow->isUrlOpen(testDirUrl + "/a"));
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 2);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 1);
    QTRY_VERIFY(m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a/b"));
    QVERIFY2(!m_mainWindow->isUrlOpen(testDirUrl + "/a/b"), "The directory b is supposed to be visible but not open in its own tab.");
    QTRY_COMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1);

    QVERIFY(m_mainWindow->isUrlOpen(testDirUrl));
    QVERIFY(m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a"));
    // "a" is still in view in the first tab, so "opening" "a" should switch to the first tab and select "a" there.
    m_mainWindow->openFiles({testDirUrl + "/a"}, false);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 2);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 0);
    QVERIFY(m_mainWindow->isUrlOpen(testDirUrl));
    QVERIFY(m_mainWindow->isUrlOpen(testDirUrl + "/a"));

    // Directory "a" is already open in the second tab in which "b" is selected, so opening the directory "a" should switch to that tab.
    m_mainWindow->openDirectories({testDirUrl + "/a"}, false);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 2);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 1);

    // In the details view mode directories can be expanded, which changes if openFiles() needs to open a new tab or not to open a file.
    m_mainWindow->actionCollection()->action(QStringLiteral("details"))->trigger();
    QTRY_VERIFY(m_mainWindow->activeViewContainer()->view()->itemsExpandable());

    // Expand the already selected "b" with the right arrow key. This should make "c" visible.
    QVERIFY2(!m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a/b/c"), "The parent folder wasn't expanded yet, so c shouldn't be visible.");
    QTest::keyClick(m_mainWindow->activeViewContainer()->view()->m_container, Qt::Key::Key_Right);
    QTRY_VERIFY(m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a/b/c"));
    QVERIFY2(!m_mainWindow->isUrlOpen(testDirUrl + "/a/b"), "b is supposed to be expanded, however it shouldn't be open in its own tab.");
    QVERIFY(m_mainWindow->isUrlOpen(testDirUrl + "/a"));

    // Switch to first tab by opening it even though it is already open.
    m_mainWindow->openDirectories({testDirUrl}, false);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 2);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 0);

    // "c" is in view in the second tab because "b" is expanded there, so "opening" "c" should switch to that tab and select "c" there.
    m_mainWindow->openFiles({testDirUrl + "/a/b/c"}, false);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 2);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 1);
    QTRY_COMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1);
    QVERIFY(m_mainWindow->isUrlOpen(testDirUrl));
    QVERIFY(m_mainWindow->isUrlOpen(testDirUrl + "/a"));

    // Opening the directory "c" on the other hand will open it in a new tab even though it is already visible in the view
    // because openDirecories() and openFiles() serve different purposes. One opens views at urls, the other selects files within views.
    m_mainWindow->openDirectories({testDirUrl + "/a/b/c/d", testDirUrl + "/a/b/c"}, true);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 3);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 2);
    QVERIFY(m_mainWindow->m_tabWidget->currentTabPage()->splitViewEnabled());
    QVERIFY(m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a/b/c")); // It should still be visible in the second tab.
    QTRY_COMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 0);
    QVERIFY(m_mainWindow->isUrlOpen(testDirUrl + "/a/b/c/d"));
    QVERIFY(m_mainWindow->isUrlOpen(testDirUrl + "/a/b/c"));

    // "c" is in view in the second tab because "b" is expanded there,
    // so "opening" "c" should switch to that tab even though "c" as a directory is open in the current tab.
    m_mainWindow->openFiles({testDirUrl + "/a/b/c"}, false);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 3);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 1);
    QVERIFY2(m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a/b/c/d"), "It should be visible in the secondary view of the third tab.");

    // Select "b" and un-expand it with the left arrow key. This should make "c" invisible.
    m_mainWindow->openFiles({testDirUrl + "/a/b"}, false);
    QTest::keyClick(m_mainWindow->activeViewContainer()->view()->m_container, Qt::Key::Key_Left);
    QTRY_VERIFY(!m_mainWindow->isItemVisibleInAnyView(testDirUrl + "/a/b/c"));

    // "d" is in view in the third tab in the secondary view, so "opening" "d" should select that view.
    m_mainWindow->openFiles({testDirUrl + "/a/b/c/d"}, false);
    QCOMPARE(m_mainWindow->m_tabWidget->count(), 3);
    QCOMPARE(m_mainWindow->m_tabWidget->currentIndex(), 2);
    QVERIFY(m_mainWindow->m_tabWidget->currentTabPage()->secondaryViewContainer()->isActive());
    QTRY_COMPARE(m_mainWindow->m_activeViewContainer->view()->selectedItems().count(), 1);
}

void DolphinMainWindowTest::testAccessibilityTree()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(QApplication::activeWindow() != nullptr, 100);

    QAccessibleInterface *accessibleInterfaceOfMainWindow = QAccessible::queryAccessibleInterface(m_mainWindow.get());
    Q_ASSERT(accessibleInterfaceOfMainWindow);

    /// Test the accessibility of objects while traversing forwards (Tab key) and backwards (Shift+Tab).
    int testedObjectsSizeAfterTraversingForwards = 0;
    for (int i = 0; i < 2; i++) {
        std::tuple<Qt::Key, Qt::KeyboardModifier> focusChainTraversalKeyCombination = {Qt::Key::Key_Tab, Qt::NoModifier};
        if (i) {
            focusChainTraversalKeyCombination = {Qt::Key::Key_Tab, Qt::ShiftModifier};
        }

        /// @see firstNamedAncestor below.
        QAccessibleInterface *firstNamedAncestorOfPreviousIteration = nullptr;

        /// Perform accessibility checks for every object that gets focus. Focus will be changed using the focusChainTraversalKeyCombination.
        std::set<const QObject *> testedObjects; // Makes sure we stop testing when we arrive at an item that was already tested.
        while (qApp->focusObject() && !testedObjects.count(qApp->focusObject())) {
            const auto currentlyFocusedObject = qApp->focusObject();
            const QAccessibleInterface *accessibleIntefaceOfCurrentlyFocusedObject = QAccessible::queryAccessibleInterface(currentlyFocusedObject);
            QVERIFY(accessibleIntefaceOfCurrentlyFocusedObject);

            /// Test that each object reachable by Tab or Shift+Tab has at least some accessible information. Objects without any accessible information
            /// are even less useful to accessibility software users than unlabeled buttons are e.g. to sighted users, because unlabeled buttons at least
            /// convey some information through their placement and icon.
            if (currentlyFocusedObject != m_mainWindow->m_activeViewContainer->view()->m_container) { // Skip the custom container widget which has no
                                                                                                      // accessible name on purpose.
                /**
                 * The first ancestor with an accessible name is interesting because it is sometimes used to identify an object if the object itself has no
                 * name. We keep it in mind to check if two subsequent objects without a name can at least be told apart by their first named ancestor.
                 */
                QAccessibleInterface *firstNamedAncestor = accessibleIntefaceOfCurrentlyFocusedObject->parent();
                while (firstNamedAncestor) {
                    if (!firstNamedAncestor->text(QAccessible::Name).isEmpty()) {
                        break;
                    }
                    firstNamedAncestor = firstNamedAncestor->parent();
                }
                QTRY_VERIFY2(!accessibleIntefaceOfCurrentlyFocusedObject->text(QAccessible::Name).isEmpty()
                                 || (firstNamedAncestor && firstNamedAncestor != firstNamedAncestorOfPreviousIteration),
                             qPrintable(QStringLiteral("%1's accessibleInterface does not have an accessible name and can not be distinguished from the object"
                                                       " that had focus previously. Please fix this. You can find this %1 within its parent %2.")
                                            .arg(currentlyFocusedObject->metaObject()->className())
                                            .arg(currentlyFocusedObject->parent()->metaObject()->className())));
                firstNamedAncestorOfPreviousIteration = firstNamedAncestor;
            }

            /// Test that each accessible interface has the main window as its parent.
            QAccessibleInterface *accessibleInterface = QAccessible::queryAccessibleInterface(currentlyFocusedObject);
            // The accessibleInterfaces of focused objects might themselves have children.
            // We go down that hierarchy as far as possible and then test the ancestor tree from there.
            while (accessibleInterface->childCount() > 0) {
                accessibleInterface = accessibleInterface->child(0);
            }
            while (accessibleInterface != accessibleInterfaceOfMainWindow) {
                QVERIFY2(accessibleInterface,
                         qPrintable(QStringLiteral("%1's accessibleInterface or one of its accessible children doesn't have the main window as an ancestor.")
                                        .arg(currentlyFocusedObject->metaObject()->className())));
                accessibleInterface = accessibleInterface->parent();
            }

            testedObjects.insert(currentlyFocusedObject); // Add it to testedObjects so we won't test it again later.
            QTest::keyClick(m_mainWindow.get(), std::get<0>(focusChainTraversalKeyCombination), std::get<1>(focusChainTraversalKeyCombination));
            QVERIFY2(currentlyFocusedObject != qApp->focusObject(),
                     "The focus chain is broken. The focused object should have changed after pressing the focusChainTraversalKeyCombination.");
        }

        if (i == 0) {
            testedObjectsSizeAfterTraversingForwards = testedObjects.size();
        } else {
            QCOMPARE(testedObjects.size(), testedObjectsSizeAfterTraversingForwards); // The size after traversing backwards is different than
                                                                                      // after going forwards which is probably not intended.
        }
    }
    QCOMPARE_GE(testedObjectsSizeAfterTraversingForwards, 10); // The test did not reach many objects while using the Tab key to move through Dolphin. Did the
                                                               // test run correctly?
}

void DolphinMainWindowTest::testAutoSaveSession()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    // Create config file
    KConfigGui::setSessionConfig(QStringLiteral("dolphin"), QStringLiteral("dolphin"));
    KConfig *config = KConfigGui::sessionConfig();
    m_mainWindow->saveGlobalProperties(config);
    m_mainWindow->savePropertiesInternal(config, 1);
    config->sync();

    // Setup watcher for config file changes
    const QString configFileName = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/" + KConfigGui::sessionConfig()->name();
    QFileSystemWatcher *configWatcher = new QFileSystemWatcher({configFileName}, this);
    QSignalSpy spySessionSaved(configWatcher, &QFileSystemWatcher::fileChanged);

    // Enable session autosave.
    m_mainWindow->setSessionAutoSaveEnabled(true);
    m_mainWindow->m_sessionSaveTimer->setInterval(200); // Lower the interval to speed up the testing

    // Open a new tab
    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);
    tabWidget->openNewActivatedTab(QUrl::fromLocalFile(QDir::tempPath()));
    QCOMPARE(tabWidget->count(), 2);

    // Wait till a session save occurs
    QVERIFY(spySessionSaved.wait(60000));

    // Disable session autosave.
    m_mainWindow->setSessionAutoSaveEnabled(false);
}

void DolphinMainWindowTest::testInlineRename()
{
    QScopedPointer<TestDir> testDir{new TestDir()};
    testDir->createFiles({"aaaa", "bbbb", "cccc", "dddd"});
    m_mainWindow->openDirectories({testDir->url()}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    DolphinView *view = m_mainWindow->activeViewContainer()->view();
    QSignalSpy viewDirectoryLoadingCompletedSpy(view, &DolphinView::directoryLoadingCompleted);
    QSignalSpy itemsReorderedSpy(view->m_model, &KFileItemModel::itemsMoved);
    QSignalSpy modelDirectoryLoadingCompletedSpy(view->m_model, &KFileItemModel::directoryLoadingCompleted);

    QVERIFY(viewDirectoryLoadingCompletedSpy.wait());
    QTest::qWait(500); // UNAVOIDABLE: view must be fully settled before inline rename sequence
    view->markUrlsAsSelected({QUrl(testDir->url().toString() + "/aaaa")});
    view->updateViewState();
    view->renameSelectedItems();
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Left);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_E);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Down);

    QVERIFY(itemsReorderedSpy.wait());
    QVERIFY(view->m_view->m_editingRole);
    KItemListWidget *widget = view->m_view->m_visibleItems.value(view->m_view->firstVisibleIndex());
    QVERIFY(!widget->editedRole().isEmpty());

    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Left);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_A);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Down);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Down);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Left);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_A);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Down);

    QVERIFY(itemsReorderedSpy.wait());
    QVERIFY(view->m_view->m_editingRole);
    widget = view->m_view->m_visibleItems.value(view->m_view->lastVisibleIndex());
    QVERIFY(!widget->editedRole().isEmpty());

    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
    QVERIFY(widget->isCurrent());
    view->m_model->refreshDirectory(testDir->url());
    QVERIFY(modelDirectoryLoadingCompletedSpy.wait());

    QCOMPARE(view->m_model->fileItem(0).name(), "abbbb");
    QCOMPARE(view->m_model->fileItem(1).name(), "adddd");
    QCOMPARE(view->m_model->fileItem(2).name(), "cccc");
    QCOMPARE(view->m_model->fileItem(3).name(), "eaaaa");
    QCOMPARE(view->m_model->count(), 4);
}

void DolphinMainWindowTest::testThumbnailAfterRename()
{
    // Create testdir and red square jpg for testing
    QScopedPointer<TestDir> testDir{new TestDir()};
    QImage testImage(256, 256, QImage::Format_Mono);
    testImage.setColorCount(1);
    testImage.setColor(0, qRgba(255, 0, 0, 255)); // Index #0 = Red
    for (short x = 0; x < 256; ++x) {
        for (short y = 0; y < 256; ++y) {
            testImage.setPixel(x, y, 0);
        }
    }
    testImage.save(testDir.data()->path() + "/a.jpg");

    // Open dir and show it
    m_mainWindow->openDirectories({testDir->url()}, false);
    DolphinView *view = m_mainWindow->activeViewContainer()->view();
    // Prepare signal spies
    QSignalSpy viewDirectoryLoadingCompletedSpy(view, &DolphinView::directoryLoadingCompleted);
    QSignalSpy itemsChangedSpy(view->m_model, &KFileItemModel::itemsChanged);
    QSignalSpy modelDirectoryLoadingCompletedSpy(view->m_model, &KFileItemModel::directoryLoadingCompleted);
    QSignalSpy previewUpdatedSpy(view->m_view->m_modelRolesUpdater, &KFileItemModelRolesUpdater::previewJobFinished);
    // Show window and check that our preview has been updated, then wait for it to appear
    m_mainWindow->show();
    QVERIFY(viewDirectoryLoadingCompletedSpy.wait());
    QVERIFY(previewUpdatedSpy.wait());
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());
    QTRY_COMPARE(view->m_view->m_visibleItems.count(), view->m_model->count()); // wait for all file widgets to be laid out

    // Set image selected and rename it to b.jpg, make sure editing role is working
    view->markUrlsAsSelected({QUrl(testDir->url().toString() + "/a.jpg")});
    view->updateViewState();
    view->renameSelectedItems();
    QVERIFY(view->m_view->m_editingRole);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_B);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Enter);
    QVERIFY(itemsChangedSpy.wait()); // Make sure that rename worked
    QVERIFY(!view->m_view->m_editingRole);

    // The renamed file must still show a thumbnail afterwards. Don't require a fresh preview
    // job to run: a rename keeps the file's content and its already-correct thumbnail, so
    // whether a new job is dispatched is timing- and platform-dependent.
    const int renamedIndex = view->m_model->index(QUrl(testDir->url().toString() + "/b.jpg"));
    QVERIFY(renamedIndex >= 0);
    QTRY_VERIFY(!view->m_model->data(renamedIndex).value("iconPixmap").value<QPixmap>().isNull());
    QCOMPARE(view->m_model->fileItem(renamedIndex).name(), "b.jpg");
    QCOMPARE(view->m_model->count(), 1);
}

void DolphinMainWindowTest::testViewModeAfterDynamicView()
{
    GeneralSettings *settings = GeneralSettings::self();
    settings->setGlobalViewProps(true);
    settings->setDynamicView(true);
    settings->save();

    // prepare test data
    QScopedPointer<TestDir> testDir{new TestDir()};
    QString testDirUrl(QDir::cleanPath(testDir->url().toString()));
    testDir->createDir("a");
    QImage testImage(256, 256, QImage::Format_Mono);
    testImage.setColorCount(1);
    testImage.setColor(0, qRgba(255, 0, 0, 255)); // Index #0 = Red
    for (short x = 0; x < 256; ++x) {
        for (short y = 0; y < 256; ++y) {
            testImage.setPixel(x, y, 0);
        }
    }
    testImage.save(testDir->url().path() + "/a/1.jpg");

    // open test dir and set default view mode to "Details"
    m_mainWindow->openDirectories({testDirUrl}, false);
    DolphinView *view = m_mainWindow->activeViewContainer()->view();
    QSignalSpy viewDirectoryLoadingCompletedSpy(view, &DolphinView::directoryLoadingCompleted);
    QSignalSpy modelDirectoryLoadingCompletedSpy(view->m_model, &KFileItemModel::directoryLoadingCompleted);
    m_mainWindow->show();
    QVERIFY(viewDirectoryLoadingCompletedSpy.wait());
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());
    m_mainWindow->actionCollection()->action(QStringLiteral("details"))->trigger();
    QCOMPARE(view->m_mode, DolphinView::DetailsView);

    // move to child folder and check that dynamic view changed view mode to icons
    m_mainWindow->openFiles({testDirUrl + "/a"}, false);
    view->m_model->loadDirectory(QUrl(testDirUrl + "/a"));
    view->setUrl(QUrl(testDirUrl + "/a"));
    QVERIFY(viewDirectoryLoadingCompletedSpy.wait());
    QTRY_COMPARE_WITH_TIMEOUT(view->m_mode, DolphinView::IconsView, 200);

    // go back to parent folder and check that view mode reverted to details
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->trigger();
    view->m_model->loadDirectory(testDir->url());
    view->setUrl(testDir->url());
    QVERIFY(viewDirectoryLoadingCompletedSpy.wait());
    QTRY_COMPARE_WITH_TIMEOUT(view->m_mode, DolphinView::DetailsView, 200);

    // test for local views
    settings->setGlobalViewProps(false);
    settings->save();

    // go to child folder and check DynamicViewPassed key in view properties as well as view mode
    m_mainWindow->openFiles({testDirUrl + "/a"}, false);
    view->m_model->loadDirectory(QUrl(testDirUrl + "/a"));
    view->setUrl(QUrl(testDirUrl + "/a"));
    QVERIFY(viewDirectoryLoadingCompletedSpy.wait());
    QTRY_COMPARE_WITH_TIMEOUT(view->m_mode, DolphinView::IconsView, 100);
    QTRY_VERIFY_WITH_TIMEOUT(ViewProperties(view->viewPropertiesUrl()).dynamicViewPassed(), 200);

    // change view mode of child folder to "Details"
    m_mainWindow->actionCollection()->action(QStringLiteral("details"))->trigger();
    QCOMPARE(view->m_mode, DolphinView::DetailsView);

    // go back to parent folder
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->trigger();
    view->m_model->loadDirectory(testDir->url());
    view->setUrl(testDir->url());
    QVERIFY(modelDirectoryLoadingCompletedSpy.wait());
    QCOMPARE(view->m_mode, DolphinView::DetailsView);
    QVERIFY(!ViewProperties(view->viewPropertiesUrl()).dynamicViewPassed());

    // store parent current zoom level
    const int parentZoomLevel = view->zoomLevel();

    // go to child folder and make sure view mode change to "Details" is permanent
    m_mainWindow->openFiles({testDirUrl + "/a"}, false);
    view->m_model->loadDirectory(QUrl(testDirUrl + "/a"));
    view->setUrl(QUrl(testDirUrl + "/a"));
    QVERIFY(modelDirectoryLoadingCompletedSpy.wait());
    QCOMPARE(view->m_mode, DolphinView::DetailsView);
    QVERIFY(ViewProperties(view->viewPropertiesUrl()).dynamicViewPassed());

    // still on child, change view zoom level
    const int childZoomLevel = view->zoomLevel() + 2;
    view->setZoomLevel(childZoomLevel);

    // go back to parent folder and check for zoom level
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->trigger();
    view->m_model->loadDirectory(testDir->url());
    view->setUrl(testDir->url());
    QVERIFY(modelDirectoryLoadingCompletedSpy.wait());
    QCOMPARE(view->zoomLevel(), parentZoomLevel);
    QVERIFY(!ViewProperties(view->viewPropertiesUrl()).dynamicViewPassed());

    // go to child and check if zoom level is permanent
    m_mainWindow->openFiles({testDirUrl + "/a"}, false);
    view->m_model->loadDirectory(QUrl(testDirUrl + "/a"));
    view->setUrl(QUrl(testDirUrl + "/a"));
    QVERIFY(modelDirectoryLoadingCompletedSpy.wait());
    QCOMPARE(view->zoomLevel(), childZoomLevel);
    QVERIFY(ViewProperties(view->viewPropertiesUrl()).dynamicViewPassed());

    // test for global views
    settings->setGlobalViewProps(true);
    settings->save();
    QVERIFY(GeneralSettings::globalViewProps());

    // go back to parent folder and set zoom level
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Back))->trigger();
    view->m_model->loadDirectory(testDir->url());
    view->setUrl(testDir->url());
    QVERIFY(modelDirectoryLoadingCompletedSpy.wait());

    // zoom isn't changed
    QCOMPARE(view->zoomLevel(), childZoomLevel);

    // change the zoom
    view->setZoomLevel(parentZoomLevel + 1);
    QCOMPARE(view->zoomLevel(), parentZoomLevel + 1);
    QVERIFY(!ViewProperties(view->viewPropertiesUrl()).dynamicViewPassed());

    // go to child and check if zoom level remains the same
    m_mainWindow->openFiles({testDirUrl + "/a"}, false);
    view->m_model->loadDirectory(QUrl(testDirUrl + "/a"));
    view->setUrl(QUrl(testDirUrl + "/a"));
    QVERIFY(modelDirectoryLoadingCompletedSpy.wait());

    ViewModeSettings modeDefaultSettings{DolphinView::IconsView};
    auto defaultPreviewIconSize = modeDefaultSettings.previewSize();
    auto defaultPreviewZoom = ZoomLevelInfo::zoomLevelForIconSize(QSize(defaultPreviewIconSize, defaultPreviewIconSize));
    // dynamic view works
    QCOMPARE(view->m_mode, DolphinView::IconsView);
    QCOMPARE(view->zoomLevel(), defaultPreviewZoom);
    // that's the global settings, no dynamicViewPassed saved
    QVERIFY(!ViewProperties(view->viewPropertiesUrl()).dynamicViewPassed());
}

void DolphinMainWindowTest::testActivationAndTabTitleAfterRenameOpeningFolder()
{
    QScopedPointer<TestDir> testDir{new TestDir()};
    testDir->createDir("a");
    const QUrl parentDirUrl = QUrl::fromLocalFile(testDir->url().toLocalFile());
    const QUrl childDirUrl = QUrl::fromLocalFile(testDir->url().toLocalFile() + "/a");

    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);

    // Tab 0: Open childDirUrl
    m_mainWindow->openDirectories({childDirUrl}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    // Tab 0: Enable split view
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->setChecked(true);
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
    QVERIFY(tabWidget->currentTabPage()->splitViewEnabled());

    // Tab 1: Open childDirUrl
    tabWidget->openNewActivatedTab(childDirUrl);

    // Tab 1: Open parentDirUrl in right view
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->setChecked(true);
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
    QVERIFY(tabWidget->currentTabPage()->splitViewEnabled());

    DolphinView *view = m_mainWindow->activeViewContainer()->view();
    view->m_model->loadDirectory(parentDirUrl);
    view->setUrl(parentDirUrl);

    // Check current view is right view
    QVERIFY(tabWidget->currentTabPage()->secondaryViewContainer()->isActive());

    // Check all tab titles are correct
    // Tab 0: (a) | a
    // Tab 1: (a) | parentDir
    const QString parentDirName = QFileInfo(parentDirUrl.toString()).fileName();
    const QString childDirName = QFileInfo(childDirUrl.toString()).fileName();
    const QString expectedTab0Title = QStringLiteral("(%1) | %2").arg(childDirName, childDirName);
    const QString expectedTab1Title = QStringLiteral("(%1) | %2").arg(childDirName, parentDirName);
    QCOMPARE(tabWidget->tabText(0), expectedTab0Title);
    QCOMPARE(tabWidget->tabText(1), expectedTab1Title);

    // Prepare signal spies
    QSignalSpy viewDirectoryLoadingCompletedSpy(view, &DolphinView::directoryLoadingCompleted);
    QSignalSpy itemsChangedSpy(view->m_model, &KFileItemModel::itemsChanged);

    QVERIFY(viewDirectoryLoadingCompletedSpy.wait());

    // Rename child dir to "b"
    view->markUrlsAsSelected({childDirUrl});
    view->updateViewState();
    view->renameSelectedItems(); // Rename inline

    QTest::keyClick(QApplication::focusWidget(), Qt::Key_B);
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Enter);
    QVERIFY(itemsChangedSpy.wait()); // Make sure that rename worked
    QVERIFY(viewDirectoryLoadingCompletedSpy.wait()); // and the directory has finished loading

    // Check current view is right view
    QVERIFY(tabWidget->currentTabPage()->secondaryViewContainer()->isActive());

    // Check navigator in left view is inactive
    auto leftViewNavigator = tabWidget->currentTabPage()->primaryViewContainer()->urlNavigator();
    QVERIFY(!leftViewNavigator->isActive());

    // Check all tab titles are correct after rename
    // Tab 0: (b) | b
    // Tab 1: (b) | parentDir
    const QString newChildDirName = QStringLiteral("b");
    const QString expectedNewTab0Title = QStringLiteral("(%1) | %2").arg(newChildDirName, newChildDirName);
    const QString expectedNewTab1Title = QStringLiteral("(%1) | %2").arg(newChildDirName, parentDirName);
    QCOMPARE(tabWidget->tabText(0), expectedNewTab0Title);
    QCOMPARE(tabWidget->tabText(1), expectedNewTab1Title);
}

// slotViewActivated() must follow the view that emitted activated(). It used to toggle
// m_primaryViewActive instead, so once that flag and a view's own active state disagreed, the
// next activation set the other pane active and shortcuts went to the wrong one.
void DolphinMainWindowTest::testActiveViewFollowsTheActivatedView()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));

    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
    auto tabPage = tabWidget->currentTabPage();
    QVERIFY(tabPage->splitViewEnabled());

    // Make the left pane the active one, as a click in it would.
    tabPage->primaryViewContainer()->setActive(true);
    QVERIFY(tabPage->primaryViewActive());

    // Make the two disagree: the view is no longer active, but m_primaryViewActive still names it.
    tabPage->primaryViewContainer()->view()->setActive(false);
    QVERIFY(tabPage->primaryViewActive());

    // Activating the left pane again must leave it active, not switch to the right one.
    tabPage->primaryViewContainer()->view()->setActive(true);
    QVERIFY(tabPage->primaryViewActive());
    QCOMPARE(tabPage->activeViewContainer(), tabPage->primaryViewContainer());
    QCOMPARE(m_mainWindow->activeViewContainer(), tabPage->primaryViewContainer());
}

// Test that switching tabs does not spuriously toggle which split-view pane is active.
// Regression test for the bug where DolphinTabPage::setActive(true) during tab switch
// caused DolphinView::activated() to reach slotViewActivated(), which toggled
// m_primaryViewActive and connected MainWindow signals to the wrong view container.
void DolphinMainWindowTest::testActiveViewAfterTabSwitchWithSplitView()
{
    m_mainWindow->openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    m_mainWindow->show();
#ifdef Q_OS_WIN
    if (!QTest::qWaitForWindowExposed(m_mainWindow.data())) {
        QSKIP("Window not exposed on Windows, probably running in a headless CI environment.");
    }
#else
    QVERIFY(QTest::qWaitForWindowExposed(m_mainWindow.data()));
#endif
    QVERIFY(m_mainWindow->isVisible());

    auto tabWidget = m_mainWindow->findChild<DolphinTabWidget *>("tabWidget");
    QVERIFY(tabWidget);

    // Enable split view on the first tab. After this, the secondary (right) pane
    // becomes active via slotViewActivated(), so primaryViewActive() is false.
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->trigger();
    QVERIFY(tabWidget->currentTabPage()->splitViewEnabled());
    QVERIFY(!tabWidget->currentTabPage()->primaryViewActive());
    auto firstTabPage = tabWidget->currentTabPage();
    auto firstTabSecondary = firstTabPage->secondaryViewContainer();
    QVERIFY(firstTabSecondary->isActive());

    // Open a second tab and switch to it.
    tabWidget->openNewActivatedTab(QUrl::fromLocalFile(QDir::homePath()));
    QCOMPARE(tabWidget->count(), 2);
    QCOMPARE(tabWidget->currentIndex(), 1);

    // Spy on activeViewChanged to count emissions during the tab switch back.
    QSignalSpy activeViewChangedSpy(tabWidget, &DolphinTabWidget::activeViewChanged);

    // Switch back to the first tab.
    tabWidget->setCurrentIndex(0);
    QCOMPARE(tabWidget->currentTabPage(), firstTabPage);

    // activeViewChanged must be emitted exactly once — by currentTabChanged itself.
    // A spurious second emission would indicate slotViewActivated() fired during
    // the programmatic setActive(true) and toggled m_primaryViewActive.
    QCOMPARE(activeViewChangedSpy.count(), 1);

    // The secondary pane must still be the designated active one.
    QVERIFY(!firstTabPage->primaryViewActive());
    QCOMPARE(firstTabPage->activeViewContainer(), firstTabSecondary);
    QVERIFY(firstTabSecondary->isActive());
    QVERIFY(!firstTabPage->primaryViewContainer()->isActive());
}

void DolphinMainWindowTest::cleanupTestCase()
{
    m_mainWindow->showNormal();
    m_mainWindow->actionCollection()->action(QStringLiteral("split_view"))->setChecked(false); // disable split view (starts animation)

#if HAVE_BALOO
    m_mainWindow->actionCollection()->action(QStringLiteral("show_information_panel"))->setChecked(false); // hide panel
#endif

#if HAVE_TERMINAL
    m_mainWindow->actionCollection()->action(QStringLiteral("show_terminal_panel"))->setChecked(false); // hide panel
#endif

    // Quit Dolphin to save the hiding of panels and make sure that normal Quit doesn't crash.
    m_mainWindow->actionCollection()->action(KStandardAction::name(KStandardAction::Quit))->trigger();
}

int main(int argc, char *argv[])
{
    // Force the English locale before QApplication and any translation lookup, so that
    // tests comparing user-visible strings (such as window titles) do not depend on the
    // language configured on the developer's or CI machine.
    qputenv("LANG", "C.UTF-8");
    qputenv("LANGUAGE", "en_US");
    qputenv("LC_ALL", "C.UTF-8");

    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    QTEST_SET_MAIN_SOURCE_PATH
    DolphinMainWindowTest tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "dolphinmainwindowtest.moc"
