#include <vizkit/fluent/FluentComboBox.h>
#include <vizkit/fluent/FluentPlaybackClock.h>
#include <vizkit/fluent/FluentTimeline.h>

#include "OffscreenPlatform.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTest>
#include <QThread>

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
    void loopSettingsBetweenTicks_data();
    void loopSettingsBetweenTicks();
    void finishAtEnd();
    void timelineRoundTrip();
    void nestedBindingUpdates();
    void bindingInterruptedByFormatter();
    void bindingRequiresGuiThread();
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
    connect(&clock, &FluentPlaybackClock::currentTimeChanged, this, [&] { ++samples; });
    elapsed.start();
    const qint64 beforePlay = elapsed.nsecsElapsed();
    clock.play();
    const qint64 afterPlay = elapsed.nsecsElapsed();
    while (elapsed.elapsed() < 1000) {
        // Delay delivery long enough to miss timer intervals.
        const qint64 deadline = elapsed.nsecsElapsed() + 31000000;
        while (elapsed.nsecsElapsed() < deadline) {
        }
        QApplication::processEvents();
    }
    const qint64 beforePause = elapsed.nsecsElapsed();
    clock.pause();
    const qint64 afterPause = elapsed.nsecsElapsed();
    const double minPosition = (beforePause - afterPlay) / 1000000.0 * speed;
    const double maxPosition = (afterPause - beforePlay) / 1000000.0 * speed;
    const double position = clock.currentTime();
    const double drift = qMax(0.0, qMax(minPosition - position, position - maxPosition));
    qInfo("%.0fx: %d samples, position %.0f ms, reference [%.3f, %.3f] ms, "
          "%.3f ms outside the interval (playback time)",
          speed, samples, position, minPosition, maxPosition, drift);
    QVERIFY(samples > 1);
    QVERIFY(drift < 30 * speed);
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

void FluentPlaybackClockTests::loopSettingsBetweenTicks_data()
{
    QTest::addColumn<bool>("disable");
    QTest::newRow("disable loop") << true;
    QTest::newRow("extend loop") << false;
}

void FluentPlaybackClockTests::loopSettingsBetweenTicks()
{
    QFETCH(bool, disable);
    ManualClock clock;
    clock.setLoopRange(0, 100);
    clock.setLoopEnabled(true);
    clock.play();
    clock.ns = 125500000;
    if (disable)
        clock.setLoopEnabled(false);
    else
        clock.setLoopRange(0, 200);
    QCOMPARE(clock.currentTime(), qint64(25));
    clock.ns += 20500000;
    clock.pause();
    QCOMPARE(clock.currentTime(), qint64(46));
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

void FluentPlaybackClockTests::nestedBindingUpdates()
{
    ManualClock clock;
    FluentTimeline timeline;
    clock.setSpeed(2.5);
    connect(&clock, &FluentPlaybackClock::currentTimeChanged, &clock, [&clock](qint64 time) {
        if (time == 100)
            clock.setCurrentTime(200);
    });
    connect(&clock, &FluentPlaybackClock::speedChanged, &clock, [&clock](double speed) {
        if (speed == 4)
            clock.setSpeed(2.75);
    });
    connect(&clock, &FluentPlaybackClock::playingChanged, &clock, [&clock](bool playing) {
        if (playing)
            clock.pause();
    });
    clock.bindTimeline(&timeline);
    auto* selector = timeline.findChild<FluentComboBox*>();
    QVERIFY(selector);
    QCOMPARE(selector->model()->rowCount(), FluentTimeline::supportedSpeeds().size() + 1);
    QCOMPARE(selector->currentText(), QStringLiteral("2.5x"));
    QCOMPARE(timeline.speed(), clock.speed());
    clock.setSpeed(4);
    QCOMPARE(clock.speed(), 2.75);
    QCOMPARE(timeline.speed(), clock.speed());
    QCOMPARE(selector->currentText(), QStringLiteral("2.75x"));

    clock.setCurrentTime(100);
    QCOMPARE(clock.currentTime(), qint64(200));
    QCOMPARE(timeline.currentTime(), clock.currentTime());
    clock.play();
    QVERIFY(!clock.isPlaying());
    QVERIFY(!timeline.isPlaying());
}

void FluentPlaybackClockTests::bindingInterruptedByFormatter()
{
    FluentTimeline timeline;
    QPointer<FluentPlaybackClock> clock = new ManualClock;
    clock->setCurrentTime(125);
    clock->setSpeed(2);
    timeline.setTimeFormatter([&clock](qint64 time) {
        if (time == 125)
            delete clock.data();
        return QString::number(time);
    });
    clock->bindTimeline(&timeline);
    QVERIFY(clock.isNull());
    QCOMPARE(timeline.currentTime(), qint64(125));
    QCOMPARE(timeline.speed(), 1.0);
}

void FluentPlaybackClockTests::bindingRequiresGuiThread()
{
    ManualClock clock;
    FluentTimeline timeline;
    QThread worker;
    auto* guiThread = QThread::currentThread();
    clock.bindTimeline(&timeline);
    clock.play();
    QVERIFY(timeline.isPlaying());
    clock.moveToThread(&worker);
    const bool detached = !timeline.isPlaying();

    QTest::ignoreMessage(QtWarningMsg,
        "FluentPlaybackClock::bindTimeline requires the clock and timeline on the GUI thread");
    connect(&worker, &QThread::started, &clock, [&] {
        clock.bindTimeline(&timeline);
        clock.setCurrentTime(125);
        clock.pause();
        clock.moveToThread(guiThread);
        worker.quit();
    });
    worker.start();
    QVERIFY(worker.wait());
    QVERIFY(detached);
    QCOMPARE(clock.currentTime(), qint64(125));
    QCOMPARE(timeline.currentTime(), qint64(0));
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
    QVERIFY(!survivingTimeline.isPlaying());
    QTest::keyClick(&survivingTimeline, Qt::Key_End);
    QCOMPARE(survivingTimeline.currentTime(), qint64(0));

    clock.bindTimeline(&survivingTimeline);
    QVERIFY(survivingTimeline.isPlaying());
    FluentTimeline replacement;
    clock.bindTimeline(&replacement);
    QVERIFY(!survivingTimeline.isPlaying());
    QVERIFY(replacement.isPlaying());
    clock.bindTimeline(nullptr);
    QVERIFY(!replacement.isPlaying());
    QTest::keyClick(&replacement, Qt::Key_End);
    QCOMPARE(clock.currentTime(), qint64(30));

    auto* owningTimeline = new FluentTimeline;
    auto* childClock = new FluentPlaybackClock(owningTimeline);
    childClock->bindTimeline(owningTimeline);
    childClock->play();
    QVERIFY(owningTimeline->isPlaying());
    delete owningTimeline;
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication app(argc, argv);
    FluentPlaybackClockTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentPlaybackClockTests.moc"
