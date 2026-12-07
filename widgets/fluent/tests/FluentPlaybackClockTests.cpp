#include <vizkit/fluent/FluentPlaybackClock.h>
#include <vizkit/fluent/FluentTimeline.h>

#include "OffscreenPlatform.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTest>
#include <cmath>

using namespace vizkit::fluent;

namespace {

class ManualClock : public FluentPlaybackClock
{
public:
    ManualClock() { setTickInterval(1); }
    qint64 ns = 0;

protected:
    qint64 nowNs() const override { return ns; }
};

} // namespace

class FluentPlaybackClockTests : public QObject
{
    Q_OBJECT

private slots:
    void drift_data();
    void drift();
    void speedChangeAndPause();
    void seekAndStep();
    void loopOvershoot();
    void finishAtEnd();
    void timelineRoundTrip();
    void bindingLifetime();
};

void FluentPlaybackClockTests::drift_data()
{
    QTest::addColumn<double>("speed");
    QTest::newRow("1x") << 1.0;
    QTest::newRow("4x") << 4.0;
}

void FluentPlaybackClockTests::drift()
{
    QFETCH(double, speed);
    FluentPlaybackClock clock;
    clock.setSpeed(speed);
    QElapsedTimer elapsed;
    int samples = 0;
    double maxErrorMs = 0;
    connect(&clock, &FluentPlaybackClock::currentTimeChanged, this, [&](qint64 time) {
        const double elapsedMs = elapsed.nsecsElapsed() / 1000000.0;
        maxErrorMs = qMax(maxErrorMs, std::abs(time - elapsedMs * speed));
        ++samples;
    });
    elapsed.start();
    clock.play();
    while (elapsed.elapsed() < 1000) {
        // Delay delivery long enough to miss timer intervals.
        const qint64 deadline = elapsed.nsecsElapsed() + 31000000;
        while (elapsed.nsecsElapsed() < deadline) {
        }
        QApplication::processEvents();
    }
    clock.pause();
    qInfo("%.0fx over %lld ms: %d samples, max drift %.2f ms of playback time",
          speed, static_cast<long long>(elapsed.elapsed()), samples, maxErrorMs);
    QVERIFY(samples > 1);
    QVERIFY(maxErrorMs < 30);
}

void FluentPlaybackClockTests::speedChangeAndPause()
{
    ManualClock clock;
    QSignalSpy speed(&clock, &FluentPlaybackClock::speedChanged);
    QSignalSpy playing(&clock, &FluentPlaybackClock::playingChanged);
    clock.togglePlay();
    clock.ns = 125500000;
    QTRY_COMPARE(clock.currentTime(), qint64(125));
    clock.setSpeed(2.5);
    QCOMPARE(clock.currentTime(), qint64(125));
    QCOMPARE(clock.speed(), 2.5);
    QCOMPARE(speed.count(), 1);
    clock.ns += 3000000;
    clock.pause();
    QCOMPARE(clock.currentTime(), qint64(133));
    clock.ns += 500000000;
    QTest::qWait(10);
    QCOMPARE(clock.currentTime(), qint64(133));
    clock.play();
    clock.ns += 4000000;
    clock.togglePlay();
    QCOMPARE(clock.currentTime(), qint64(143));
    QCOMPARE(playing.count(), 4);
}

void FluentPlaybackClockTests::seekAndStep()
{
    ManualClock clock;
    clock.setRange(100, 1000);
    QCOMPARE(clock.currentTime(), qint64(100));
    clock.play();
    clock.ns = 200000000;
    clock.setCurrentTime(400);
    QCOMPARE(clock.currentTime(), qint64(400));
    clock.ns += 50000000;
    clock.pause();
    QCOMPARE(clock.currentTime(), qint64(450));
    clock.step(-1, 100);
    QCOMPARE(clock.currentTime(), qint64(350));
    clock.step(1, 1000);
    QCOMPARE(clock.currentTime(), qint64(1000));
    clock.setCurrentTime(-1);
    QCOMPARE(clock.currentTime(), qint64(100));
}

void FluentPlaybackClockTests::loopOvershoot()
{
    ManualClock clock;
    clock.setLoopRange(200, 300);
    clock.setLoopEnabled(true);
    clock.setCurrentTime(290);
    QSignalSpy looped(&clock, &FluentPlaybackClock::looped);
    QSignalSpy finished(&clock, &FluentPlaybackClock::finished);
    clock.play();
    clock.ns = 265500000;
    QTRY_COMPARE(looped.count(), 1);
    QCOMPARE(clock.currentTime(), qint64(255));
    clock.ns += 500000;
    QTRY_COMPARE(clock.currentTime(), qint64(256));
    QVERIFY(clock.isPlaying());
    QVERIFY(finished.isEmpty());
}

void FluentPlaybackClockTests::finishAtEnd()
{
    ManualClock clock;
    clock.setRange(100, 150);
    QSignalSpy finished(&clock, &FluentPlaybackClock::finished);
    clock.play();
    clock.ns = 60000000;
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(clock.currentTime(), qint64(150));
    QVERIFY(!clock.isPlaying());
    clock.play();
    QCOMPARE(clock.currentTime(), qint64(100));
    QVERIFY(clock.isPlaying());
    QCOMPARE(finished.count(), 1);
}

void FluentPlaybackClockTests::timelineRoundTrip()
{
    ManualClock clock;
    FluentTimeline timeline;
    clock.setRange(100, 5000);
    clock.bindTimeline(&timeline);
    QSignalSpy seeks(&timeline, &FluentTimeline::seekRequested);
    QSignalSpy changes(&clock, &FluentPlaybackClock::currentTimeChanged);
    QTest::keyClick(&timeline, Qt::Key_End);
    QCOMPARE(seeks.count(), 1);
    QCOMPARE(changes.count(), 1);
    QCOMPARE(clock.currentTime(), qint64(5000));
    QCOMPARE(timeline.currentTime(), clock.currentTime());
    QTest::keyClick(&timeline, Qt::Key_Left);
    QCOMPARE(timeline.currentTime(), qint64(4000));
    QTest::keyClick(&timeline, Qt::Key_Space);
    QVERIFY(clock.isPlaying());
    QTest::keyClick(&timeline, Qt::Key_Space);
    QVERIFY(!clock.isPlaying());
    timeline.speedChanged(4);
    timeline.loopEnabledChanged(true);
    timeline.loopRangeChanged(200, 400);
    QCOMPARE(clock.speed(), 4.0);
    clock.setCurrentTime(390);
    clock.play();
    clock.ns = 5000000;
    QTRY_COMPARE(timeline.currentTime(), qint64(210));
    timeline.loopEnabledChanged(false);
    clock.setRange(200, 210);
    QTRY_VERIFY(!timeline.isPlaying());
}

void FluentPlaybackClockTests::bindingLifetime()
{
    ManualClock clock;
    auto* timeline = new FluentTimeline;
    clock.bindTimeline(timeline);
    clock.play();
    delete timeline;
    clock.ns = 30000000;
    QTRY_COMPARE(clock.currentTime(), qint64(30));

    FluentTimeline survivingTimeline;
    auto* temporaryClock = new FluentPlaybackClock;
    temporaryClock->bindTimeline(&survivingTimeline);
    temporaryClock->play();
    delete temporaryClock;
    QTest::keyClick(&survivingTimeline, Qt::Key_End);
    QCOMPARE(survivingTimeline.currentTime(), qint64(0));

    clock.bindTimeline(&survivingTimeline);
    clock.bindTimeline(nullptr);
    QTest::keyClick(&survivingTimeline, Qt::Key_End);
    QCOMPARE(clock.currentTime(), qint64(30));
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication app(argc, argv);
    FluentPlaybackClockTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentPlaybackClockTests.moc"
