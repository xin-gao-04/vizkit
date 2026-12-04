#include <vizkit/orbittrace/Motion.h>
#include <vizkit/orbittrace/TrajectoryCanvas.h>
#include "ParabolaDemo.h"

#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QMenu>
#include <QMouseEvent>
#include <QSlider>
#include <QTest>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QWheelEvent>

#include <limits>
#include <algorithm>
#include <cmath>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <psapi.h>
#endif

using namespace vizkit::orbittrace;
using vizkit::orbittrace::demo::ParabolaDemo;

class OrbitTraceTests final : public QObject {
    Q_OBJECT

private slots:
    void liveSamplesDriveTheView();
    void viewControls();
    void cameraGestures();
    void labSampleValidation();
    void sampleTimesRoundToMilliseconds();
    void labSampleGeographicReference();
    void largeLabSampleHistory();
    void defaultDemoStartsSecondParabolaAfterDelay();
    void independentTrackTimestamps();
    void legendRefitsVisibleTracks();
    void screenDensityAndExactPicking();
    void trackLifecycleAndHistory();
    void idleMarksLastPointAndRecovers();
    void speedReadoutsAndColoring();
    void rangeLockAndPan();
    void denseLiveFrames();
    void rollingHistory();
    void trimAcrossHistoryBlocks();
};

void OrbitTraceTests::liveSamplesDriveTheView()
{
    TrajectoryCanvas canvas;
    canvas.resize(640, 440);
    canvas.setControlsVisible(false);
    canvas.setView(ViewMode::XY);
    const QImage empty = canvas.grab().toImage();
    QCOMPARE(canvas.labSampleCount(), 0);
    QVERIFY(canvas.appendLabSample({2.125, QVector3D()}));
    QVERIFY(canvas.grab().toImage() != empty);
    const QPoint origin(canvas.width() / 2, qRound(canvas.height() * 0.47));
    QTest::mouseClick(&canvas, Qt::LeftButton, Qt::NoModifier, origin);
    const QString first = canvas.selectedSampleText();
    QVERIFY(first.contains(QStringLiteral("2.125 s")));
    QVERIFY(canvas.appendLabSample({5.875, QVector3D(10, 10, 0)}));
    const QImage before = canvas.grab().toImage();
    // The new point is within the existing bounds. Only the trail and its head change.
    QVERIFY(canvas.appendLabSample({9.25, QVector3D(8, 2, 0)}));
    QCOMPARE(canvas.labSampleCount(), 3);
    QCOMPARE(canvas.time(), 9.25);
    QCOMPARE(canvas.selectedSampleText(), first);
    const QImage after = canvas.grab().toImage();
    QVERIFY(after != before);
    QTest::qWait(100);
    QCOMPARE(canvas.grab().toImage(), after);
    QCOMPARE(canvas.time(), 9.25);
    QTest::mouseClick(&canvas, Qt::LeftButton, Qt::NoModifier, QPoint(canvas.width() - 5, 5));
    QVERIFY(canvas.selectedSampleText().isEmpty());

    canvas.clearSamples();
    QCOMPARE(canvas.labSampleCount(), 0);
    QCOMPARE(canvas.time(), 0.0);
    QCOMPARE(canvas.grab().toImage(), empty);
    QVERIFY(canvas.appendLabSample({0.0, QVector3D()}));
    QVERIFY(canvas.selectSample(0, 0));
}

void OrbitTraceTests::viewControls()
{
    TrajectoryCanvas canvas;
    canvas.resize(640, 440);
    canvas.show();
    QApplication::processEvents();
    QVERIFY(canvas.controlsVisible());
    QVERIFY(canvas.findChildren<QSlider*>().isEmpty());
    auto* reset = canvas.findChild<QToolButton*>(QStringLiteral("canvasReset"));
    QVERIFY(reset);
    QVERIFY(canvas.appendLabSample({1.0, QVector3D()}));
    QVERIFY(canvas.appendLabSample({2.0, QVector3D(1, 4, 2)}));
    const QRect scene(5, 110, 625, 235);
    const QImage initial = canvas.grab(scene).toImage();
    auto* xy = canvas.findChild<QAction*>(QStringLiteral("canvasViewXY"));
    QVERIFY(xy);
    QMenu* menu = reset->menu();
    QVERIFY(menu);
    QTimer::singleShot(0, menu, [menu, xy] {
        QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(xy).center());
        menu->close();
    });
    reset->showMenu();
    QVERIFY(canvas.grab(scene).toImage() != initial);
    QTest::mouseClick(reset, Qt::LeftButton, Qt::NoModifier, QPoint(6, reset->height() / 2));
    QCOMPARE(canvas.grab(scene).toImage(), initial);
    auto* theme = canvas.findChild<QAction*>(QStringLiteral("canvasTheme"));
    QVERIFY(theme);
    theme->trigger();
    QCOMPARE(canvas.theme(), TrajectoryTheme::Light);
    canvas.setControlsVisible(false);
    QVERIFY(canvas.appendLabSample({4.0, QVector3D(2, 4, 6)}));
    canvas.setControlsVisible(true);
    QCOMPARE(canvas.time(), 4.0);
}

void OrbitTraceTests::cameraGestures()
{
    TrajectoryCanvas canvas;
    canvas.resize(640, 440);
    canvas.setControlsVisible(false);
    QVERIFY(canvas.appendLabSample({0.0, QVector3D()}));
    QVERIFY(canvas.appendLabSample({3.0, QVector3D(2, 4, 3)}));
    const QImage initial = canvas.grab().toImage();
    const QPoint start = canvas.rect().center();
    const QPoint end = start + QPoint(50, 30);
    QTest::mousePress(&canvas, Qt::LeftButton, Qt::NoModifier, start);
    QMouseEvent move(QEvent::MouseMove, end, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &move);
    QTest::mouseRelease(&canvas, Qt::LeftButton, Qt::NoModifier, end);
    const QImage rotated = canvas.grab().toImage();
    QVERIFY(rotated != initial);
    QVERIFY(canvas.selectedSampleText().isEmpty());
    QWheelEvent wheel(end, canvas.mapToGlobal(end), QPoint(), QPoint(0, 120),
                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&canvas, &wheel);
    QVERIFY(canvas.grab().toImage() != rotated);
    QCOMPARE(canvas.time(), 3.0);
    canvas.resetCamera();
    QCOMPARE(canvas.grab().toImage(), initial);
}

void OrbitTraceTests::sampleTimesRoundToMilliseconds()
{
    TrajectoryCanvas canvas;
    QVERIFY(canvas.appendLabSample({0.1 + 0.2, {}}));
    QVERIFY(canvas.appendLabSample({1.9999, {}}));
    QVERIFY(canvas.appendLabSample({2.0001, QVector3D(1, 0, 0)}));
    QCOMPARE(canvas.time(), 2.0001);
    QVERIFY(canvas.selectSample(0, 0));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 0.300 s\n")));
    QVERIFY(canvas.selectSample(0, 1));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 2.000 s\n")));
    QVERIFY(canvas.setLabReference({10.0, 20.0, 100.0}));
    QVERIFY(canvas.selectSample(0, 2));
    const QString last = canvas.selectedSampleText();
    QVERIFY(last.contains(QStringLiteral(" 2.000 s\n")));
    QVERIFY(last.contains(QStringLiteral(" 5000.00 m/s\n")));
}

void OrbitTraceTests::labSampleValidation()
{
    TrajectoryCanvas canvas;
    canvas.resize(640, 440);
    QVERIFY(!canvas.appendLabSample({-1.0, QVector3D()}));
    QCOMPARE(canvas.labSampleCount(), 0);
    QCOMPARE(canvas.time(), 0.0);
    QVERIFY(canvas.appendLabSample({0.0, QVector3D(1, 2, 3)}));
    QVERIFY(canvas.appendLabSample({2.0, QVector3D(4, 5, 6)}));
    const QImage beforeRejection = canvas.grab().toImage();
    QVERIFY(!beforeRejection.isNull());

    const float infinity = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const double invalidTime = std::numeric_limits<double>::quiet_NaN();
    const MotionSample rejected[] = {
        {2.0, QVector3D(9, 9, 9)}, {1.0, QVector3D()},
        {invalidTime, QVector3D()}, {std::numeric_limits<double>::infinity(), QVector3D()},
        {3.0, QVector3D(infinity, 0, 0)}, {3.0, QVector3D(0, nan, 0)},
        {3.0, QVector3D(0, 0, -infinity)},
    };
    for (const auto& sample : rejected) {
        QVERIFY(!canvas.appendLabSample(sample));
        QCOMPARE(canvas.labSampleCount(), 2);
        QCOMPARE(canvas.time(), 2.0);
    }
    QCOMPARE(canvas.grab().toImage(), beforeRejection);
    QVERIFY(canvas.appendLabSample({3.0, QVector3D(7, 8, 9)}));

    QCOMPARE(canvas.labSampleCount(), 3);
    QCOMPARE(canvas.time(), 3.0);
    QVERIFY(!canvas.selectSample(1, 0));
    QVERIFY(!canvas.selectSample(0, -1));
    QVERIFY(!canvas.selectSample(0, 3));
}

void OrbitTraceTests::labSampleGeographicReference()
{
    TrajectoryCanvas canvas;
    canvas.resize(640, 440);
    const GeographicFrame station{10.0, 20.0, 100.0};
    QCOMPARE(station.axisLabel(0, 0.0, 0.001), QStringLiteral("10.000000\u00b0E"));
    QCOMPARE(station.axisLabel(1, 0.0, 1000.0), QStringLiteral("20.000000\u00b0N"));
    const GeographicFrame rounded{-10.12345678, -20.87654321, 0.0};
    QCOMPARE(rounded.axisLabel(0, 0.0, 0.001), QStringLiteral("10.123457\u00b0W"));
    QCOMPARE(rounded.axisLabel(1, 0.0, 0.001), QStringLiteral("20.876543\u00b0S"));
    QVERIFY(canvas.setLabReference(station));
    QVERIFY(canvas.appendLabSample({1.0, QVector3D()}));
    QVERIFY(canvas.appendLabSample({3.0, QVector3D(125, -230, 12.5)}));
    QCOMPARE(canvas.time(), 3.0);
    QVERIFY(canvas.selectSample(0, 1));

    const QString readout = canvas.selectedSampleText();
    QVERIFY2(readout.contains(QStringLiteral("\u7ecf\u5ea6 ") + station.axisLabel(0, 125, 0.001)),
             qPrintable(readout));
    QVERIFY2(readout.contains(QStringLiteral("\u7eac\u5ea6 ") + station.axisLabel(1, -230, 0.001)),
             qPrintable(readout));
    QVERIFY2(readout.contains(QStringLiteral("\u9ad8\u5ea6 112.500 m")), qPrintable(readout));
    const QImage calibrated = canvas.grab().toImage();
    QVERIFY(!calibrated.isNull());
    QVERIFY(!canvas.setLabReference(GeographicFrame{10.0, 95.0, 101.0}));
    QCOMPARE(canvas.selectedSampleText(), readout);
    QCOMPARE(canvas.grab().toImage(), calibrated);
    QCOMPARE(canvas.labSampleCount(), 2);
    QCOMPARE(canvas.time(), 3.0);

    QVERIFY(canvas.selectSample(0, 0));
    const QString origin = canvas.selectedSampleText();
    QVERIFY2(origin.contains(QStringLiteral("100.000 m")), qPrintable(origin));
    QVERIFY(canvas.setLabReference(GeographicFrame{10.0, 20.0, 200.0}));
    QCOMPARE(canvas.time(), 3.0);
    QCOMPARE(canvas.labSampleCount(), 2);
    const QString recalibrated = canvas.selectedSampleText();
    QVERIFY2(recalibrated.contains(QStringLiteral("200.000 m")), qPrintable(recalibrated));

    QCOMPARE(canvas.time(), 3.0);
    QVERIFY(canvas.selectSample(0, 1));
    const QString latest = canvas.selectedSampleText();
    QVERIFY2(latest.contains(QStringLiteral("212.500 m")), qPrintable(latest));
}

void OrbitTraceTests::largeLabSampleHistory()
{
    constexpr int count = 100000;
    TrajectoryCanvas canvas;
    canvas.setControlsVisible(false);
    canvas.resize(640, 440);
    const QImage empty = canvas.grab().toImage();
    QVERIFY(!empty.isNull());
    for (int i = 0; i < count; ++i) {
        QVERIFY(canvas.appendLabSample({i * 0.125,
            QVector3D(float(i) / 1000.0f, float(i % 101), float(i % 271))}));
    }
    QCOMPARE(canvas.labSampleCount(), count);
    QCOMPARE(canvas.time(), (count - 1) * 0.125);

    const QImage latest = canvas.grab().toImage();
    QVERIFY(!latest.isNull() && latest != empty);
    QVERIFY(canvas.selectSample(0, 0));
    const QString first = canvas.selectedSampleText();
    QVERIFY(canvas.selectSample(0, count - 1));
    QVERIFY(canvas.selectedSampleText() != first);
    QCOMPARE(canvas.time(), (count - 1) * 0.125);
}

void OrbitTraceTests::defaultDemoStartsSecondParabolaAfterDelay()
{
    TrajectoryCanvas canvas;
    ParabolaDemo demo;
    QVERIFY(!demo.submit(canvas, 0.0));
    QCOMPARE(canvas.labSampleCount(), 1);
    QVERIFY(canvas.selectSample(0, 0));
    const QString origin = canvas.selectedSampleText();
    QVERIFY(origin.endsWith(QStringLiteral("\nZ 0")));
    QVERIFY(!demo.submit(canvas, 1.99));
    QVERIFY(!canvas.selectSample(1, 0));
    QVERIFY(!demo.submit(canvas, 2.0));
    QCOMPARE(canvas.selectedSampleText(), origin);
    QVERIFY(canvas.selectSample(1, 0));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 2.000 s")));
    QVERIFY(canvas.selectedSampleText().endsWith(QStringLiteral("\nZ 0")));
    QVERIFY(!demo.submit(canvas, 4.0));
    QVERIFY(canvas.selectSample(0, 3));
    QVERIFY(canvas.selectedSampleText().endsWith(QStringLiteral("\nZ 19")));
    QVERIFY(!demo.submit(canvas, 6.0));
    QVERIFY(canvas.selectSample(1, 2));
    QVERIFY(canvas.selectedSampleText().endsWith(QStringLiteral("\nZ 14")));
    QVERIFY(demo.submit(canvas, 10.1));
    QVERIFY(canvas.selectSample(0, 5));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 8.000 s")));
    QVERIFY(canvas.selectedSampleText().endsWith(QStringLiteral("\nZ 0")));
    QVERIFY(canvas.selectSample(1, 3));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 10.000 s")));
    QVERIFY(canvas.selectedSampleText().endsWith(QStringLiteral("\nZ 0")));
    const int finalCount = canvas.labSampleCount();
    QVERIFY(demo.submit(canvas, 13.0));
    QCOMPARE(canvas.labSampleCount(), finalCount);
    QCOMPARE(canvas.time(), 10.0);
}

void OrbitTraceTests::independentTrackTimestamps()
{
    TrajectoryCanvas canvas;
    QVERIFY(canvas.appendLabSample({4.0, QVector3D()}));
    QVERIFY(canvas.appendTrackSample(1, {2.0, QVector3D(1, 3, 1)}));
    QCOMPARE(canvas.time(), 4.0);
    QVERIFY(!canvas.appendTrackSample(1, {2.0, QVector3D()}));
    QVERIFY(!canvas.appendTrackSample(-1, {6.0, QVector3D()}));
    QVERIFY(canvas.appendTrackSample(1, {4.0, QVector3D(2, 2, 2)}));
    QVERIFY(canvas.appendTrackSample(1, {5.0, QVector3D(3, 3, 2)}));
    QCOMPARE(canvas.time(), 5.0);
    QCOMPARE(canvas.labSampleCount(), 4);
    canvas.clearSamples();
    QVERIFY(!canvas.selectSample(1, 0));
    QCOMPARE(canvas.time(), 0.0);
    QVERIFY(canvas.appendTrackSample(1, {0.0, QVector3D()}));
}

void OrbitTraceTests::legendRefitsVisibleTracks()
{
    TrajectoryCanvas canvas, onlyA, both;
    const GeographicFrame reference{10.0, 20.0, 100.0};
    const MotionSample startA{0.0, QVector3D(0, 0, 2)};
    const MotionSample endA{3.0, QVector3D(10, 8, 12)};
    const MotionSample startB{2.0, QVector3D(1200, -600, 650)};
    const MotionSample endB{4.0, QVector3D(1800, -900, 1100)};
    const MotionSample laterB{8.0, QVector3D(2400, -1600, 1400)};
    for (auto* graph : {&canvas, &onlyA, &both}) {
        graph->resize(720, 480);
        graph->show();
        QVERIFY(graph->setLabReference(reference));
        QVERIFY(graph->appendTrackSample(0, startA));
        QVERIFY(graph->appendTrackSample(0, endA));
        if (graph != &onlyA) {
            QVERIFY(graph->appendTrackSample(1, startB));
            QVERIFY(graph->appendTrackSample(1, endB));
        }
    }
    QApplication::processEvents();
    auto* legend = canvas.findChild<QToolBar*>(QStringLiteral("trackLegend"));
    QVERIFY(legend);
    auto* actionB = canvas.findChild<QAction*>(QStringLiteral("trackLegend1"));
    QVERIFY(actionB && actionB->isChecked());
    auto* buttonB = legend->widgetForAction(actionB);
    QVERIFY(buttonB && buttonB->isVisible());
    const QRect scene(0, 0, 720, 400);  // Includes axis ticks, both traces and the sample card.
    const auto frame = [&scene](TrajectoryCanvas& graph) { return graph.grab(scene).toImage(); };
    const auto frameA = frame(onlyA);
    QVERIFY(frame(canvas) != frameA);

    QVERIFY(canvas.selectSample(1, 0));
    QTest::mouseClick(buttonB, Qt::LeftButton);
    QVERIFY(!canvas.isTrackVisible(1) && !actionB->isChecked());
    QVERIFY(canvas.selectedSampleText().isEmpty());
    QVERIFY(!canvas.selectSample(1, 0));
    QCOMPARE(frame(canvas), frameA);
    QVERIFY(canvas.appendTrackSample(1, laterB));
    QCOMPARE(frame(canvas), frameA);
    QCOMPARE(canvas.time(), laterB.time);
    QVERIFY(both.appendTrackSample(1, laterB));

    QVERIFY(canvas.setTrackVisible(0, false));
    QVERIFY(buttonB->isVisible());
    QVERIFY(!canvas.selectSampleAt(canvas.rect().center()));
    QVERIFY(frame(canvas) != frameA);
    QTest::mouseClick(buttonB, Qt::LeftButton);
    QVERIFY(canvas.isTrackVisible(1) && actionB->isChecked());
    QVERIFY(canvas.selectSample(1, 2));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 8.000 s")));
    QVERIFY(!canvas.selectSampleAt(QPointF(-1, -1)));
    QVERIFY(canvas.setTrackVisible(0, true));
    QCOMPARE(frame(canvas), frame(both));
    QVERIFY(!canvas.setTrackVisible(9, false));

    canvas.clearSamples();
    QVERIFY(legend->actions().isEmpty());
    QVERIFY(canvas.appendTrackSample(1, startB));
    QVERIFY(canvas.isTrackVisible(1));
    QCOMPARE(legend->actions().size(), 1);
}

void OrbitTraceTests::screenDensityAndExactPicking()
{
    TrajectoryCanvas canvas;
    canvas.resize(800, 500);
    canvas.setControlsVisible(false);
    canvas.setView(ViewMode::XY);
    for (int i = 0; i <= 10000; ++i)
        QVERIFY(canvas.appendLabSample({double(i), QVector3D(float(i), 0, 0)}));
    const int overview = canvas.displayVertexCount(0);
    QVERIFY(overview >= 85 && overview <= 93);
    // The middle raw point is inside a filtered interval, not a displayed vertex.
    QVERIFY(canvas.selectSampleAt(QPointF(400, 235)));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 5000.000 s")));
    QWheelEvent zoom(QPointF(400, 235), QPointF(400, 235), {}, QPoint(0, 600),
                     Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&canvas, &zoom);
    const int enlarged = canvas.displayVertexCount(0);
    QVERIFY(enlarged > overview * 1.8);
    QVERIFY(canvas.setSampleSpacing(0));
    QCOMPARE(canvas.displayVertexCount(0), 10001);
    QVERIFY(!canvas.setSampleSpacing(-1));
    QVERIFY(canvas.setSampleSpacing(3));
    QCOMPARE(canvas.displayVertexCount(0), enlarged);
    QCOMPARE(canvas.labSampleCount(), 10001);
    canvas.clearSamples();
    canvas.fitVisibleTracks();
    QVERIFY(canvas.appendLabSample({0, QVector3D(0, 0, 0)}));
    QVERIFY(canvas.appendLabSample({1, QVector3D(1000, 0, 0)}));
    canvas.setRangeLocked(true);
    canvas.removeTrack(0);
    for (int i = 0; i < 10; ++i)
        QVERIFY(canvas.appendLabSample({double(i), QVector3D(float(i) * 0.2f, 0, 0)}));
    QCOMPARE(canvas.displayVertexCount(0), 2);
    QVERIFY(canvas.appendLabSample({10, QVector3D(2, 100, 0)}));
    QVERIFY(canvas.appendLabSample({11, QVector3D(2, 0, 0)}));
    QVERIFY(canvas.displayVertexCount(0) >= 3);
}

void OrbitTraceTests::trackLifecycleAndHistory()
{
    TrajectoryCanvas canvas;
    QVERIFY(canvas.setTrackStyle(42, QStringLiteral("Sensor East"), QColor(220, 100, 90)));
    QVERIFY(!canvas.findChild<QAction*>(QStringLiteral("trackLegend42")));
    QVERIFY(canvas.setHistoryDuration(0.25));
    for (int i = 0; i <= 130; ++i)
        QVERIFY(canvas.appendTrackSample(42, {i * 0.125, QVector3D(float(i), 0, 1)}));
    QCOMPARE(canvas.labSampleCount(), 3);
    QVERIFY(canvas.selectSample(42, 1));
    const QString retained = canvas.selectedSampleText();
    QVERIFY(retained.contains(QStringLiteral("Sensor East")));
    QVERIFY(retained.contains(QStringLiteral("16.125 s")));
    QVERIFY(canvas.appendTrackSample(42, {16.375, QVector3D(131, 0, 1)}));
    QCOMPARE(canvas.selectedSampleText(), retained);
    QVERIFY(canvas.appendTrackSample(42, {16.5, QVector3D(132, 0, 1)}));
    QVERIFY(canvas.selectedSampleText().isEmpty());
    QVERIFY(canvas.setTrackVisible(42, false));
    QVERIFY(canvas.appendTrackSample(42, {20, QVector3D(160, 0, 1)}));
    QCOMPARE(canvas.labSampleCount(), 1);
    QVERIFY(canvas.setTrackVisible(42, true));
    QVERIFY(canvas.selectSample(42, 0));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 20.000 s")));
    QVERIFY(canvas.finishTrack(42));
    QVERIFY(!canvas.appendTrackSample(42, {21, QVector3D()}));
    auto* action = canvas.findChild<QAction*>(QStringLiteral("trackLegend42"));
    QVERIFY(action && action->text().contains(QStringLiteral("Sensor East")));
    QVERIFY(canvas.setTrackStyle(42, QStringLiteral("East final"), Qt::cyan));
    QVERIFY(action->text().contains(QStringLiteral("East final")));
    QVERIFY(canvas.appendLabSample({3, QVector3D()}));
    QVERIFY(canvas.removeTrack(42));
    QVERIFY(!canvas.findChild<QAction*>(QStringLiteral("trackLegend42")));
    QVERIFY(canvas.selectedSampleText().isEmpty());
    QCOMPARE(canvas.time(), 3.0);
    QVERIFY(canvas.appendTrackSample(42, {0, QVector3D()}));
    QVERIFY(!canvas.setHistoryDuration(-1.0));
}

void OrbitTraceTests::idleMarksLastPointAndRecovers()
{
    TrajectoryCanvas canvas;
    canvas.resize(800, 500);
    canvas.setControlsVisible(false);
    canvas.setView(ViewMode::XY);
    QVERIFY(canvas.appendLabSample({1000, QVector3D()}));
    QVERIFY(canvas.appendLabSample({2000, QVector3D(10, 0, 0)}));
    QVERIFY(canvas.appendTrackSample(1, {0, QVector3D()}));
    auto* a = canvas.findChild<QAction*>(QStringLiteral("trackLegend0"));
    auto* b = canvas.findChild<QAction*>(QStringLiteral("trackLegend1"));
    QVERIFY(a && b);
    const QString liveA = a->text(), liveB = b->text();
    const QRect endpoint(525, 225, 80, 21);
    const auto livePoint = canvas.grab(endpoint).toImage();
    QTest::qWait(1000);
    QVERIFY(!canvas.appendLabSample({2000, QVector3D()}));
    QVERIFY(canvas.appendTrackSample(1, {1, QVector3D()}));
    QCOMPARE(a->text(), liveA);
    QTRY_VERIFY_WITH_TIMEOUT(a->text().contains(QStringLiteral("\u5df2\u7ed3\u675f")), 1600);
    QCOMPARE(b->text(), liveB);
    QCOMPARE(canvas.time(), 2000.0);
    QCOMPARE(canvas.labSampleCount(), 4);
    QVERIFY(canvas.grab(endpoint).toImage() != livePoint);
    QVERIFY(canvas.appendLabSample({2001, QVector3D(10, 0, 0)}));
    QCOMPARE(a->text(), liveA);
    QVERIFY(canvas.setTrackVisible(1, false));
    QTRY_VERIFY_WITH_TIMEOUT(b->text().contains(QStringLiteral("\u5df2\u7ed3\u675f")), 1600);
    QVERIFY(canvas.setTrackVisible(1, true));
    QCOMPARE(a->text(), liveA);
    QVERIFY(canvas.finishTrack(1));
    QVERIFY(!canvas.appendTrackSample(1, {2, QVector3D()}));
    QVERIFY(canvas.removeTrack(1));
    canvas.clearSamples();
    QVERIFY(canvas.appendLabSample({0, QVector3D()}));
    QCOMPARE(canvas.findChild<QAction*>(QStringLiteral("trackLegend0"))->text(), liveA);
}

void OrbitTraceTests::speedReadoutsAndColoring()
{
    TrajectoryCanvas canvas;
    canvas.resize(800, 500);
    canvas.setControlsVisible(false);
    QVERIFY(canvas.appendLabSample({10, QVector3D()}));
    QVERIFY(canvas.selectSample(0, 0));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral("\u901f\u5ea6 \u2014")));
    QVERIFY(canvas.appendLabSample({12, QVector3D(3, 4, 12)}));
    QVERIFY(canvas.appendLabSample({13.5, QVector3D(3, 4, 12)}));
    QVERIFY(canvas.setSampleSpacing(1000));
    QCOMPARE(canvas.displayVertexCount(0), 2);
    QVERIFY(canvas.selectSample(0, 1));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral("\u901f\u5ea6 6.50 m/s")));
    QVERIFY(canvas.setHistoryDuration(2.0));
    QVERIFY(canvas.selectSample(0, 0));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral("\u901f\u5ea6 6.50 m/s")));
    QVERIFY(canvas.selectSample(0, 1));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral("\u901f\u5ea6 0.00 m/s")));

    canvas.clearSamples();
    QVERIFY(canvas.setHistoryDuration(0));
    QVERIFY(canvas.setSampleSpacing(3));
    canvas.setView(ViewMode::XY);
    QVERIFY(canvas.appendLabSample({0, QVector3D(0, 0, 0)}));
    QVERIFY(canvas.appendLabSample({10, QVector3D(10, 0, 0)}));
    QVERIFY(canvas.appendLabSample({11, QVector3D(20, 0, 0)}));
    auto* bySpeed = canvas.findChild<QAction*>(QStringLiteral("canvasSpeedColor"));
    QVERIFY(bySpeed && bySpeed->isChecked());
    const QRect slow(325, 231, 12, 8), fast(460, 231, 12, 8);
    // Look for the line color itself, independently of the readout and gradient.
    const auto hasColor = [&canvas](const QRect& rect, const QColor& expected) {
        const auto img = canvas.grab(rect).toImage();
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (img.pixelColor(x, y) == expected)
                    return true;
        return false;
    };
    QVERIFY(hasColor(slow, QColor(93, 165, 240)));
    QVERIFY(hasColor(fast, QColor(255, 140, 65)));
    bySpeed->trigger();
    QVERIFY(hasColor(slow, QColor(103, 224, 224)));
    QVERIFY(hasColor(fast, QColor(103, 224, 224)));
    canvas.setSpeedColoring(true);
    QVERIFY(bySpeed->isChecked());
    QVERIFY(hasColor(fast, QColor(255, 140, 65)));
}

void OrbitTraceTests::rangeLockAndPan()
{
    TrajectoryCanvas canvas;
    canvas.resize(800, 500);
    canvas.setControlsVisible(false);
    canvas.setView(ViewMode::XY);
    QVERIFY(canvas.appendLabSample({0, QVector3D(-5, 0, 0)}));
    QVERIFY(canvas.appendLabSample({1, QVector3D(5, 0, 0)}));
    auto* lock = canvas.findChild<QAction*>(QStringLiteral("rangeLock"));
    auto* fit = canvas.findChild<QToolButton*>(QStringLiteral("fitVisible"));
    QVERIFY(lock && fit);
    lock->trigger();
    QVERIFY(canvas.isRangeLocked());
    QVERIFY(canvas.appendTrackSample(1, {2, QVector3D(1000, 0, 0)}));
    const QPoint end(535, 235);
    QVERIFY(canvas.selectSampleAt(end));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 1.000 s")));
    const QPoint delta(56, 33);
    QTest::mousePress(&canvas, Qt::RightButton, Qt::NoModifier, end);
    QMouseEvent move(QEvent::MouseMove, end + delta, Qt::NoButton, Qt::RightButton, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &move);
    QTest::mouseRelease(&canvas, Qt::RightButton, Qt::NoModifier, end + delta);
    QVERIFY(canvas.selectSampleAt(end + delta));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 1.000 s")));
    QVERIFY(!canvas.selectSampleAt(end));
    fit->click();
    QVERIFY(!canvas.isRangeLocked());
    QVERIFY(!lock->isChecked());
    QVERIFY(canvas.selectSampleAt(end));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral(" 2.000 s")));
}

void OrbitTraceTests::denseLiveFrames()
{
    TrajectoryCanvas canvas;
    canvas.resize(960, 600);
    canvas.setControlsVisible(false);
    constexpr int frames = 80, tracks = 4, perFrame = 625;
    QVector<double> times;
    QElapsedTimer timer;
    for (int frame = 0; frame < frames; ++frame) {
        timer.start();
        for (int track = 0; track < tracks; ++track) {
            for (int j = 0; j < perFrame; ++j) {
                const int i = frame * perFrame + j;
                const double t = i * 0.001;
                const QVector3D p(float(t), float(3 * track + std::sin(t)), float(5 * std::cos(t * 0.3)));
                QVERIFY(canvas.appendTrackSample(track, {t, p}));
            }
        }
        QVERIFY(!canvas.grab().isNull());
        times.append(timer.nsecsElapsed() / 1e6);
    }
    std::sort(times.begin(), times.end());
    int vertices = 0;
    for (int track = 0; track < tracks; ++track)
        vertices += canvas.displayVertexCount(track);
    QCOMPARE(canvas.labSampleCount(), frames * tracks * perFrame);
    QVERIFY(vertices < 5000);
    qInfo("960x600, %d frames, %d raw / %d drawn; append+grab median %.2f ms, p95 %.2f ms",
          frames, canvas.labSampleCount(), vertices, times[frames / 2], times[(frames * 95 + 99) / 100 - 1]);
    QVERIFY(canvas.setHistoryDuration(1.0));
    QVERIFY(canvas.labSampleCount() >= 4000 && canvas.labSampleCount() <= 4004);
    QVERIFY(!canvas.grab().isNull());
}

void OrbitTraceTests::rollingHistory()
{
    TrajectoryCanvas canvas;
    canvas.resize(960, 600);
    canvas.setControlsVisible(false);
    QVERIFY(canvas.setHistoryDuration(2.0));
    for (int second = 0; second < 128; ++second) {
        for (int j = 0; j < 1024; ++j) {
            const double t = second + j / 1024.0;
            for (int track = 0; track < 4; ++track) {
                const QVector3D p(float(t), float(track + std::sin(t)), float(std::cos(t)));
                QVERIFY(canvas.appendTrackSample(track, {t, p}));
            }
        }
        QVERIFY(!canvas.grab().isNull());
        if (second >= 2)
            QCOMPARE(canvas.labSampleCount(), 4 * 2049);
        if (second == 7 || second == 63 || second == 127) {
            qInfo("rolling: %d simulated seconds; retained %d", second + 1, canvas.labSampleCount());
#ifdef Q_OS_WIN
            PROCESS_MEMORY_COUNTERS_EX memory{};
            if (GetProcessMemoryInfo(GetCurrentProcess(),
                                     reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)))
                qInfo("process private bytes at %d simulated seconds: %.2f MiB",
                      second + 1, double(memory.PrivateUsage) / (1024.0 * 1024.0));
#endif
        }
    }
    // Compare to a fresh canvas containing exactly the final two seconds, including
    // the partially expired first block. Both fit and draw the same retained history.
    TrajectoryCanvas reference;
    reference.resize(960, 600);
    reference.setControlsVisible(false);
    for (int i = 128 * 1024 - 2049; i < 128 * 1024; ++i) {
        const double t = i / 1024.0;
        for (int track = 0; track < 4; ++track)
            QVERIFY(reference.appendTrackSample(track, {t, QVector3D(float(t), float(track + std::sin(t)), float(std::cos(t)))}));
    }
    QCOMPARE(canvas.grab().toImage(), reference.grab().toImage());
}

void OrbitTraceTests::trimAcrossHistoryBlocks()
{
    TrajectoryCanvas canvas;
    for (int i = 0; i < 512; ++i)
        QVERIFY(canvas.appendLabSample({double(i), QVector3D(float(i), 0, 0)}));

    QVERIFY(canvas.setHistoryDuration(500)); // partially consume the first block
    QVERIFY(canvas.selectSample(0, 400 - 11));
    const auto selected = canvas.selectedSampleText();
    QVERIFY(selected.contains(QStringLiteral("400.000 s")));
    QVERIFY(canvas.setHistoryDuration(128)); // keep timestamps [383, 511]
    QCOMPARE(canvas.labSampleCount(), 129);
    QCOMPARE(canvas.selectedSampleText(), selected);
    QVERIFY(canvas.selectSample(0, 0));
    QVERIFY(canvas.selectedSampleText().contains(QStringLiteral("383.000 s")));
    QVERIFY(canvas.appendLabSample({512, QVector3D(512, 0, 0)}));
    QVERIFY(canvas.selectedSampleText().isEmpty());
    QCOMPARE(canvas.labSampleCount(), 129);
}

QTEST_MAIN(OrbitTraceTests)

#include "OrbitTraceTests.moc"
