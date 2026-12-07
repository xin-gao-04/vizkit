#include <vizkit/fluent/FluentFramelessWindow.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentProgressBar.h>
#include <vizkit/fluent/FluentSearchBox.h>
#include <vizkit/fluent/FluentStatusBar.h>
#include <vizkit/fluent/FluentTheme.h>
#include <vizkit/fluent/FluentTitleBar.h>

#include "OffscreenPlatform.h"
#include "../src/layout/WindowChromeMetrics.h"

#include <QAbstractButton>
#include <QElapsedTimer>
#include <QImage>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QVBoxLayout>

using namespace vizkit::fluent;

class FluentWindowChromeTests : public QObject
{
    Q_OBJECT

private slots:
    void titleBarActions();
    void centerAndTrailingWidgets();
    void hitTestBorders();
    void titleHitTest();
    void nativeFrameFallback();
    void messageTimeout();
    void statusSlotsAndProgress();
    void themePainting();
};

void FluentWindowChromeTests::titleBarActions()
{
    QWidget window;
    QVBoxLayout layout(&window);
    FluentTitleBar title;
    title.setTargetWindow(&window);
    layout.addWidget(&title);
    window.resize(640, 240);
    window.show();
    QApplication::processEvents();
    QSignalSpy minimize(&title, &FluentTitleBar::minimizeRequested);
    QSignalSpy maximize(&title, &FluentTitleBar::maximizeRequested);
    QSignalSpy close(&title, &FluentTitleBar::closeRequested);

    auto* maxButton = title.maximizeButton();
    QCOMPARE(maxButton->accessibleName(), QStringLiteral("Maximize"));
    const auto normal = maxButton->grab().toImage();
    window.showMaximized();
    QCOMPARE(maxButton->accessibleName(), QStringLiteral("Restore"));
    QVERIFY(normal != maxButton->grab().toImage());
    QTest::mouseClick(maxButton, Qt::LeftButton);
    QVERIFY(!window.isMaximized());
    QCOMPARE(maxButton->accessibleName(), QStringLiteral("Maximize"));
    QTest::mouseDClick(&title, Qt::LeftButton, Qt::NoModifier, QPoint(40, 20));
    QVERIFY(window.isMaximized());
    QTest::mouseClick(maxButton, Qt::LeftButton);
    QVERIFY(!window.isMaximized());
    QCOMPARE(maximize.count(), 3);

    QTest::mouseClick(title.minimizeButton(), Qt::LeftButton);
    QVERIFY(window.isMinimized());
    QCOMPARE(minimize.count(), 1);
    window.showNormal();
    QTest::mouseClick(title.closeButton(), Qt::LeftButton);
    QVERIFY(!window.isVisible());
    QCOMPARE(close.count(), 1);
}

void FluentWindowChromeTests::centerAndTrailingWidgets()
{
    FluentTitleBar title;
    auto* search = new FluentSearchBox;
    auto* trailing = new FluentLabel(QStringLiteral("Notes"));
    search->setFixedWidth(180);
    title.setCenterWidget(search);
    title.addTrailingWidget(trailing);
    title.resize(720, title.height());
    title.show();
    QApplication::processEvents();
    QCOMPARE(title.centerWidget(), search);
    QCOMPARE(search->parentWidget(), &title);
    QVERIFY(qAbs(search->geometry().center().x() - title.rect().center().x()) <= 1);
    QVERIFY(search->geometry().right() < trailing->geometry().left());
    QVERIFY(trailing->geometry().right() < title.minimizeButton()->geometry().left());

    title.addTrailingWidget(search);
    QVERIFY(!title.centerWidget());
    QPointer<QWidget> moved = search;
    auto* replacement = new FluentLabel(QStringLiteral("Home"));
    title.setCenterWidget(replacement);
    QCOMPARE(title.centerWidget(), replacement);
    QPointer<QWidget> previous = replacement;
    title.setCenterWidget(nullptr);
    QTRY_VERIFY(previous.isNull());
    QVERIFY(moved && moved->isVisible());
    QVERIFY(trailing->geometry().right() < moved->geometry().left());
}

void FluentWindowChromeTests::hitTestBorders()
{
    using Hit = FluentFramelessWindow::HitTest;
    const QSize size(640, 480);
    const auto hit = [&size](int x, int y, unsigned dpi = 96, bool maximized = false, Hit area = Hit::Client) {
        return FluentFramelessWindow::hitTest(QPoint(x, y), size, dpi, maximized, area);
    };
    QCOMPARE(hit(0, 0), Hit::TopLeft);
    QCOMPARE(hit(400, 0), Hit::Top);
    QCOMPARE(hit(639, 0), Hit::TopRight);
    QCOMPARE(hit(0, 80), Hit::Left);
    QCOMPARE(hit(639, 80), Hit::Right);
    QCOMPARE(hit(0, 479), Hit::BottomLeft);
    QCOMPARE(hit(400, 479), Hit::Bottom);
    QCOMPARE(hit(639, 479), Hit::BottomRight);
    QCOMPARE(hit(200, 40), Hit::Client);
    QCOMPARE(hit(30, 11, 144, false, Hit::Caption), Hit::Top);
    QCOMPARE(hit(30, 12, 144, false, Hit::Caption), Hit::Caption);
    QCOMPARE(hit(0, 0, 192, true, Hit::Caption), Hit::Caption);
    QCOMPARE(detail::scaleResizeBorder(QSize(10, 15), 120, 144), QSize(12, 18));
    QCOMPARE(detail::scaleResizeBorder(QSize(12, 18), 144, 96), QSize(8, 12));

    QElapsedTimer timer;
    timer.start();
    int borderHits = 0;
    for (int i = 0; i < 100000; ++i)
        borderHits += hit(i % 40, 30, 144) == Hit::Left;
    const double hitMs = timer.nsecsElapsed() / 1000000.0;
    QCOMPARE(borderHits, 30000);
    qInfo("100,000 hit tests: %.2f ms", hitMs);
}

void FluentWindowChromeTests::titleHitTest()
{
    using Hit = FluentFramelessWindow::HitTest;
    QWidget window;
    QWidget other;
    QWidget container(&window);
    container.setGeometry(8, 12, 700, 90);
    auto* title = new FluentTitleBar(&container);
    title->setGeometry(5, 6, 690, title->height());
    auto* search = new FluentSearchBox;
    auto* command = new QPushButton(QStringLiteral("Options"));
    title->setCenterWidget(search);
    title->addTrailingWidget(command);
    FluentFramelessWindow chrome(&window, title);
    window.resize(720, 240);
    window.show();
    title->setWindowButtonsVisible(true);
    QApplication::processEvents();

    const auto centerOf = [&window](QWidget* widget) {
        return widget->mapTo(&window, widget->rect().center());
    };
    const QPoint caption = title->mapTo(&window, QPoint(20, title->height() / 2));
    QCOMPARE(chrome.titleHitTest(caption), Hit::Caption);
    QCOMPARE(chrome.titleHitTest(centerOf(search)), Hit::Client);
    QCOMPARE(chrome.titleHitTest(centerOf(command)), Hit::Client);
    QCOMPARE(chrome.titleHitTest(centerOf(title->maximizeButton())), Hit::MaximizeButton);
    QCOMPARE(chrome.titleHitTest(centerOf(title->closeButton())), Hit::Client);

    container.setParent(&other);
    other.show();
    container.show();
    QVERIFY(title->isVisible());
    QCOMPARE(title->targetWindow(), nullptr);
    QCOMPARE(chrome.titleHitTest(caption), Hit::Client);
    container.setParent(&window);
    container.show();
    QCOMPARE(title->targetWindow(), &window);
    QCOMPARE(chrome.titleHitTest(caption), Hit::Caption);
    delete title;
    QCOMPARE(chrome.titleHitTest(caption), Hit::Client);
}

void FluentWindowChromeTests::nativeFrameFallback()
{
    QWidget window;
    FluentTitleBar title(&window);
    FluentFramelessWindow chrome(&window, &title);
    QCOMPARE(title.targetWindow(), &window);
    QVERIFY(!chrome.isActive());
    QVERIFY(!title.windowButtonsVisible());
    QVERIFY(!(window.windowFlags() & Qt::FramelessWindowHint));
    chrome.setEnabled(false);
    QVERIFY(!chrome.isEnabled());
    chrome.setEnabled(true);
    QVERIFY(!title.windowButtonsVisible());
}

void FluentWindowChromeTests::messageTimeout()
{
    FluentStatusBar status;
    QSignalSpy changes(&status, &FluentStatusBar::messageChanged);
    status.showMessage(QStringLiteral("Saving"), 50);
    QCOMPARE(status.currentMessage(), QStringLiteral("Saving"));
    QTRY_VERIFY(status.currentMessage().isEmpty());
    QCOMPARE(changes.count(), 2);
    QCOMPARE(changes.last().first().toString(), QString());

    status.showMessage(QStringLiteral("Checking"), 40);
    status.showMessage(QStringLiteral("Ready"), 0, FluentStatus::Success);
    QTest::qWait(70);
    QCOMPARE(status.currentMessage(), QStringLiteral("Ready"));
    status.clearMessage();
    QVERIFY(status.currentMessage().isEmpty());
}

void FluentWindowChromeTests::statusSlotsAndProgress()
{
    FluentStatusBar status;
    auto* left = status.addLeftItem(QStringLiteral("Ready"));
    auto* secondLeft = new FluentLabel(QStringLiteral("Synced"));
    status.addLeftItem(secondLeft);
    auto* right = status.addRightItem(QStringLiteral("Page 1"));
    auto* secondRight = status.addRightItem(QStringLiteral("100%"));
    status.resize(680, status.sizeHint().height());
    status.show();
    QApplication::processEvents();
    QVERIFY(left->x() < secondLeft->x());
    QVERIFY(secondLeft->x() < right->x());
    QVERIFY(right->x() < secondRight->x());

    using Mode = FluentStatusBar::ProgressMode;
    QSignalSpy modeChanges(&status, &FluentStatusBar::progressModeChanged);
    auto* progress = status.progressBar();
    QCOMPARE(status.progressMode(), Mode::Hidden);
    QVERIFY(progress->isHidden());
    status.setProgressMode(Mode::Determinate);
    progress->setRange(10, 70);
    progress->setValue(35);
    QVERIFY(progress->isVisible() && !progress->isIndeterminate());
    QCOMPARE(progress->value(), 35);
    status.setProgressMode(Mode::Indeterminate);
    QVERIFY(progress->isVisible() && progress->isIndeterminate());
    status.setProgressMode(Mode::Determinate);
    QCOMPARE(progress->minimum(), 10);
    QCOMPARE(progress->maximum(), 70);
    status.setProgressMode(Mode::Hidden);
    QVERIFY(progress->isHidden());
    QCOMPARE(modeChanges.count(), 4);
    QCOMPARE(modeChanges.at(1).at(0).value<Mode>(), Mode::Indeterminate);

    status.setProgressMode(Mode::Determinate);
    progress->setRange(0, 0);
    QCOMPARE(status.progressMode(), Mode::Indeterminate);
    status.setProgressMode(Mode::Determinate);
    QCOMPARE(status.progressMode(), Mode::Determinate);
    QVERIFY(!progress->isIndeterminate());
    progress->hide();
    QCOMPARE(status.progressMode(), Mode::Hidden);
}

void FluentWindowChromeTests::themePainting()
{
    auto& theme = FluentTheme::instance();
    const auto original = theme.mode();
    theme.setMode(FluentTheme::Mode::Light);
    QWidget window;
    window.setPalette(theme.tokens().widgetPalette());
    QVBoxLayout layout(&window);
    layout.setContentsMargins(0, 0, 0, 0);
    layout.setSpacing(0);
    FluentTitleBar title;
    title.setTitle(QStringLiteral("Notes"));
    title.setCenterWidget(new FluentSearchBox);
    auto* titleItem = new QLabel(QStringLiteral("Notes"));
    title.addTrailingWidget(titleItem);
    FluentStatusBar status;
    status.addLeftItem(QStringLiteral("Ready"));
    auto* statusItem = new QLabel(QStringLiteral("Online"));
    status.addRightItem(statusItem);
    status.setProgressMode(FluentStatusBar::ProgressMode::Determinate);
    status.progressBar()->setValue(70);
    layout.addWidget(&title);
    layout.addWidget(&status);
    window.resize(720, window.sizeHint().height());
    window.show();
    QApplication::processEvents();

    const auto light = window.grab().toImage();
    const auto lightText = theme.tokens().widgetPalette().color(QPalette::WindowText);
    const auto titleLightText = titleItem->palette().color(QPalette::WindowText);
    const auto statusLightText = statusItem->palette().color(QPalette::WindowText);
    theme.setMode(FluentTheme::Mode::Dark);
    const auto dark = window.grab().toImage();
    const auto darkText = theme.tokens().widgetPalette().color(QPalette::WindowText);
    const auto titleDarkText = titleItem->palette().color(QPalette::WindowText);
    const auto statusDarkText = statusItem->palette().color(QPalette::WindowText);
    theme.setMode(original);
    QCOMPARE(titleLightText, lightText);
    QCOMPARE(statusLightText, lightText);
    QCOMPARE(titleDarkText, darkText);
    QCOMPARE(statusDarkText, darkText);
    const QPoint titleSample(4, 8);
    const QPoint statusSample(4, title.height() + 4);
    for (const auto& sample : {titleSample, statusSample})
        QVERIFY(light.pixelColor(sample * light.devicePixelRatio()).lightness() >
                dark.pixelColor(sample * dark.devicePixelRatio()).lightness());

    QImage image(window.size(), QImage::Format_ARGB32_Premultiplied);
    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < 200; ++i)
        window.render(&image);
    qInfo("200 title and status renders: %.2f ms", timer.nsecsElapsed() / 1000000.0);
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    FluentWindowChromeTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentWindowChromeTests.moc"
