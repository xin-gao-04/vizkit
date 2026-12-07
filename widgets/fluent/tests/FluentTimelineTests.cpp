#include <vizkit/fluent/FluentComboBox.h>
#include <vizkit/fluent/FluentTheme.h>
#include <vizkit/fluent/FluentTimeline.h>
#include <vizkit/fluent/FluentToggleButton.h>

#include "OffscreenPlatform.h"

#include <QElapsedTimer>
#include <QImage>
#include <QMouseEvent>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QWheelEvent>

using namespace vizkit::fluent;

namespace {

void showTimeline(FluentTimeline& timeline)
{
    timeline.resize(900, timeline.sizeHint().height());
    timeline.show();
    QApplication::processEvents();
}

QPoint trackPoint(const FluentTimeline& timeline, qint64 time)
{
    return {qRound(timeline.positionForTime(time)), qRound(timeline.trackRect().center().y())};
}

void dragTo(FluentTimeline& timeline, const QPoint& point, Qt::MouseButton button = Qt::LeftButton)
{
    QMouseEvent move(QEvent::MouseMove, point, Qt::NoButton, button, Qt::NoModifier);
    QApplication::sendEvent(&timeline, &move);
}

void wheel(FluentTimeline& timeline, const QPoint& point, int delta, Qt::KeyboardModifiers modifiers,
           int pixels = 0)
{
    QWheelEvent event(point, timeline.mapToGlobal(point), QPoint(0, pixels), QPoint(0, delta), Qt::NoButton,
                      modifiers, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&timeline, &event);
}

} // namespace

class FluentTimelineTests : public QObject
{
    Q_OBJECT

private slots:
    void hostStateAndFormatting();
    void scrubAndKeyboard();
    void scrubInterruption();
    void deletionOnSeek();
    void speedAndLoopControls();
    void markerHitAndSeek();
    void markerColumnsAndReplacement();
    void loopRangeHandles();
    void cursorZoomAndPan();
    void themePainting();
    void denseMarkers();
};

void FluentTimelineTests::hostStateAndFormatting()
{
    FluentTimeline timeline;
    QSignalSpy seek(&timeline, &FluentTimeline::seekRequested);
    QSignalSpy completed(&timeline, &FluentTimeline::scrubFinished);
    QSignalSpy play(&timeline, &FluentTimeline::playRequested);
    QSignalSpy pause(&timeline, &FluentTimeline::pauseRequested);
    QSignalSpy speed(&timeline, &FluentTimeline::speedChanged);
    QSignalSpy loop(&timeline, &FluentTimeline::loopEnabledChanged);
    QSignalSpy loopRange(&timeline, &FluentTimeline::loopRangeChanged);
    timeline.setRange(1000, 9000);
    timeline.setCurrentTime(-2000);
    QCOMPARE(timeline.currentTime(), qint64(1000));
    timeline.setCurrentTime(10000);
    QCOMPARE(timeline.currentTime(), qint64(9000));
    timeline.setCurrentTime(2500);
    QCOMPARE(timeline.currentTime(), qint64(2500));
    QCOMPARE(timeline.formatTime(61234), QStringLiteral("01:01.234"));
    timeline.setTimeFormatter([](qint64 ms) { return QStringLiteral("%1 ms").arg(ms); });
    QCOMPARE(timeline.formatTime(2500), QStringLiteral("2500 ms"));
    timeline.setPlaying(true);
    timeline.setPlaying(false);
    timeline.setSpeed(2);
    timeline.setLoopEnabled(true);
    timeline.setLoopRange(2000, 3000);
    QVERIFY(seek.isEmpty() && completed.isEmpty() && play.isEmpty() && pause.isEmpty());
    QVERIFY(speed.isEmpty() && loop.isEmpty() && loopRange.isEmpty());
}

void FluentTimelineTests::scrubAndKeyboard()
{
    FluentTimeline timeline;
    showTimeline(timeline);
    QSignalSpy seek(&timeline, &FluentTimeline::seekRequested);
    QSignalSpy complete(&timeline, &FluentTimeline::scrubFinished);
    QSignalSpy step(&timeline, &FluentTimeline::stepRequested);
    QSignalSpy play(&timeline, &FluentTimeline::playRequested);
    QSignalSpy pause(&timeline, &FluentTimeline::pauseRequested);
    const QPoint start = trackPoint(timeline, 15000);
    const QPoint middle = trackPoint(timeline, 25000);
    const QPoint end = trackPoint(timeline, 30000);
    QTest::mouseClick(&timeline, Qt::LeftButton, Qt::NoModifier, start);
    QCOMPARE(seek.count(), 1);
    QCOMPARE(complete.count(), 1);
    seek.clear();
    complete.clear();
    QTest::mousePress(&timeline, Qt::LeftButton, Qt::NoModifier, start);
    dragTo(timeline, middle);
    QCOMPARE(seek.count(), 2);
    QCOMPARE(seek.last().at(0).toLongLong(), timeline.timeAtPosition(middle.x()));
    QVERIFY(complete.isEmpty());
    QTest::mouseRelease(&timeline, Qt::LeftButton, Qt::NoModifier, end);
    QCOMPARE(seek.count(), 3);
    QCOMPARE(complete.count(), 1);
    QCOMPARE(complete.first().at(0), seek.last().at(0));
    QCOMPARE(timeline.currentTime(), qint64(0));

    QTest::keyClick(&timeline, Qt::Key_Left);
    QTest::keyClick(&timeline, Qt::Key_Right);
    QCOMPARE(step.count(), 2);
    QCOMPARE(step.at(0).at(0).toInt(), -1);
    QCOMPARE(step.at(1).at(0).toInt(), 1);
    QTest::keyClick(&timeline, Qt::Key_Home);
    QTest::keyClick(&timeline, Qt::Key_End);
    QCOMPARE(seek.at(3).at(0).toLongLong(), timeline.range().first);
    QCOMPARE(seek.at(4).at(0).toLongLong(), timeline.range().last);
    QTest::keyClick(&timeline, Qt::Key_Space);
    QVERIFY(timeline.isPlaying());
    QTest::keyClick(&timeline, Qt::Key_Space);
    QVERIFY(!timeline.isPlaying());
    QCOMPARE(play.count(), 1);
    QCOMPARE(pause.count(), 1);
}

void FluentTimelineTests::speedAndLoopControls()
{
    FluentTimeline timeline;
    showTimeline(timeline);
    const QVector<double> expected{0.25, 0.5, 1, 2, 4, 8, 16};
    const auto supported = timeline.supportedSpeeds();
    QCOMPARE(supported.size(), expected.size());
    auto* picker = timeline.findChild<FluentComboBox*>();
    QVERIFY(picker);
    QCOMPARE(picker->model()->rowCount(), expected.size());
    QSignalSpy speed(&timeline, &FluentTimeline::speedChanged);
    for (int i = 0; i < expected.size(); ++i) {
        const double value = expected.at(i);
        QCOMPARE(supported.at(i), value);
        timeline.setSpeed(value);
        QCOMPARE(timeline.speed(), value);
    }
    QVERIFY(speed.isEmpty());
    timeline.setSpeed(1);
    picker->setFocus();
    QTest::keyClick(picker, Qt::Key_Down, Qt::AltModifier);
    QVERIFY(picker->isPopupVisible());
    QTest::keyClick(picker, Qt::Key_Down);
    QTest::keyClick(picker, Qt::Key_Return);
    QCOMPARE(timeline.speed(), 2.0);
    QCOMPARE(speed.count(), 1);
    QCOMPARE(speed.first().at(0).toDouble(), 2.0);

    auto* loop = timeline.findChild<FluentToggleButton*>();
    QVERIFY(loop);
    QSignalSpy loopChanged(&timeline, &FluentTimeline::loopEnabledChanged);
    QTest::mouseClick(loop, Qt::LeftButton);
    QVERIFY(timeline.isLoopEnabled());
    QCOMPARE(loopChanged.count(), 1);
}

void FluentTimelineTests::scrubInterruption()
{
    FluentTimeline timeline;
    showTimeline(timeline);
    QSignalSpy seek(&timeline, &FluentTimeline::seekRequested);
    QSignalSpy complete(&timeline, &FluentTimeline::scrubFinished);
    const auto start = trackPoint(timeline, 10000);
    const auto middle = trackPoint(timeline, 20000);
    const auto end = trackPoint(timeline, 30000);
    QTest::mousePress(&timeline, Qt::LeftButton, Qt::NoModifier, start);
    dragTo(timeline, middle);
    QEvent ungrab(QEvent::UngrabMouse);
    QApplication::sendEvent(&timeline, &ungrab);
    QTest::mouseRelease(&timeline, Qt::LeftButton, Qt::NoModifier, end);
    QCOMPARE(seek.count(), 2);
    QCOMPARE(complete.count(), 1);
    QCOMPARE(complete.first(), seek.last());

    showTimeline(timeline);
    QTest::mousePress(&timeline, Qt::LeftButton, Qt::NoModifier, start);
    connect(&timeline, &FluentTimeline::seekRequested, &timeline, &QWidget::hide);
    QTest::mouseRelease(&timeline, Qt::LeftButton, Qt::NoModifier, end);
    QCOMPARE(seek.count(), 4);
    QCOMPARE(complete.count(), 2);
    QCOMPARE(complete.last(), seek.last());
}

void FluentTimelineTests::deletionOnSeek()
{
    for (bool marker : {false, true}) {
        QPointer<FluentTimeline> timeline = new FluentTimeline;
        showTimeline(*timeline);
        const auto start = trackPoint(*timeline, 10000);
        if (marker)
            timeline->addMarker({QStringLiteral("marker"), 10000, {}, {}});
        QTest::mousePress(timeline, Qt::LeftButton, Qt::NoModifier, start);
        connect(timeline.data(), &FluentTimeline::seekRequested, this, [widget = timeline.data()] { delete widget; });
        const auto end = marker ? start : trackPoint(*timeline, 20000);
        QMouseEvent release(QEvent::MouseButtonRelease, end, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(timeline, &release);
        QVERIFY(timeline.isNull());
    }
}

void FluentTimelineTests::markerHitAndSeek()
{
    FluentTimeline timeline;
    showTimeline(timeline);
    timeline.addMarker({QStringLiteral("later"), 40000, QStringLiteral("Layer"), {}});
    timeline.addMarker({QStringLiteral("camera"), 11000, QStringLiteral("Camera"), {}, 11000});
    const auto camera = trackPoint(timeline, 11000);
    QCOMPARE(timeline.markerAt(camera), QStringLiteral("camera"));
    QCOMPARE(timeline.markerAt(trackPoint(timeline, 17000)), QStringLiteral("camera"));
    QVERIFY(timeline.markerAt(trackPoint(timeline, 28000)).isEmpty());
    QSignalSpy clicked(&timeline, &FluentTimeline::markerClicked);
    QSignalSpy seek(&timeline, &FluentTimeline::seekRequested);
    QTest::mouseClick(&timeline, Qt::LeftButton, Qt::NoModifier, camera);
    QCOMPARE(clicked.count(), 1);
    QCOMPARE(clicked.first().at(0).toString(), QStringLiteral("camera"));
    QCOMPARE(seek.count(), 1);
    QCOMPARE(seek.first().at(0).toLongLong(), qint64(11000));

    timeline.setVisibleRange(15000, 30000);
    QCOMPARE(timeline.markerAt(trackPoint(timeline, 17000)), QStringLiteral("camera"));
    QVERIFY(timeline.removeMarker(QStringLiteral("camera")));
    QVERIFY(timeline.markerAt(trackPoint(timeline, 17000)).isEmpty());
    timeline.setVisibleRange(0, 60000);
    timeline.addMarker({QStringLiteral("later"), 42000, {}, {}});
    QVERIFY(timeline.markerAt(trackPoint(timeline, 40000)).isEmpty());
    QCOMPARE(timeline.markerAt(trackPoint(timeline, 42000)), QStringLiteral("later"));
    timeline.clearMarkers();
    QVERIFY(timeline.markerAt(trackPoint(timeline, 42000)).isEmpty());
}

void FluentTimelineTests::markerColumnsAndReplacement()
{
    FluentTimeline timeline;
    showTimeline(timeline);
    timeline.setRange(0, 600000);
    const auto id = QStringLiteral("first");
    const auto later = QStringLiteral("later");
    const auto bounds = timeline.trackRect();
    const qreal scale = timeline.devicePixelRatioF();
    const qreal x = (qRound(bounds.center().x() * scale) + 0.2) / scale;
    const auto time = timeline.timeAtPosition(x);
    const QPointF sameColumn(timeline.positionForTime(time + 1), bounds.center().y());
    const QColor firstColor(Qt::red);
    const QColor laterColor(Qt::blue);
    timeline.addMarker({id, time, {}, firstColor, 200000});
    timeline.addMarker({later, time + 1, {}, laterColor, 250000});
    QCOMPARE(timeline.markerAt(sameColumn), id);
    const qreal row = bounds.center().y() + 5;
    const QPointF overlap(timeline.positionForTime(time + 100000), row);
    const QPointF tail(timeline.positionForTime(time + 220000), row);
    QCOMPARE(timeline.markerAt(overlap), id);
    QCOMPARE(timeline.markerAt(tail), later);
    const auto image = timeline.grab().toImage();
    QCOMPARE(image.pixelColor((overlap * image.devicePixelRatio()).toPoint()), firstColor);
    QCOMPARE(image.pixelColor((tail * image.devicePixelRatio()).toPoint()), laterColor);
    QVERIFY(timeline.markerAt(QPointF(sameColumn.x(), bounds.center().y() - 7)).isEmpty());

    const auto point = trackPoint(timeline, time);
    QSignalSpy seek(&timeline, &FluentTimeline::seekRequested);
    QSignalSpy clicked(&timeline, &FluentTimeline::markerClicked);
    QTest::mousePress(&timeline, Qt::LeftButton, Qt::NoModifier, point);
    timeline.addMarker({id, time - 1, QStringLiteral("Updated"), {}});
    QCOMPARE(timeline.markerAt(point), id);
    QTest::mouseRelease(&timeline, Qt::LeftButton, Qt::NoModifier, point);
    QVERIFY(seek.isEmpty() && clicked.isEmpty());
    QTest::mouseClick(&timeline, Qt::LeftButton, Qt::NoModifier, point);
    QCOMPARE(seek.count(), 1);
    QCOMPARE(seek.first().at(0).toLongLong(), time - 1);
    QCOMPARE(clicked.count(), 1);
}

void FluentTimelineTests::loopRangeHandles()
{
    FluentTimeline timeline;
    timeline.setRange(1000, 61000);
    timeline.setLoopRange(80000, -1000);
    QCOMPARE(timeline.loopRange().first, qint64(1000));
    QCOMPARE(timeline.loopRange().last, qint64(61000));
    timeline.setLoopRange(15000, 45000);
    showTimeline(timeline);
    QSignalSpy changed(&timeline, &FluentTimeline::loopRangeChanged);
    QSignalSpy seek(&timeline, &FluentTimeline::seekRequested);
    const int y = qRound(timeline.trackRect().bottom()) - 4;
    const QPoint in(qRound(timeline.positionForTime(15000)) - 2, y);
    const QPoint out(qRound(timeline.positionForTime(45000)) + 2, y);
    const QPoint movedIn = in + QPoint(75, 0);
    QTest::mousePress(&timeline, Qt::LeftButton, Qt::NoModifier, in);
    dragTo(timeline, movedIn);
    QTest::mouseRelease(&timeline, Qt::LeftButton, Qt::NoModifier, movedIn);
    QVERIFY(timeline.loopRange().first > 15000);
    QCOMPARE(timeline.loopRange().last, qint64(45000));
    QCOMPARE(changed.count(), 1);
    QTest::mousePress(&timeline, Qt::LeftButton, Qt::NoModifier, out);
    dragTo(timeline, QPoint(in.x(), y));
    QTest::mouseRelease(&timeline, Qt::LeftButton, Qt::NoModifier, QPoint(in.x(), y));
    QCOMPARE(timeline.loopRange().first, timeline.loopRange().last);
    QCOMPARE(changed.count(), 2);
    QCOMPARE(changed.last().at(1).toLongLong(), timeline.loopRange().last);
    QVERIFY(seek.isEmpty());
}

void FluentTimelineTests::cursorZoomAndPan()
{
    FluentTimeline timeline;
    showTimeline(timeline);
    const QPoint anchor = trackPoint(timeline, 23000);
    const auto time = timeline.timeAtPosition(anchor.x());
    QSignalSpy changed(&timeline, &FluentTimeline::visibleRangeChanged);
    timeline.zoomAt(2, anchor.x());
    QCOMPARE(timeline.visibleRange().last - timeline.visibleRange().first, qint64(30000));
    QVERIFY(qAbs(timeline.timeAtPosition(anchor.x()) - time) <= 1);
    QCOMPARE(changed.count(), 1);
    wheel(timeline, anchor, 120, Qt::ControlModifier);
    QVERIFY(timeline.visibleRange().last - timeline.visibleRange().first < 30000);
    QVERIFY(qAbs(timeline.timeAtPosition(anchor.x()) - time) <= 1);
    const auto beforeTouchpad = timeline.visibleRange();
    wheel(timeline, anchor, 0, Qt::ControlModifier, 40);
    QVERIFY(timeline.visibleRange().last - timeline.visibleRange().first < beforeTouchpad.last - beforeTouchpad.first);
    QVERIFY(qAbs(timeline.timeAtPosition(anchor.x()) - time) <= 1);
    const auto beforePan = timeline.visibleRange();
    wheel(timeline, anchor, -120, Qt::NoModifier);
    QVERIFY(timeline.visibleRange().first > beforePan.first);
    QCOMPARE(timeline.visibleRange().last - timeline.visibleRange().first, beforePan.last - beforePan.first);
    const auto beforeDrag = timeline.visibleRange().first;
    QTest::mousePress(&timeline, Qt::MiddleButton, Qt::NoModifier, anchor);
    dragTo(timeline, anchor + QPoint(50, 0), Qt::MiddleButton);
    QTest::mouseRelease(&timeline, Qt::MiddleButton, Qt::NoModifier, anchor + QPoint(50, 0));
    QVERIFY(timeline.visibleRange().first < beforeDrag);
}

void FluentTimelineTests::themePainting()
{
    auto& theme = FluentTheme::instance();
    const auto old = theme.mode();
    FluentTimeline timeline;
    showTimeline(timeline);
    timeline.setLoopRange(10000, 30000);
    timeline.setLoopEnabled(true);
    timeline.setCurrentTime(20000);
    theme.setMode(FluentTheme::Mode::Light);
    const auto light = timeline.grab().toImage();
    theme.setMode(FluentTheme::Mode::Dark);
    const auto dark = timeline.grab().toImage();
    theme.setMode(old);
    QVERIFY(!light.isNull() && !dark.isNull());
    const QPoint sample = trackPoint(timeline, 35000) + QPoint(0, 11);
    QVERIFY(light.pixelColor(sample * light.devicePixelRatio()).lightness() >
            dark.pixelColor(sample * dark.devicePixelRatio()).lightness());
}

void FluentTimelineTests::denseMarkers()
{
    FluentTimeline timeline;
    timeline.setRange(0, 100000);
    showTimeline(timeline);
    QImage image(timeline.size(), QImage::Format_ARGB32_Premultiplied);
    QElapsedTimer timer;
    timer.start();
    for (int i = 9999; i >= 0; --i)
        timeline.addMarker({QString::number(i), i * 10, {}, {}, i % 4 == 0 ? 80 : 0});
    const double addMs = timer.nsecsElapsed() / 1000000.0;
    timer.restart();
    timeline.render(&image);
    const double paintMs = timer.nsecsElapsed() / 1000000.0;
    timer.restart();
    int hits = 0;
    for (int i = 0; i < 1000; ++i)
        hits += !timeline.markerAt(trackPoint(timeline, i * 100)).isEmpty();
    const double hitMs = timer.nsecsElapsed() / 1000000.0;
    qInfo("10,000 markers: add %.2f ms, first render %.2f ms, 1,000 hits %.2f ms", addMs, paintMs, hitMs);
    QCOMPARE(hits, 1000);
#ifdef NDEBUG
    QVERIFY(paintMs < 50);
    QVERIFY(addMs < 100 && hitMs < 50);
#else
    QVERIFY(paintMs < 250 && addMs < 500 && hitMs < 250);
#endif
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    FluentTimelineTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentTimelineTests.moc"
