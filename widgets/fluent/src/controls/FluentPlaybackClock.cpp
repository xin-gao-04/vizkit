#include <vizkit/fluent/FluentPlaybackClock.h>
#include <vizkit/fluent/FluentTimeline.h>

#include <QTimer>
#include <cmath>
#include <utility>

namespace vizkit { namespace fluent {

FluentPlaybackClock::FluentPlaybackClock(QObject* parent)
    : QObject(parent), timer_(new QTimer(this))
{
    elapsed_.start();
    timer_->setTimerType(Qt::PreciseTimer);
    timer_->setInterval(16);
    connect(timer_, &QTimer::timeout, this, [this] { updatePosition(nowNs()); });
}

qint64 FluentPlaybackClock::nowNs() const
{
    return elapsed_.nsecsElapsed();
}

void FluentPlaybackClock::setRange(qint64 start, qint64 end)
{
    if (start > end)
        std::swap(start, end);
    start = qMax<qint64>(0, start);
    end = qMax<qint64>(0, end);
    if (start == start_ && end == end_)
        return;

    const bool fullLoop = loopIn_ == start_ && loopOut_ == end_;
    start_ = start;
    end_ = end;
    QPointer<FluentPlaybackClock> guard(this);
    if (timeline_)
        timeline_->setRange(start_, end_);
    if (!guard)
        return;
    setLoopRange(fullLoop ? start_ : loopIn_, fullLoop ? end_ : loopOut_);
    if (currentTime_ < start_ || currentTime_ > end_)
        setCurrentTime(currentTime_);
}

void FluentPlaybackClock::setCurrentTime(qint64 time)
{
    anchorTime_ = qBound(start_, time, end_);
    anchorFraction_ = 0;
    anchorNs_ = nowNs();
    publish(anchorTime_);
}

bool FluentPlaybackClock::isPlaying() const
{
    return timer_->isActive();
}

void FluentPlaybackClock::play()
{
    if (isPlaying())
        return;
    if (start_ == end_) {
        if (timeline_)
            timeline_->setPlaying(false);
        return;
    }
    if (currentTime_ == end_) {
        anchorTime_ = hasLoop() ? loopIn_ : start_;
        anchorFraction_ = 0;
    }
    anchorNs_ = nowNs();
    timer_->start();
    const QPointer<FluentPlaybackClock> guard(this);
    publish(anchorTime_);
    if (guard && isPlaying())
        emit playingChanged(true);
}

void FluentPlaybackClock::pause()
{
    if (isPlaying())
        updatePosition(nowNs(), true, true);
}

void FluentPlaybackClock::togglePlay()
{
    if (isPlaying())
        pause();
    else
        play();
}

void FluentPlaybackClock::setSpeed(double speed)
{
    if (!std::isfinite(speed) || speed <= 0 || speed == speed_)
        return;
    const QPointer<FluentPlaybackClock> guard(this);
    if (isPlaying())
        updatePosition(nowNs(), true);
    if (!guard)
        return;
    speed_ = speed;
    emit speedChanged(speed_);
}

void FluentPlaybackClock::setLoopEnabled(bool enabled)
{
    loopEnabled_ = enabled;
    if (timeline_ && timeline_->isLoopEnabled() != enabled)
        timeline_->setLoopEnabled(enabled);
}

void FluentPlaybackClock::setLoopRange(qint64 in, qint64 out)
{
    if (in > out)
        std::swap(in, out);
    loopIn_ = qBound(start_, in, end_);
    loopOut_ = qBound(start_, out, end_);
    if (timeline_)
        timeline_->setLoopRange(loopIn_, loopOut_);
}

void FluentPlaybackClock::step(int direction, qint64 stepMs)
{
    if (direction == 0 || stepMs <= 0)
        return;
    if (direction < 0)
        setCurrentTime(currentTime_ - qMin(stepMs, currentTime_ - start_));
    else
        setCurrentTime(currentTime_ + qMin(stepMs, end_ - currentTime_));
}

void FluentPlaybackClock::setTickInterval(int ms)
{
    timer_->setInterval(qMax(1, ms));
}

void FluentPlaybackClock::bindTimeline(FluentTimeline* timeline)
{
    if (timeline_ == timeline)
        return;
    for (const auto& connection : qAsConst(timelineConnections_))
        disconnect(connection);
    timelineConnections_.clear();
    timeline_ = timeline;
    if (!timeline)
        return;

    const QPointer<FluentPlaybackClock> guard(this);
    timeline->setRange(start_, end_);
    if (!guard || !timeline_ || timeline_ != timeline)
        return;
    timeline->setLoopRange(loopIn_, loopOut_);
    timeline->setLoopEnabled(loopEnabled_);
    timeline->setCurrentTime(currentTime_);
    timeline->setSpeed(speed_);
    timeline->setPlaying(isPlaying());

    timelineConnections_ = {
        connect(timeline, &FluentTimeline::playRequested, this, &FluentPlaybackClock::play),
        connect(timeline, &FluentTimeline::pauseRequested, this, &FluentPlaybackClock::pause),
        connect(timeline, &FluentTimeline::seekRequested, this, &FluentPlaybackClock::setCurrentTime),
        connect(timeline, &FluentTimeline::speedChanged, this, &FluentPlaybackClock::setSpeed),
        connect(timeline, &FluentTimeline::stepRequested, this, [this](int dir) { step(dir, 1000); }),
        connect(timeline, &FluentTimeline::loopEnabledChanged, this, &FluentPlaybackClock::setLoopEnabled),
        connect(timeline, &FluentTimeline::loopRangeChanged, this, &FluentPlaybackClock::setLoopRange),
        connect(this, &FluentPlaybackClock::currentTimeChanged, timeline, &FluentTimeline::setCurrentTime),
        connect(this, &FluentPlaybackClock::playingChanged, timeline, &FluentTimeline::setPlaying),
        connect(this, &FluentPlaybackClock::speedChanged, timeline, &FluentTimeline::setSpeed)
    };
}

void FluentPlaybackClock::updatePosition(qint64 now, bool reanchor, bool stopping)
{
    // A delayed tick samples the same anchor as an on-time tick.
    const double elapsedMs = (now - anchorNs_) / 1000000.0;
    double advance = elapsedMs * speed_ + anchorFraction_;
    qint64 base = anchorTime_;
    const bool loop = hasLoop();
    const qint64 boundary = loop ? loopOut_ : end_;
    const double distance = static_cast<double>(boundary - base);
    const bool wrapped = loop && advance >= distance;
    const bool ended = !loop && advance >= distance;
    qint64 next = end_;

    if (wrapped) {
        const qint64 loopLength = loopOut_ - loopIn_;
        const double span = static_cast<double>(loopLength);
        // Reduce before scaling when a finite multiplier overflows the product.
        if (!std::isfinite(advance))
            advance = std::fmod(elapsedMs, span / speed_) * speed_ + anchorFraction_;
        advance = std::fmod(advance, span) - static_cast<double>((boundary - base) % loopLength);
        advance = std::fmod(advance, span);
        if (advance < 0)
            advance += span;
        base = loopIn_;
    }
    if (!ended) {
        const qint64 maxAdvance = boundary - base - 1;
        const qint64 whole = advance >= static_cast<double>(maxAdvance)
            ? maxAdvance : static_cast<qint64>(advance);
        next = base + whole;
        if (reanchor || wrapped) {
            anchorNs_ = now;
            anchorTime_ = next;
            anchorFraction_ = advance - std::floor(advance);
        }
    } else {
        anchorTime_ = end_;
        anchorFraction_ = 0;
    }

    if (stopping || ended)
        timer_->stop();
    const QPointer<FluentPlaybackClock> guard(this);
    publish(next);
    if (!guard)
        return;
    if ((stopping || ended) && !isPlaying())
        emit playingChanged(false);
    if (guard && ended)
        emit finished();
    else if (guard && wrapped)
        emit looped();
}

void FluentPlaybackClock::publish(qint64 time)
{
    if (currentTime_ == time)
        return;
    currentTime_ = time;
    emit currentTimeChanged(time);
}

}} // namespace vizkit::fluent
