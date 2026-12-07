#include "GalleryPages.h"

#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTheme.h>
#include <vizkit/fluent/FluentTimeline.h>

#include <QElapsedTimer>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

namespace gallery {
namespace {

using namespace vizkit::fluent;

class FluentPlaybackClock : public QObject
{
public:
    FluentPlaybackClock(FluentTimeline* timeline, FluentLabel* time)
        : QObject(timeline), timeline_(timeline), time_(time)
    {
        timer_.setTimerType(Qt::PreciseTimer);
        timer_.setInterval(16);
        connect(&timer_, &QTimer::timeout, this, [this] { tick(); });
        connect(timeline_, &FluentTimeline::speedChanged, this, [this](double speed) {
            if (timer_.isActive())
                tick();
            speed_ = speed;
        });
    }

    void play()
    {
        if (timeline_->currentTime() == timeline_->range().last)
            seek(timeline_->isLoopEnabled() ? timeline_->loopRange().first : timeline_->range().first);
        elapsed_.start();
        previousNs_ = 0;
        speed_ = timeline_->speed();
        timer_.start();
    }

    void pause() { timer_.stop(); }

    void seek(qint64 time)
    {
        if (timer_.isActive())
            previousNs_ = elapsed_.nsecsElapsed();
        fractionalMs_ = 0;
        publish(time);
    }

private:
    void publish(qint64 time)
    {
        timeline_->setCurrentTime(time);
        time_->setText(QStringLiteral("当前位置  %1").arg(timeline_->formatTime(timeline_->currentTime())));
    }

    void tick()
    {
        const auto elapsedNs = elapsed_.nsecsElapsed();
        const double advance = (elapsedNs - previousNs_) / 1000000.0 * speed_ + fractionalMs_;
        previousNs_ = elapsedNs;
        const auto wholeMs = static_cast<qint64>(advance);
        fractionalMs_ = advance - wholeMs;
        auto next = timeline_->currentTime() + wholeMs;
        const auto loop = timeline_->loopRange();
        if (timeline_->isLoopEnabled() && loop.first < loop.last && next >= loop.last) {
            next = loop.first + (next - loop.last) % (loop.last - loop.first);
        } else if (next >= timeline_->range().last) {
            pause();
            timeline_->setPlaying(false);
        }
        publish(next);
    }

    FluentTimeline* timeline_;
    FluentLabel* time_;
    QTimer timer_;
    QElapsedTimer elapsed_;
    qint64 previousNs_ = 0;
    double speed_ = 1;
    double fractionalMs_ = 0;
};

} // namespace

void timelinePage(QVBoxLayout* page)
{
    auto* samples = samplePanel(page, QStringLiteral("十分钟的播放示例"),
        QStringLiteral("点击或拖动轨道可定位。按住 Ctrl 滚动可缩放，放大后可滚动平移，"
                       "也可按住 Shift 拖动轨道。拖动下方的两个手柄可调整循环区间。"));
    auto* timeline = new FluentTimeline;
    timeline->setAccessibleName(QStringLiteral("播放时间轴"));
    timeline->setRange(0, 600000);
    timeline->setLoopRange(90000, 240000);
    timeline->setLoopEnabled(true);
    samples->addWidget(timeline);

    const QString names[] = {QStringLiteral("相机"), QStringLiteral("灯光"), QStringLiteral("图层")};
    const auto addMarkers = [timeline, names] {
        const auto& tokens = FluentTheme::instance().tokens();
        for (int i = 0; i < 200; ++i) {
            const int type = i % 3;
            timeline->addMarker({QString::number(i + 1), i * 3000 + (i * 197) % 1800,
                QStringLiteral("%1 · 事件 %2").arg(names[type]).arg(i + 1),
                tokens.chartColor(type + 1), i % 11 == 0 ? 4500 : 0});
        }
    };
    addMarkers();
    QObject::connect(&FluentTheme::instance(), &FluentTheme::themeChanged, timeline, addMarkers);

    auto* hint = new FluentLabel(QStringLiteral("将指针停在彩色标记上可查看事件详情，点击即可跳转。"));
    hint->setTone(FluentLabel::Tone::Secondary);
    hint->setWordWrap(true);
    samples->addWidget(hint);
    auto* time = new FluentLabel;
    auto* lastSignal = new FluentLabel(QStringLiteral("最近信号  等待操作"));
    lastSignal->setTone(FluentLabel::Tone::Secondary);
    samples->addWidget(time);
    samples->addWidget(lastSignal);
    auto* clock = new FluentPlaybackClock(timeline, time);
    clock->seek(125000);
    const auto report = [lastSignal](const QString& signal) {
        lastSignal->setText(QStringLiteral("最近信号  %1").arg(signal));
    };
    QObject::connect(timeline, &FluentTimeline::playRequested, clock, [clock, report] {
        clock->play();
        report(QStringLiteral("playRequested"));
    });
    QObject::connect(timeline, &FluentTimeline::pauseRequested, clock, [clock, report] {
        clock->pause();
        report(QStringLiteral("pauseRequested"));
    });
    QObject::connect(timeline, &FluentTimeline::seekRequested, clock, [clock, report](qint64 ms) {
        clock->seek(ms);
        report(QStringLiteral("seekRequested(%1 ms)").arg(ms));
    });
    QObject::connect(timeline, &FluentTimeline::stepRequested, clock, [timeline, clock, report](int direction) {
        clock->seek(timeline->currentTime() + direction * 1000);
        report(QStringLiteral("stepRequested(%1)").arg(direction));
    });
    QObject::connect(timeline, &FluentTimeline::scrubFinished, clock, [report](qint64 ms) {
        report(QStringLiteral("scrubFinished(%1 ms)").arg(ms));
    });
    QObject::connect(timeline, &FluentTimeline::markerClicked, clock, [report](const QString& id) {
        report(QStringLiteral("markerClicked(%1)").arg(id));
    });
    QObject::connect(timeline, &FluentTimeline::speedChanged, clock, [report](double speed) {
        report(QStringLiteral("speedChanged(%1×)").arg(speed));
    });
    QObject::connect(timeline, &FluentTimeline::loopEnabledChanged, clock, [report](bool enabled) {
        report(QStringLiteral("loopEnabledChanged(%1)").arg(enabled ? QStringLiteral("true") : QStringLiteral("false")));
    });
    QObject::connect(timeline, &FluentTimeline::loopRangeChanged, clock, [report](qint64 first, qint64 last) {
        report(QStringLiteral("loopRangeChanged(%1, %2)").arg(first).arg(last));
    });
    QObject::connect(timeline, &FluentTimeline::visibleRangeChanged, clock, [report](qint64 first, qint64 last) {
        report(QStringLiteral("visibleRangeChanged(%1, %2)").arg(first).arg(last));
    });
}

} // namespace gallery
