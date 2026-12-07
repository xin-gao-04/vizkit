#pragma once

#include <QColor>
#include <QHash>
#include <QVector>
#include <QWidget>
#include <functional>

namespace vizkit { namespace fluent {

class FluentButton;
class FluentComboBox;
class FluentControl;
class FluentLabel;
class FluentToolTip;
class FluentToggleButton;

class FluentTimeline : public QWidget
{
    Q_OBJECT

public:
    // All times and durations are non-negative milliseconds.
    struct Range {
        qint64 first = 0;
        qint64 last = 0;
    };

    struct Marker {
        QString id;
        qint64 time = 0;
        QString label;
        QColor color;
        qint64 duration = 0;
    };

    using TimeFormatter = std::function<QString(qint64)>;

    explicit FluentTimeline(QWidget* parent = nullptr);
    Range range() const { return range_; }
    Range visibleRange() const { return visible_; }
    Range loopRange() const { return loopRange_; }
    qint64 currentTime() const { return currentTime_; }
    bool isPlaying() const { return playing_; }
    bool isLoopEnabled() const;
    double speed() const;
    // The built-in presets. setSpeed() also accepts finite positive values
    // outside this list and displays the custom value in the selector.
    static QVector<double> supportedSpeeds();

    // State setters do not emit transport requests. A host owns the clock and
    // publishes playback position through setCurrentTime().
    void setRange(qint64 first, qint64 last);
    void setCurrentTime(qint64 time);
    void setPlaying(bool playing);
    void setSpeed(double speed);
    void setLoopEnabled(bool enabled);
    void setLoopRange(qint64 first, qint64 last);
    void setTimeFormatter(TimeFormatter formatter);
    QString formatTime(qint64 time) const;

    void setVisibleRange(qint64 first, qint64 last);
    // Factors greater than one zoom in around the given widget x coordinate.
    void zoomAt(qreal factor, qreal x);
    QRectF trackRect() const;
    qreal positionForTime(qint64 time) const;
    qint64 timeAtPosition(qreal x) const;

    // Adding an existing ID replaces its marker. An empty ID is ignored.
    void addMarker(const Marker& marker);
    bool removeMarker(const QString& id);
    void clearMarkers();
    // Widget-local coordinates. An empty result means no hit.
    QString markerAt(const QPointF& position) const;

signals:
    void playRequested();
    void pauseRequested();
    void speedChanged(double speed);
    void seekRequested(qint64 time);
    void stepRequested(int direction);
    // Also closes an interrupted scrub at its last requested time.
    void scrubFinished(qint64 time);
    void markerClicked(const QString& id);
    void loopEnabledChanged(bool enabled);
    void loopRangeChanged(qint64 first, qint64 last);
    void visibleRangeChanged(qint64 first, qint64 last);

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    enum class Drag { None, Scrub, Marker, LoopIn, LoopOut, Pan };
    struct Duration {
        int markerIndex;
        qint64 end;
    };

    void updateTimeLabels();
    void togglePlayback();
    QRectF loopHandle(qint64 time, bool out) const;
    void rebuildMarkerIndex() const;
    const Marker* markerAtPoint(const QPointF& position) const;
    void moveDrag(const QPointF& position);
    void panFrom(qint64 start, qreal pixels);

    FluentControl* control_;
    QWidget* trackArea_;
    FluentButton* play_;
    FluentComboBox* speeds_;
    FluentToggleButton* loop_;
    FluentLabel* timeLabel_;
    FluentLabel* rangeLabel_;
    FluentToolTip* tooltip_;
    Range range_{0, 60000};
    Range visible_ = range_;
    Range loopRange_ = range_;
    qint64 currentTime_ = 0;
    double customSpeed_ = 0;
    bool playing_ = false;
    TimeFormatter formatter_;
    Drag drag_ = Drag::None;
    Qt::MouseButton dragButton_ = Qt::NoButton;
    QPointF pressPosition_;
    qint64 pressTime_ = 0;
    qint64 lastScrubTime_ = 0;
    QString pressedMarker_;
    QString tooltipMarker_;
    QHash<QString, Marker> markers_;
    mutable bool markersDirty_ = false;
    mutable QVector<Marker> sortedMarkers_;
    mutable QVector<Duration> durations_;
};

}} // namespace vizkit::fluent
