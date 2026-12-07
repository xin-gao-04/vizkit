#include "GalleryPages.h"

#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentPlaybackClock.h>
#include <vizkit/fluent/FluentTheme.h>
#include <vizkit/fluent/FluentTimeline.h>

#include <QVBoxLayout>

namespace gallery {

using namespace vizkit::fluent;

void timelinePage(QVBoxLayout* page)
{
    auto* samples = samplePanel(page, QStringLiteral("十分钟的播放示例"),
        QStringLiteral("点击或拖动轨道可定位。按住 Ctrl 滚动可缩放，放大后可滚动平移，"
                       "也可按住 Shift 拖动轨道。拖动下方的两个手柄可调整循环区间。"
                       "播放位置由 FluentPlaybackClock 更新。"));
    auto* timeline = new FluentTimeline;
    timeline->setAccessibleName(QStringLiteral("播放时间轴"));
    samples->addWidget(timeline);
    auto* clock = new FluentPlaybackClock(timeline);
    clock->setRange(0, 600000);
    clock->setLoopRange(90000, 240000);
    clock->setLoopEnabled(true);
    clock->bindTimeline(timeline);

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
    QObject::connect(clock, &FluentPlaybackClock::currentTimeChanged, time, [timeline, time](qint64 ms) {
        time->setText(QStringLiteral("当前位置  %1").arg(timeline->formatTime(ms)));
    });
    clock->setCurrentTime(125000);
    const auto report = [lastSignal](const QString& signal) {
        lastSignal->setText(QStringLiteral("最近信号  %1").arg(signal));
    };
    QObject::connect(timeline, &FluentTimeline::playRequested, clock, [report] {
        report(QStringLiteral("playRequested"));
    });
    QObject::connect(timeline, &FluentTimeline::pauseRequested, clock, [report] {
        report(QStringLiteral("pauseRequested"));
    });
    QObject::connect(timeline, &FluentTimeline::seekRequested, clock, [report](qint64 ms) {
        report(QStringLiteral("seekRequested(%1 ms)").arg(ms));
    });
    QObject::connect(timeline, &FluentTimeline::stepRequested, clock, [report](int direction) {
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
