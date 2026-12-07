#include <vizkit/fluent/FluentDockManager.h>
#include <vizkit/fluent/FluentTabView.h>
#include <vizkit/fluent/FluentTheme.h>
#include "OffscreenPlatform.h"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QMouseEvent>
#include <QPointer>
#include <QScreen>
#include <QSignalSpy>
#include <QTabBar>
#include <QTest>
#include <QtMath>
#include <algorithm>

using namespace vizkit::fluent;
using Area = FluentDockManager::Area;

namespace {

QDockWidget* add(FluentDockManager& host, const QString& id, Area area)
{
    return host.addPanel(id, id, new QLabel(id), area);
}

void showHost(FluentDockManager& host)
{
    host.resize(800, 560);
    host.show();
    QApplication::processEvents();
}

void drag(QWidget* title, const QPoint& destination, QEvent::Type type)
{
    const auto button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    const auto buttons = type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent event(type, title->mapFromGlobal(destination), destination, button, buttons, Qt::NoModifier);
    QApplication::sendEvent(title, &event);
}

QColor pixelAt(const QImage& image, const QPoint& position)
{
    const auto scale = image.devicePixelRatio();
    return image.pixelColor(qFloor(position.x() * scale), qFloor(position.y() * scale));
}

int measureLayout()
{
    FluentDockManager host;
    add(host, QStringLiteral("Explorer"), Area::Left);
    add(host, QStringLiteral("Properties"), Area::Right);
    add(host, QStringLiteral("Output"), Area::Bottom);
    add(host, QStringLiteral("Camera"), Area::Center);
    add(host, QStringLiteral("Light"), Area::Center);
    showHost(host);
    QVector<qint64> saves, restores;
    QByteArray layout;
    for (int i = 0; i < 101; ++i) {
        QElapsedTimer timer;
        timer.start();
        layout = host.saveLayout();
        const auto saveTime = timer.nsecsElapsed();
        host.movePanel(QStringLiteral("Explorer"), Area::Top);
        timer.start();
        if (!host.restoreLayout(layout))
            return 1;
        const auto restoreTime = timer.nsecsElapsed();
        if (i > 0) {
            saves.append(saveTime);
            restores.append(restoreTime);
        }
    }
    std::sort(saves.begin(), saves.end());
    std::sort(restores.begin(), restores.end());
    qInfo("5 panels, 100 iterations, median save %.3f ms, restore %.3f ms, layout %d bytes",
          (saves.at(49) + saves.at(50)) / 2e6, (restores.at(49) + restores.at(50)) / 2e6, layout.size());
    return 0;
}

} // namespace

class FluentDockManagerTests final : public QObject
{
    Q_OBJECT
private slots:
    void areasAndTabGroups();
    void visibilityAndFloating();
    void nativeViewAction();
    void deletionFromVisibilitySignal();
    void layoutRoundTrip();
    void jsonWithMissingPanels();
    void floatingGeometryOnScreen();
    void closedCenterOrder();
    void mixedCenterTabs();
    void deletedContent();
    void deletedDock();
    void reuseRemovedDockId();
    void dropTargetsAndDragging();
    void dropAtCurrentEdgeBreaksGroup();
    void redockDuringFloatNotification();
    void escapeCancelsDrag();
    void themedGrab();
};

void FluentDockManagerTests::areasAndTabGroups()
{
    QWidget parent;
    FluentDockManager host(&parent);
    QVERIFY(!host.isWindow());
    auto* left = add(host, QStringLiteral("Left"), Area::Left);
    auto* right = add(host, QStringLiteral("Right"), Area::Right);
    auto* top = add(host, QStringLiteral("Top"), Area::Top);
    auto* bottom = add(host, QStringLiteral("Bottom"), Area::Bottom);
    auto* center = add(host, QStringLiteral("Center"), Area::Center);
    QCOMPARE(host.panelIds(), (QStringList{"Left", "Right", "Top", "Bottom", "Center"}));
    QCOMPARE(host.panel(QStringLiteral("Right")), right);
    QCOMPARE(host.dockWidgetArea(left), Qt::LeftDockWidgetArea);
    QCOMPARE(host.dockWidgetArea(right), Qt::RightDockWidgetArea);
    QCOMPARE(host.dockWidgetArea(top), Qt::TopDockWidgetArea);
    QCOMPARE(host.dockWidgetArea(bottom), Qt::BottomDockWidgetArea);
    QCOMPARE(host.panelArea(QStringLiteral("Center")), Area::Center);
    QCOMPARE(host.dockWidgetArea(center), Qt::NoDockWidgetArea);

    QVERIFY(host.tabify(QStringLiteral("Left"), QStringLiteral("Right")));
    QCOMPARE(host.tabifiedDockWidgets(left), QList<QDockWidget*>{right});
    QCOMPARE(host.panelArea(QStringLiteral("Right")), Area::Left);
    QVERIFY(host.tabify(QStringLiteral("Center"), QStringLiteral("Top")));
    QCOMPARE(host.centerPanelIds(), (QStringList{"Center", "Top"}));
    QVERIFY(host.tabify(QStringLiteral("Left"), QStringLiteral("Top")));
    QVERIFY(host.tabifiedDockWidgets(left).contains(top));
    QCOMPARE(host.centerPanelIds(), QStringList{"Center"});
}

void FluentDockManagerTests::visibilityAndFloating()
{
    FluentDockManager host;
    const auto sideId = QStringLiteral("Properties");
    const auto centerId = QStringLiteral("Camera");
    auto* side = add(host, sideId, Area::Right);
    auto* center = add(host, centerId, Area::Center);
    showHost(host);
    QSignalSpy closed(&host, &FluentDockManager::panelClosed);
    QSignalSpy reopened(&host, &FluentDockManager::panelReopened);
    QSignalSpy changed(&host, &FluentDockManager::layoutChanged);
    QVERIFY(host.closePanel(sideId));
    QVERIFY(side->isHidden());
    QCOMPARE(closed.count(), 1);
    QCOMPARE(closed.first().value(0).toString(), sideId);
    QVERIFY(host.setPanelVisible(sideId, true));
    QVERIFY(side->isVisible());
    QCOMPARE(reopened.count(), 1);
    QVERIFY(changed.count() >= 2);

    QVERIFY(host.floatPanel(sideId, true));
    QVERIFY(side->isFloating());
    QVERIFY(side->close());
    QCOMPARE(host.closedPanelIds(), QStringList{sideId});
    QVERIFY(host.reopenPanel(sideId));
    QVERIFY(side->isFloating() && side->isVisible());
    host.hide();
    QVERIFY(!side->isVisible());
    host.show();
    QVERIFY(side->isVisible());
    QVERIFY(host.floatPanel(sideId, false));
    QVERIFY(!side->isFloating());
    QCOMPARE(host.dockWidgetArea(side), Qt::RightDockWidgetArea);

    QVERIFY(host.closePanel(centerId));
    QVERIFY(host.centerPanelIds().isEmpty());
    QVERIFY(host.reopenPanel(centerId));
    QVERIFY(host.floatPanel(centerId, true));
    QVERIFY(center->isFloating());
    QVERIFY(host.centerPanelIds().isEmpty());
    QVERIFY(host.floatPanel(centerId, false));
    QVERIFY(!center->isFloating());
    QCOMPARE(host.centerPanelIds(), QStringList{centerId});
}

void FluentDockManagerTests::nativeViewAction()
{
    FluentDockManager host;
    const auto side = QStringLiteral("Explorer");
    const auto center = QStringLiteral("Camera");
    auto* dock = add(host, side, Area::Left);
    auto* tab = add(host, center, Area::Center);
    auto* other = add(host, QStringLiteral("Light"), Area::Center);
    showHost(host);
    auto* tabs = qobject_cast<FluentTabView*>(host.centralWidget());
    tabs->setCurrentWidget(other);
    QVERIFY(tab->isHidden());
    QVERIFY(tab->toggleViewAction()->isChecked());
    QSignalSpy reopened(&host, &FluentDockManager::panelReopened);
    for (auto* pane : {dock, tab}) {
        const auto id = pane == dock ? side : center;
        auto* action = pane->toggleViewAction();
        QVERIFY(host.closePanel(id));
        QVERIFY(!action->isChecked());
        action->trigger();
        QVERIFY(action->isChecked());
        QVERIFY(pane->isVisible());
        QVERIFY(!host.closedPanelIds().contains(id));
        action->trigger();
        QVERIFY(host.closedPanelIds().contains(id));
        QVERIFY(!pane->isVisible());
    }
    QCOMPARE(reopened.count(), 2);
}

void FluentDockManagerTests::deletionFromVisibilitySignal()
{
    const auto id = QStringLiteral("Camera");
    QPointer<FluentDockManager> host = new FluentDockManager;
    auto* dock = add(*host, id, Area::Center);
    connect(host, &FluentDockManager::panelClosed, this, [&host] { delete host.data(); });
    QVERIFY(dock->close());
    QVERIFY(!host);

    FluentDockManager source;
    const auto second = QStringLiteral("Light");
    add(source, id, Area::Center);
    add(source, second, Area::Bottom);
    QVERIFY(source.closePanel(id));
    QVERIFY(source.closePanel(second));
    host = new FluentDockManager;
    add(*host, id, Area::Center);
    add(*host, second, Area::Bottom);
    connect(host, &FluentDockManager::panelClosed, this, [&host] { delete host.data(); });
    QVERIFY(host->restoreFromJson(source.layoutToJson()));
    QVERIFY(!host);
}

void FluentDockManagerTests::layoutRoundTrip()
{
    FluentDockManager host;
    const auto left = QStringLiteral("Explorer");
    const auto grouped = QStringLiteral("Layers");
    const auto closed = QStringLiteral("Output");
    const auto camera = QStringLiteral("Camera");
    const auto light = QStringLiteral("Light");
    const auto floating = QStringLiteral("Preview");
    auto* first = add(host, left, Area::Left);
    auto* second = add(host, grouped, Area::Left);
    add(host, closed, Area::Bottom);
    add(host, camera, Area::Center);
    add(host, light, Area::Center);
    auto* floatingDock = add(host, floating, Area::Center);
    showHost(host);
    auto* tabs = qobject_cast<FluentTabView*>(host.centralWidget());
    QVERIFY(tabs);
    QVERIFY(host.tabify(left, grouped));
    QVERIFY(host.closePanel(closed));
    QVERIFY(host.floatPanel(floating, true));
    floatingDock->setGeometry(210, 130, 245, 135);
    const QRect floatGeometry = floatingDock->geometry();
    tabs->tabBar()->moveTab(1, 0);
    tabs->setCurrentWidget(host.panel(light));
    const auto saved = host.saveLayout();

    QVERIFY(host.movePanel(grouped, Area::Right));
    QVERIFY(host.movePanel(left, Area::Top));
    QVERIFY(host.reopenPanel(closed));
    QVERIFY(host.floatPanel(floating, false));
    QVERIFY(host.movePanel(light, Area::Top));
    QVERIFY(host.restoreLayout(saved));
    QCOMPARE(host.dockWidgetArea(first), Qt::LeftDockWidgetArea);
    QCOMPARE(host.tabifiedDockWidgets(first), QList<QDockWidget*>{second});
    QCOMPARE(host.closedPanelIds(), QStringList{closed});
    QCOMPARE(host.centerPanelIds(), (QStringList{light, camera}));
    QCOMPARE(tabs->currentWidget(), host.panel(light));
    QVERIFY(floatingDock->isFloating());
    QCOMPARE(host.panelArea(floating), Area::Center);
    QCOMPARE(floatingDock->geometry(), floatGeometry);
}

void FluentDockManagerTests::jsonWithMissingPanels()
{
    FluentDockManager source;
    const auto left = QStringLiteral("Explorer");
    const auto camera = QStringLiteral("Camera");
    const auto light = QStringLiteral("Light");
    add(source, left, Area::Left);
    add(source, camera, Area::Center);
    add(source, light, Area::Center);
    const auto json = source.layoutToJson();
    QVERIFY(QJsonDocument(json).toJson().contains("\"area\": \"left\""));

    FluentDockManager target;
    const auto extra = QStringLiteral("Properties");
    add(target, left, Area::Right);
    add(target, light, Area::Top);
    add(target, extra, Area::Bottom);
    QVERIFY(target.restoreFromJson(QJsonDocument::fromJson(QJsonDocument(json).toJson()).object()));
    QCOMPARE(target.panelArea(left), Area::Left);
    QCOMPARE(target.panelArea(extra), Area::Bottom);
    QCOMPARE(target.centerPanelIds(), QStringList{light});
    QVERIFY(!target.panel(camera));

    auto invalid = json;
    invalid.insert(QStringLiteral("dockState"), QStringLiteral("broken"));
    QVERIFY(target.movePanel(left, Area::Right));
    QVERIFY(!target.restoreFromJson(invalid));
    QCOMPARE(target.panelArea(left), Area::Right);
    QCOMPARE(target.dockWidgetArea(target.panel(left)), Qt::RightDockWidgetArea);
    QCOMPARE(target.centerPanelIds(), QStringList{light});
}

void FluentDockManagerTests::floatingGeometryOnScreen()
{
    FluentDockManager host;
    const auto id = QStringLiteral("Preview");
    auto* dock = add(host, id, Area::Right);
    showHost(host);
    QVERIFY(host.floatPanel(id, true));
    auto layout = host.layoutToJson();
    auto panels = layout.value(QStringLiteral("panels")).toArray();
    auto entry = panels.at(0).toObject();
    entry.insert(QStringLiteral("geometry"), QJsonArray{100000, 100000, 240, 140});
    panels[0] = entry;
    layout.insert(QStringLiteral("panels"), panels);
    QVERIFY(host.restoreFromJson(layout));
    QVERIFY(dock->isFloating());
    const auto workArea = QGuiApplication::primaryScreen()->availableGeometry();
    const auto* title = dock->titleBarWidget();
    QVERIFY(workArea.contains(title->mapToGlobal(title->rect().center())));
    QCOMPARE(dock->size(), QSize(240, 140));
}

void FluentDockManagerTests::closedCenterOrder()
{
    const auto a = QStringLiteral("A");
    const auto b = QStringLiteral("B");
    const auto c = QStringLiteral("C");
    FluentDockManager host;
    add(host, a, Area::Center);
    add(host, b, Area::Center);
    add(host, c, Area::Center);
    QVERIFY(host.closePanel(b));
    auto* tabs = qobject_cast<FluentTabView*>(host.centralWidget());
    tabs->tabBar()->moveTab(1, 0);
    const auto saved = host.saveLayout();
    QCOMPARE(host.centerPanelIds(), (QStringList{c, a}));
    QVERIFY(host.reopenPanel(b));
    QCOMPARE(host.centerPanelIds(), (QStringList{c, b, a}));

    FluentDockManager target;
    add(target, a, Area::Center);
    add(target, b, Area::Center);
    add(target, c, Area::Center);
    QVERIFY(target.restoreLayout(saved));
    QCOMPARE(target.closedPanelIds(), QStringList{b});
    QVERIFY(target.reopenPanel(b));
    QCOMPARE(target.centerPanelIds(), (QStringList{c, b, a}));
    QVERIFY(target.tabify(a, b));
    QCOMPARE(target.centerPanelIds(), (QStringList{c, a, b}));
}

void FluentDockManagerTests::mixedCenterTabs()
{
    FluentDockManager host;
    const auto id = QStringLiteral("Camera");
    auto* dock = add(host, id, Area::Center);
    auto* tabs = qobject_cast<FluentTabView*>(host.centralWidget());
    auto* page = new QLabel(QStringLiteral("Notes"));
    tabs->insertTab(0, page, page->text());
    tabs->setCurrentWidget(page);
    QCOMPARE(host.centerPanelIds(), QStringList{id});
    auto layout = host.layoutToJson();
    QVERIFY(layout.value(QStringLiteral("activeCenterTab")).toString().isEmpty());
    layout.remove(QStringLiteral("centerTabOrder"));
    QVERIFY(host.restoreFromJson(layout));
    QCOMPARE(tabs->currentWidget(), page);
    QCOMPARE(tabs->count(), 2);
    tabs->setCurrentWidget(dock);
    QCOMPARE(host.layoutToJson().value(QStringLiteral("activeCenterTab")).toString(), id);
}

void FluentDockManagerTests::deletedContent()
{
    FluentDockManager host;
    const auto id = QStringLiteral("Layer");
    auto* content = new QLabel(QStringLiteral("Layer"));
    QPointer<QDockWidget> dock = host.addPanel(id, id, content, Area::Center);
    QVERIFY(dock);
    QCOMPARE(dock->widget(), content);
    delete content;
    QVERIFY(host.removePanel(id));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(dock.isNull());
    QVERIFY(host.panelIds().isEmpty());
    QVERIFY(host.centerPanelIds().isEmpty());
}

void FluentDockManagerTests::deletedDock()
{
    FluentDockManager host;
    const auto side = QStringLiteral("Explorer");
    const auto center = QStringLiteral("Camera");
    auto* dock = add(host, side, Area::Left);
    auto* tab = add(host, center, Area::Center);
    showHost(host);
    drag(tab->titleBarWidget(), tab->titleBarWidget()->mapToGlobal(QPoint()), QEvent::MouseButtonPress);
    delete tab;
    QCOMPARE(host.centerPanelIds(), QStringList());
    QVERIFY(!host.panel(center));
    QPointer<QDockWidget> closing(dock);
    dock->setAttribute(Qt::WA_DeleteOnClose);
    QVERIFY(dock->close());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(!closing);
    QVERIFY(host.panelIds().isEmpty());
    QVERIFY(host.closedPanelIds().isEmpty());
    QVERIFY(host.layoutToJson().value(QStringLiteral("panels")).toArray().isEmpty());
    QVERIFY(add(host, side, Area::Left));
}

void FluentDockManagerTests::reuseRemovedDockId()
{
    FluentDockManager host;
    const auto first = QStringLiteral("Explorer");
    const auto second = QStringLiteral("Layer");
    auto* anchor = add(host, first, Area::Left);
    QPointer<QDockWidget> old = add(host, second, Area::Left);
    QVERIFY(host.tabify(first, second));
    const auto saved = host.saveLayout();
    QVERIFY(host.removePanel(second));
    QVERIFY(old);
    auto* replacement = add(host, second, Area::Right);
    QVERIFY(host.restoreLayout(saved));
    QCOMPARE(host.tabifiedDockWidgets(anchor), QList<QDockWidget*>{replacement});
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(!old);
    QCOMPARE(host.panel(second), replacement);
}

void FluentDockManagerTests::dropTargetsAndDragging()
{
    FluentDockManager host;
    const auto id = QStringLiteral("Layer");
    auto* dock = add(host, id, Area::Left);
    showHost(host);
    const QPoint center = host.rect().center();
    QCOMPARE(host.dropAreaAt(center), Area::Center);
    QCOMPARE(host.dropAreaAt(QPoint(0, center.y())), Area::Left);
    QCOMPARE(host.dropAreaAt(QPoint(host.width() - 1, center.y())), Area::Right);
    QCOMPARE(host.dropAreaAt(QPoint(center.x(), 0)), Area::Top);
    QCOMPARE(host.dropAreaAt(QPoint(center.x(), host.height() - 1)), Area::Bottom);
    QCOMPARE(host.dropAreaAt(QPoint(-1, center.y())), Area::None);

    auto* title = dock->titleBarWidget();
    const auto centerTarget = host.mapToGlobal(center);
    drag(title, title->mapToGlobal(title->rect().topLeft()), QEvent::MouseButtonPress);
    drag(title, centerTarget, QEvent::MouseMove);
    drag(title, centerTarget, QEvent::MouseButtonRelease);
    QCOMPARE(host.centerPanelIds(), QStringList{id});

    QVERIFY(host.floatPanel(id, true));
    const auto rightTarget = host.mapToGlobal(QPoint(host.width() - 1, center.y()));
    drag(title, title->mapToGlobal(title->rect().topLeft()), QEvent::MouseButtonPress);
    drag(title, rightTarget, QEvent::MouseMove);
    drag(title, rightTarget, QEvent::MouseButtonRelease);
    QVERIFY(!dock->isFloating());
    QCOMPARE(host.dockWidgetArea(dock), Qt::RightDockWidgetArea);
}

void FluentDockManagerTests::dropAtCurrentEdgeBreaksGroup()
{
    FluentDockManager host;
    const auto first = QStringLiteral("Explorer");
    const auto second = QStringLiteral("Layers");
    const auto third = QStringLiteral("Output");
    auto* anchor = add(host, first, Area::Left);
    auto* peer = add(host, second, Area::Left);
    auto* dragged = add(host, third, Area::Left);
    add(host, QStringLiteral("Camera"), Area::Center);
    QVERIFY(host.tabify(first, second));
    QVERIFY(host.tabify(first, third));
    showHost(host);
    QCOMPARE(host.tabifiedDockWidgets(anchor).size(), 2);
    auto* title = dragged->titleBarWidget();
    const auto edge = host.mapToGlobal(QPoint(0, host.rect().center().y()));
    drag(title, title->mapToGlobal(QPoint()), QEvent::MouseButtonPress);
    drag(title, edge, QEvent::MouseMove);
    drag(title, edge, QEvent::MouseButtonRelease);
    QCOMPARE(host.dockWidgetArea(dragged), Qt::LeftDockWidgetArea);
    QVERIFY(host.tabifiedDockWidgets(dragged).isEmpty());
    QCOMPARE(host.tabifiedDockWidgets(anchor), QList<QDockWidget*>{peer});
}

void FluentDockManagerTests::redockDuringFloatNotification()
{
    FluentDockManager host;
    const auto id = QStringLiteral("Explorer");
    auto* dock = add(host, id, Area::Left);
    showHost(host);
    QRect redockedGeometry;
    connect(&host, &FluentDockManager::layoutChanged, this, [&] {
        if (dock->isFloating()) {
            QVERIFY(host.movePanel(id, Area::Right));
            redockedGeometry = dock->geometry();
        }
    });
    auto* title = dock->titleBarWidget();
    const auto outside = host.mapToGlobal(QPoint(-50, host.height() / 2));
    drag(title, title->mapToGlobal(title->rect().center()), QEvent::MouseButtonPress);
    drag(title, outside, QEvent::MouseMove);
    drag(title, outside, QEvent::MouseButtonRelease);
    QVERIFY(redockedGeometry.isValid());
    QVERIFY(!dock->isFloating());
    QCOMPARE(host.dockWidgetArea(dock), Qt::RightDockWidgetArea);
    QCOMPARE(dock->geometry(), redockedGeometry);
}

void FluentDockManagerTests::escapeCancelsDrag()
{
    FluentDockManager host;
    const auto id = QStringLiteral("Explorer");
    auto* dock = add(host, id, Area::Left);
    showHost(host);
    auto* title = dock->titleBarWidget();
    auto* overlay = host.findChild<QWidget*>(QStringLiteral("vizkit.fluent.dock.overlay"));
    QVERIFY(overlay);
    const auto target = host.mapToGlobal(host.rect().center());
    drag(title, title->mapToGlobal(QPoint()), QEvent::MouseButtonPress);
    drag(title, target, QEvent::MouseMove);
    QVERIFY(overlay->isVisible());
    QTest::keyClick(dock->widget(), Qt::Key_Escape);
    QVERIFY(!overlay->isVisible());
    drag(title, target, QEvent::MouseMove);
    drag(title, target, QEvent::MouseButtonRelease);
    QCOMPARE(host.panelArea(id), Area::Left);
    QVERIFY(!overlay->isVisible());
}

void FluentDockManagerTests::themedGrab()
{
    auto& theme = FluentTheme::instance();
    theme.setMode(FluentTheme::Mode::Light);
    FluentDockManager host;
    add(host, QStringLiteral("Explorer"), Area::Left);
    auto* dock = add(host, QStringLiteral("Layer"), Area::Left);
    add(host, QStringLiteral("Camera"), Area::Center);
    QVERIFY(host.tabify(QStringLiteral("Explorer"), QStringLiteral("Layer")));
    showHost(host);
    const auto nativeBars = host.findChildren<QTabBar*>(QString(), Qt::FindDirectChildrenOnly);
    QVERIFY(!nativeBars.isEmpty());
    auto* bar = nativeBars.first();
    QCOMPARE(bar->accessibleName(), QStringLiteral("Dock tabs"));
    QVERIFY(bar->currentIndex() >= 0);
    QVERIFY(dock->isVisible());
    const auto checkTokens = [&] {
        QApplication::processEvents();
        const auto image = host.grab().toImage();
        QVERIFY(!image.isNull());
        const auto* title = dock->titleBarWidget();
        const auto titlePixel = title->mapTo(&host, QPoint(2, title->height() / 2));
        const auto selected = bar->tabRect(bar->currentIndex());
        const auto tabPixel = bar->mapTo(&host, QPoint(selected.center().x(), selected.top() + 3));
        const auto center = host.centralWidget()->geometry();
        QVERIFY(dock->geometry().right() + 1 < center.left());
        const QPoint splitterPixel((dock->geometry().right() + center.left()) / 2, center.center().y());
        const auto& tokens = theme.tokens();
        QCOMPARE(pixelAt(image, titlePixel), tokens.color(FluentColor::NeutralBackground3));
        QCOMPARE(pixelAt(image, tabPixel), tokens.color(FluentColor::NeutralBackground1));
        QCOMPARE(pixelAt(image, splitterPixel), tokens.color(FluentColor::NeutralStroke2));
    };
    checkTokens();
    theme.setMode(FluentTheme::Mode::Dark);
    checkTokens();
    theme.setMode(FluentTheme::Mode::Light);
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    if (app.arguments().contains(QStringLiteral("--measure")))
        return measureLayout();
    FluentDockManagerTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentDockManagerTests.moc"
