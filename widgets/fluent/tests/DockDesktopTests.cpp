#include <vizkit/fluent/FluentDockManager.h>
#include <vizkit/fluent/FluentTabView.h>
#include <vizkit/fluent/FluentTheme.h>

#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QImage>
#include <QLabel>
#include <QScreen>
#include <QTabBar>
#include <QTest>
#include <QWindow>
#include <memory>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

using namespace vizkit::fluent;
using Area = FluentDockManager::Area;

namespace {

const QString explorer = QStringLiteral("Explorer");
const QString properties = QStringLiteral("Properties");
const QString output = QStringLiteral("Output");
const QString notes = QStringLiteral("Notes");
const QString styles = QStringLiteral("Styles");

QPoint titlePoint(QDockWidget* panel)
{
    auto* title = panel->titleBarWidget();
    return title->mapToGlobal(QPoint(18, title->height() / 2));
}

QWidget* titleButton(QDockWidget* panel, const QString& name)
{
    for (auto* widget : panel->titleBarWidget()->findChildren<QWidget*>()) {
        if (widget->accessibleName() == name)
            return widget;
    }
    return nullptr;
}

class Drag
{
public:
    explicit Drag(QDockWidget* panel)
        : window_(panel->window()->windowHandle()), position_(titlePoint(panel))
    {
        QTest::mousePress(window_, Qt::LeftButton, Qt::NoModifier, window_->mapFromGlobal(position_));
    }

    ~Drag() { release(); }

    void move(const QPoint& position)
    {
        position_ = position;
        QTest::mouseMove(window_, window_->mapFromGlobal(position_), 16);
    }

    void moveTo(const QPoint& end)
    {
        const auto start = position_;
        for (int step = 1; step <= 6; ++step)
            move(start + (end - start) * step / 6);
    }

    void release()
    {
        if (!window_)
            return;
        auto* window = window_;
        window_ = nullptr;
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, window->mapFromGlobal(position_));
    }

private:
    QWindow* window_;
    QPoint position_;
};

#ifdef Q_OS_WIN
class NativeDrag
{
public:
    ~NativeDrag() { release(); }

    bool press(QDockWidget* panel)
    {
        panel->raise();
        panel->activateWindow();
        QApplication::processEvents();
        position_ = nativePoint(panel, titlePoint(panel));
        INPUT inputs[] = {moveInput(position_), mouseInput(MOUSEEVENTF_LEFTDOWN)};
        pressed_ = SendInput(2, inputs, sizeof(INPUT)) == 2;
        QTest::qWait(20);
        return pressed_;
    }

    void moveTo(QWidget* destination, const QPoint& global)
    {
        const auto end = nativePoint(destination, global);
        const auto start = position_;
        for (int step = 1; step <= 6; ++step) {
            position_ = start + (end - start) * step / 6;
            auto input = moveInput(position_);
            SendInput(1, &input, sizeof(INPUT));
            QTest::qWait(20);
        }
    }

    bool release()
    {
        if (pressed_) {
            INPUT inputs[] = {moveInput(position_), mouseInput(MOUSEEVENTF_LEFTUP)};
            if (SendInput(2, inputs, sizeof(INPUT)) != 2)
                return false;
        }
        pressed_ = false;
        return true;
    }

private:
    static QPoint nativePoint(QWidget* widget, const QPoint& global)
    {
        // SendInput uses physical pixels across the entire virtual desktop.
        auto* window = widget->window();
        const auto client = window->mapFromGlobal(global) * window->devicePixelRatioF();
        POINT point{client.x(), client.y()};
        ClientToScreen(reinterpret_cast<HWND>(window->winId()), &point);
        return QPoint(point.x, point.y);
    }

    static INPUT mouseInput(DWORD flags)
    {
        INPUT input{};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = flags;
        return input;
    }

    static INPUT moveInput(const QPoint& position)
    {
        auto input = mouseInput(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK);
        const auto normalize = [](int value, int origin, int size) {
            return LONG((qint64(value - origin) * 65536 + 32768) / size);
        };
        input.mi.dx = normalize(position.x(), GetSystemMetrics(SM_XVIRTUALSCREEN),
                                GetSystemMetrics(SM_CXVIRTUALSCREEN));
        input.mi.dy = normalize(position.y(), GetSystemMetrics(SM_YVIRTUALSCREEN),
                                GetSystemMetrics(SM_CYVIRTUALSCREEN));
        return input;
    }

    QPoint position_;
    bool pressed_ = false;
};
#endif

bool click(QWidget* widget)
{
    if (!widget || !widget->isVisible())
        return false;
    auto* window = widget->window()->windowHandle();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      window->mapFromGlobal(widget->mapToGlobal(widget->rect().center())));
    return true;
}

QPixmap grabHostRegion(FluentDockManager& host)
{
    auto* screen = host.windowHandle()->screen();
    const auto origin = host.mapToGlobal(QPoint()) - screen->geometry().topLeft();
    return screen->grabWindow(0, origin.x(), origin.y(), host.width(), host.height());
}

bool capture(FluentDockManager& host, const QString& scenario, const QPixmap& image = QPixmap())
{
    const auto directory = qEnvironmentVariable("VIZKIT_DOCK_DESKTOP_CAPTURE_DIR");
    if (directory.isEmpty())
        return true;
    const auto scale = QString::number(qRound(host.devicePixelRatioF() * 100));
    const auto dpi = QApplication::testAttribute(Qt::AA_EnableHighDpiScaling) ? QStringLiteral("-hidpi") : QString();
    const auto name = QStringLiteral("dock-desktop-%1%2-%3.png").arg(scale, dpi, scenario);
    return (image.isNull() ? grabHostRegion(host) : image).save(QDir(directory).filePath(name));
}

} // namespace

class DockDesktopTests final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void dropTargets_data();
    void dropTargets();
    void tabifyPanels();
    void floatAndRedock();
    void crossScreenRedock();
    void closeAndReopen();
    void restoreLayout();
    void cancelDrag();
    void cancelFloatingDrag();

private:
    QRect expectedOverlayGeometry() const;
    std::unique_ptr<FluentDockManager> host_;
    QScreen* screen_ = nullptr;
    QWidget* overlay_ = nullptr;
};

void DockDesktopTests::initTestCase()
{
    if (QApplication::platformName() != QStringLiteral("windows"))
        QSKIP("This test requires the Windows desktop");
    screen_ = QApplication::primaryScreen();
    QVERIFY(screen_);
    qInfo() << "Screen:" << screen_->name() << screen_->availableGeometry()
            << "DPR:" << screen_->devicePixelRatio() << "screens:" << QApplication::screens().size()
            << "AA_EnableHighDpiScaling:" << QApplication::testAttribute(Qt::AA_EnableHighDpiScaling);
}

void DockDesktopTests::init()
{
    host_.reset(new FluentDockManager);
    // Keep native input and screen captures clear of ordinary foreground windows.
    host_->setWindowFlag(Qt::WindowStaysOnTopHint);
    host_->setWindowTitle(QStringLiteral("Dock desktop tests"));
    const auto add = [this](const QString& title, Area area) {
        return host_->addPanel(title, title, new QLabel(title), area);
    };
    auto* left = add(explorer, Area::Left);
    auto* right = add(properties, Area::Right);
    auto* bottom = add(output, Area::Bottom);
    add(notes, Area::Center);
    add(styles, Area::Center);
    const auto available = screen_->availableGeometry();
    const auto size = available.size().boundedTo(QSize(900, 590)) - QSize(100, 100);
    host_->setGeometry(QRect(available.center() - QPoint(size.width() / 2, size.height() / 2), size));
    host_->resizeDocks({left, right}, {145, 150}, Qt::Horizontal);
    host_->resizeDocks({bottom}, {90}, Qt::Vertical);
    host_->show();
    host_->raise();
    host_->activateWindow();
    QVERIFY(QTest::qWaitForWindowExposed(host_.get(), 2500));
    overlay_ = host_->findChild<QWidget*>(QStringLiteral("vizkit.fluent.dock.overlay"), Qt::FindDirectChildrenOnly);
    QVERIFY(overlay_);
}

void DockDesktopTests::cleanup()
{
    host_.reset();
    overlay_ = nullptr;
}

QRect DockDesktopTests::expectedOverlayGeometry() const
{
    return QRect(host_->mapToGlobal(QPoint()), host_->size());
}

void DockDesktopTests::dropTargets_data()
{
    QTest::addColumn<QPoint>("eighths");
    QTest::addColumn<Area>("area");
    QTest::addColumn<Qt::DockWidgetArea>("nativeArea");
    QTest::newRow("left") << QPoint(1, 4) << Area::Left << Qt::LeftDockWidgetArea;
    QTest::newRow("right") << QPoint(7, 4) << Area::Right << Qt::RightDockWidgetArea;
    QTest::newRow("top") << QPoint(4, 1) << Area::Top << Qt::TopDockWidgetArea;
    QTest::newRow("bottom") << QPoint(4, 7) << Area::Bottom << Qt::BottomDockWidgetArea;
    QTest::newRow("center") << QPoint(4, 4) << Area::Center << Qt::NoDockWidgetArea;
}

void DockDesktopTests::dropTargets()
{
    QFETCH(QPoint, eighths);
    QFETCH(Area, area);
    QFETCH(Qt::DockWidgetArea, nativeArea);
    auto* panel = host_->panel(explorer);
    // Start away from the requested edge so a no-op cannot satisfy the assertions.
    if (area == Area::Left) {
        QVERIFY(host_->movePanel(explorer, Area::Right));
        QApplication::processEvents();
    }
    const auto start = titlePoint(panel);
    const auto target = host_->mapToGlobal(QPoint(host_->width() * eighths.x() / 8,
                                                 host_->height() * eighths.y() / 8));
    Drag drag(panel);
    drag.move(start + QPoint(1, 0));
    QVERIFY(overlay_->isHidden());
    drag.moveTo(target);
    QVERIFY(overlay_->isVisible());
    QCOMPARE(overlay_->geometry(), expectedOverlayGeometry());
    if (area == Area::Center)
        QVERIFY(capture(*host_, QStringLiteral("center")));
    drag.release();
    QCOMPARE(host_->panelArea(explorer), area);
    QCOMPARE(host_->dockWidgetArea(panel), nativeArea);
    QVERIFY(!panel->isFloating());
    if (area == Area::Center)
        QCOMPARE(host_->centerPanelIds(), (QStringList{notes, styles, explorer}));
    QVERIFY(overlay_->isHidden());
}

void DockDesktopTests::tabifyPanels()
{
    auto* first = host_->panel(explorer);
    auto* second = host_->panel(properties);
    Drag drag(second);
    drag.moveTo(titlePoint(first));
    QVERIFY(overlay_->isVisible());
    QCOMPARE(overlay_->geometry(), expectedOverlayGeometry());
    QVERIFY(capture(*host_, QStringLiteral("tabify")));
    drag.release();
    QCOMPARE(host_->tabifiedDockWidgets(first), QList<QDockWidget*>{second});
    QCOMPARE(host_->panelArea(properties), Area::Left);
    QVERIFY(overlay_->isHidden());
}

void DockDesktopTests::floatAndRedock()
{
#ifdef Q_OS_WIN
    auto* panel = host_->panel(explorer);
    QVERIFY(click(titleButton(panel, QStringLiteral("Float Explorer"))));
    QVERIFY(panel->isFloating());
    QVERIFY(QTest::qWaitForWindowExposed(panel, 2500));

    const QPoint target(host_->rect().center().x(), host_->height() / 8);
    const auto globalTarget = host_->mapToGlobal(target);
    panel->setGeometry(QRect(globalTarget - QPoint(95, 30), QSize(200, 115)));
    const auto sample = target + QPoint(0, 12);
    QVERIFY(panel->frameGeometry().contains(host_->mapToGlobal(sample)));
    const auto colorAtSample = [sample](const QPixmap& region) {
        return region.toImage().pixelColor(sample * region.devicePixelRatio());
    };
    const auto accent = FluentTheme::instance().tokens().color(FluentColor::BrandBackground);
    QVERIFY(colorAtSample(grabHostRegion(*host_)) != accent);

    NativeDrag drag;
    QVERIFY(drag.press(panel));
    drag.moveTo(host_.get(), globalTarget);
    QTRY_VERIFY_WITH_TIMEOUT(overlay_->isVisible(), 1500);
    QCOMPARE(overlay_->geometry(), expectedOverlayGeometry());
    QVERIFY(panel->frameGeometry().contains(host_->mapToGlobal(sample)));
    QTRY_COMPARE(colorAtSample(grabHostRegion(*host_)), accent);
    QVERIFY(capture(*host_, QStringLiteral("floating-overlap")));

    // Leave the floating window's bounds before releasing over the host.
    const auto rightTarget = host_->mapToGlobal(QPoint(host_->width() * 7 / 8, host_->height() / 2));
    QVERIFY(!panel->frameGeometry().contains(rightTarget));
    drag.moveTo(host_.get(), rightTarget);
    QVERIFY(drag.release());
    QTRY_VERIFY(!panel->isFloating());
    QCOMPARE(host_->panelArea(explorer), Area::Right);
    QVERIFY(overlay_->isHidden());

    const QPoint outside(host_->mapToGlobal(QPoint()).x() - 25,
                         host_->mapToGlobal(host_->rect().center()).y());
    QVERIFY(screen_->availableGeometry().contains(outside));
    QVERIFY(drag.press(panel));
    drag.moveTo(host_.get(), outside);
    QVERIFY(overlay_->isHidden());
    QVERIFY(drag.release());
    QTRY_VERIFY(panel->isFloating());
    QVERIFY(QTest::qWaitForWindowExposed(panel, 2500));
    const auto offset = titlePoint(panel) - outside;
    QVERIFY2(offset.manhattanLength() <= 3, qPrintable(QStringLiteral("Title offset: (%1, %2)")
                                                       .arg(offset.x()).arg(offset.y())));
    QVERIFY(drag.press(panel));
    drag.moveTo(host_.get(), host_->mapToGlobal(host_->rect().center()));
    QTRY_VERIFY(overlay_->isVisible());
    QCOMPARE(overlay_->geometry(), expectedOverlayGeometry());
    QVERIFY(drag.release());
    QTRY_VERIFY(!panel->isFloating());
    QCOMPARE(host_->panelArea(explorer), Area::Center);
    QVERIFY(overlay_->isHidden());
#endif
}

void DockDesktopTests::crossScreenRedock()
{
#ifdef Q_OS_WIN
    const auto screens = screen_->virtualSiblings();
    if (screens.size() < 2)
        QSKIP("Cross-screen drag requires two screens on the same Windows desktop");
    auto* second = screens.at(screens.first() == screen_ ? 1 : 0);
    auto* panel = host_->panel(explorer);
    QVERIFY(host_->floatPanel(explorer, true));
    panel->setGeometry(QRect(second->availableGeometry().center() - QPoint(100, 60), QSize(200, 120)));
    QVERIFY(QTest::qWaitForWindowExposed(panel, 2500));
    QTRY_COMPARE(panel->windowHandle()->screen(), second);

    NativeDrag drag;
    QVERIFY(drag.press(panel));
    drag.moveTo(host_.get(), host_->mapToGlobal(QPoint(host_->width() / 2, host_->height() / 8)));
    QTRY_VERIFY(overlay_->isVisible());
    QCOMPARE(overlay_->geometry(), expectedOverlayGeometry());
    QCOMPARE(overlay_->windowHandle()->screen(), screen_);
    QVERIFY(drag.release());
    QTRY_VERIFY(!panel->isFloating());
    QCOMPARE(host_->panelArea(explorer), Area::Top);
    QVERIFY(overlay_->isHidden());
#endif
}

void DockDesktopTests::closeAndReopen()
{
    auto* panel = host_->panel(properties);
    QVERIFY(click(titleButton(panel, QStringLiteral("Close Properties"))));
    QCOMPARE(host_->closedPanelIds(), QStringList{properties});
    QVERIFY(panel->isHidden());
    QVERIFY(host_->reopenPanel(properties));
    QVERIFY(panel->isVisible());
    QCOMPARE(host_->dockWidgetArea(panel), Qt::RightDockWidgetArea);
    QVERIFY(host_->closedPanelIds().isEmpty());
}

void DockDesktopTests::restoreLayout()
{
    auto* floating = host_->panel(properties);
    auto* tabs = qobject_cast<FluentTabView*>(host_->centralWidget());
    QVERIFY(tabs);
    QVERIFY(host_->floatPanel(properties, true));
    QVERIFY(QTest::qWaitForWindowExposed(floating, 2500));
    floating->setGeometry(QRect(screen_->availableGeometry().center(), QSize(225, 145)));
    QVERIFY(host_->closePanel(output));
    tabs->tabBar()->moveTab(1, 0);
    tabs->setCurrentWidget(host_->panel(styles));
    const auto savedGeometry = floating->geometry();
    const auto saved = host_->saveLayout();

    QVERIFY(host_->movePanel(explorer, Area::Top));
    QVERIFY(host_->movePanel(properties, Area::Bottom));
    QVERIFY(host_->reopenPanel(output));
    tabs->tabBar()->moveTab(0, 1);
    tabs->setCurrentWidget(host_->panel(notes));

    QVERIFY(host_->restoreLayout(saved));
    QCOMPARE(host_->dockWidgetArea(host_->panel(explorer)), Qt::LeftDockWidgetArea);
    QCOMPARE(host_->dockWidgetArea(host_->panel(output)), Qt::BottomDockWidgetArea);
    QCOMPARE(host_->closedPanelIds(), QStringList{output});
    QVERIFY(host_->panel(output)->isHidden());
    QCOMPARE(host_->centerPanelIds(), (QStringList{styles, notes}));
    QCOMPARE(tabs->currentWidget(), host_->panel(styles));
    QCOMPARE(host_->panelArea(properties), Area::Right);
    QVERIFY(floating->isFloating() && floating->isVisible());
    QVERIFY(QTest::qWaitForWindowExposed(floating, 2500));
    // At fractional scale the native client rectangle can round by one logical pixel.
    QVERIFY((savedGeometry.topLeft() - floating->geometry().topLeft()).manhattanLength() <= 2);
    QVERIFY((savedGeometry.bottomRight() - floating->geometry().bottomRight()).manhattanLength() <= 2);
}

void DockDesktopTests::cancelDrag()
{
    Drag drag(host_->panel(explorer));
    drag.moveTo(host_->mapToGlobal(host_->rect().center()));
    QVERIFY(overlay_->isVisible());
    QCOMPARE(overlay_->geometry(), expectedOverlayGeometry());
    QTest::keyClick(host_->windowHandle(), Qt::Key_Escape);
    QTRY_VERIFY_WITH_TIMEOUT(overlay_->isHidden(), 1500);
    drag.release();
    QCOMPARE(host_->panelArea(explorer), Area::Left);
    QVERIFY(!host_->panel(explorer)->isFloating());
    QVERIFY(overlay_->isHidden());
}

void DockDesktopTests::cancelFloatingDrag()
{
#ifdef Q_OS_WIN
    auto* panel = host_->panel(explorer);
    QVERIFY(host_->floatPanel(explorer, true));
    const auto origin = host_->mapToGlobal(QPoint());
    panel->setGeometry(QRect(origin + QPoint(-45, 45), QSize(200, 120)));
    QVERIFY(QTest::qWaitForWindowExposed(panel, 2500));
    const auto original = panel->geometry();
    const auto outside = titlePoint(panel) + QPoint(0, 80);
    QVERIFY(screen_->availableGeometry().contains(outside));
    QVERIFY(!expectedOverlayGeometry().contains(outside));
    NativeDrag drag;
    QVERIFY(drag.press(panel));
    drag.moveTo(host_.get(), outside);
    QTRY_VERIFY(panel->geometry() != original);
    QVERIFY(overlay_->isHidden());
    QTest::keyClick(panel->windowHandle(), Qt::Key_Escape);
    QVERIFY(drag.release());
    QApplication::processEvents();
    QCOMPARE(panel->geometry(), original);
    QVERIFY(panel->isFloating());
    QVERIFY(overlay_->isHidden());
#endif
}

int main(int argc, char** argv)
{
    if (qEnvironmentVariableIntValue("QT_ENABLE_HIGHDPI_SCALING") > 0)
        QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    DockDesktopTests tests;
    const int result = QTest::qExec(&tests, argc, argv);
    return result == 0 && QApplication::platformName() != QStringLiteral("windows") ? 77 : result;
}

#include "DockDesktopTests.moc"
