#include <vizkit/fluent/FluentPlaybackClock.h>
#include <vizkit/fluent/FluentTimeline.h>

#include <QEvent>
#include <QThread>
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

bool FluentPlaybackClock::event(QEvent* event)
{
    if (event->type() == QEvent::ThreadChange && timeline_) {
        const QPointer<FluentPlaybackClock> guard(this);
        threadChanging_ = true;
        bindTimeline(nullptr);
        if (!guard)
            return true;
        threadChanging_ = false;
    }
    return QObject::event(event);
}

void FluentPlaybackClock::setRange(qint64 start, qint64 end)
{
    if (start > end)
        std::swap(start, end);
    start = qMax<qint64>(0, start);
    end = qMax<qint64>(0, end);
    if (start == start_ && end == end_)
        return;

    const QPointer<FluentPlaybackClock> guard(this);
    if (isPlaying())
        updatePosition(nowNs(), true);
    if (!guard)
        return;

    const bool fullLoop = loopIn_ == start_ && loopOut_ == end_;
    start_ = start;
    end_ = end;
    loopIn_ = fullLoop ? start_ : qBound(start_, loopIn_, end_);
    loopOut_ = fullLoop ? end_ : qBound(start_, loopOut_, end_);
    if (timeline_)
        timeline_->setRange(start_, end_);
    if (!guard)
        return;
    if (timeline_)
        timeline_->setLoopRange(loopIn_, loopOut_);
    if (!guard)
        return;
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
    if (loopEnabled_ != enabled && isPlaying()) {
        const QPointer<FluentPlaybackClock> guard(this);
        updatePosition(nowNs(), true);
        if (!guard)
            return;
    }
    loopEnabled_ = enabled;
    if (timeline_ && timeline_->isLoopEnabled() != enabled)
        timeline_->setLoopEnabled(enabled);
}

void FluentPlaybackClock::setLoopRange(qint64 in, qint64 out)
{
    if (in > out)
        std::swap(in, out);
    if (isPlaying() && (loopIn_ != qBound(start_, in, end_) ||
                        loopOut_ != qBound(start_, out, end_))) {
        const QPointer<FluentPlaybackClock> guard(this);
        updatePosition(nowNs(), true);
        if (!guard)
            return;
    }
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
    if (QThread::currentThread() != thread() || (timeline && timeline->thread() != thread())) {
        qWarning("FluentPlaybackClock::bindTimeline requires the clock and timeline on the GUI thread");
        return;
    }
    if (timeline && threadChanging_)
        return;
    if (timeline_ == timeline)
        return;
    const auto revision = ++bindingRevision_;
    const QPointer<FluentPlaybackClock> guard(this);
    const QPointer<FluentTimeline> target(timeline);
    const auto previous = timeline_;
    for (const auto& connection : qAsConst(timelineConnections_))
        disconnect(connection);
    timelineConnections_.clear();
    timeline_.clear();
    if (previous)
        previous->setPlaying(false);
    if (!guard || bindingRevision_ != revision || !target || target->thread() != thread())
        return;

    timeline_ = timeline;
    const auto resetPlaying = connect(this, &QObject::destroyed, timeline, [target] {
        if (target)
            target->setPlaying(false);
    });
    timelineConnections_.append(resetPlaying);
    timelineConnections_.append(connect(timeline, &QObject::destroyed, this, [this, guard, resetPlaying] {
        // A timeline may own its clock and destroy it with its other children.
        QObject::disconnect(resetPlaying);
        if (guard) {
            timeline_.clear();
            ++bindingRevision_;
        }
    }));
    const auto bindingIsActive = [&] {
        return guard && target && bindingRevision_ == revision;
    };
    timeline->setRange(start_, end_);
    if (!bindingIsActive())
        return;
    timeline->setLoopRange(loopIn_, loopOut_);
    if (!bindingIsActive())
        return;
    timeline->setLoopEnabled(loopEnabled_);
    if (!bindingIsActive())
        return;
    timeline->setCurrentTime(currentTime_);
    if (!bindingIsActive())
        return;
    timeline->setSpeed(speed_);
    if (!bindingIsActive())
        return;
    timeline->setPlaying(isPlaying());
    if (!bindingIsActive())
        return;

    timelineConnections_ += QVector<QMetaObject::Connection>{
        connect(timeline, &FluentTimeline::playRequested, this, &FluentPlaybackClock::play),
        connect(timeline, &FluentTimeline::pauseRequested, this, &FluentPlaybackClock::pause),
        connect(timeline, &FluentTimeline::seekRequested, this, &FluentPlaybackClock::setCurrentTime),
        connect(timeline, &FluentTimeline::speedChanged, this, &FluentPlaybackClock::setSpeed),
        connect(timeline, &FluentTimeline::stepRequested, this, [this](int dir) { step(dir, 1000); }),
        connect(timeline, &FluentTimeline::loopEnabledChanged, this, &FluentPlaybackClock::setLoopEnabled),
        connect(timeline, &FluentTimeline::loopRangeChanged, this, &FluentPlaybackClock::setLoopRange),
        connect(this, &FluentPlaybackClock::currentTimeChanged, timeline,
                [this, timeline] { timeline->setCurrentTime(currentTime()); }),
        connect(this, &FluentPlaybackClock::playingChanged, timeline,
                [this, timeline] { timeline->setPlaying(isPlaying()); }),
        connect(this, &FluentPlaybackClock::speedChanged, timeline,
                [this, timeline] { timeline->setSpeed(speed()); })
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
