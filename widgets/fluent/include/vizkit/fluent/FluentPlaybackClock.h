#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QVector>

class QTimer;

namespace vizkit { namespace fluent {

class FluentTimeline;

class FluentPlaybackClock : public QObject
{
    Q_OBJECT

public:
    explicit FluentPlaybackClock(QObject* parent = nullptr);

    // Times are non-negative milliseconds. The default range is 0 to 60000.
    void setRange(qint64 start, qint64 end);
    // The most recently published position.
    qint64 currentTime() const { return currentTime_; }
    void setCurrentTime(qint64 time);
    // Starting at the end restarts at the range start or the active loop in-point.
    void play();
    void pause();
    void togglePlay();
    bool isPlaying() const;
    // Accepts any finite positive multiplier.
    void setSpeed(double speed);
    double speed() const { return speed_; }
    void setLoopEnabled(bool enabled);
    void setLoopRange(qint64 in, qint64 out);
    // The sign of direction selects a single step from the published position.
    void step(int direction, qint64 stepMs);
    void setTickInterval(int ms);

    // Replaces the binding and applies this clock's state to the timeline.
    // Timeline step requests move by 1000 ms. Pass nullptr to unbind.
    // Bind on the GUI thread with both objects on that thread. Moving the
    // clock to another thread detaches its timeline.
    void bindTimeline(FluentTimeline* timeline);

signals:
    void currentTimeChanged(qint64 time);
    void playingChanged(bool playing);
    void speedChanged(double speed);
    void finished();
    void looped();

protected:
    bool event(QEvent* event) override;
    virtual qint64 nowNs() const;

private:
    bool hasLoop() const { return loopEnabled_ && loopIn_ < loopOut_; }
    void updatePosition(qint64 now, bool reanchor = false, bool stopping = false);
    void publish(qint64 time);

    QTimer* timer_;
    QElapsedTimer elapsed_;
    qint64 start_ = 0;
    qint64 end_ = 60000;
    qint64 currentTime_ = 0;
    qint64 loopIn_ = start_;
    qint64 loopOut_ = end_;
    qint64 anchorTime_ = 0;
    qint64 anchorNs_ = 0;
    double anchorFraction_ = 0;
    double speed_ = 1;
    bool loopEnabled_ = false;
    QPointer<FluentTimeline> timeline_;
    QVector<QMetaObject::Connection> timelineConnections_;
    quint64 bindingRevision_ = 0;
    bool threadChanging_ = false;
};

}} // namespace vizkit::fluent
