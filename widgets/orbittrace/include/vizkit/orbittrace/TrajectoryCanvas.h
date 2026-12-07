#pragma once

#include <vizkit/orbittrace/Motion.h>

#include <QElapsedTimer>
#include <QMap>
#include <QPixmap>
#include <QPolygonF>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include <array>
#include <deque>

class QAction;
class QMouseEvent;
class QPaintEvent;
class QPainter;
class QResizeEvent;
class QToolBar;
class QWheelEvent;

namespace vizkit { namespace orbittrace {

// Live viewport. Each trace ends at its last accepted sample.
class TrajectoryCanvas final : public QWidget
{
public:
    explicit TrajectoryCanvas(QWidget* parent = nullptr);

    // GUI-thread API. Append one finite local XYZ sample at elapsed seconds >= 0.
    bool appendLabSample(const MotionSample& sample);
    // Timestamps increase independently for each nonnegative track index.
    bool appendTrackSample(int trackIndex, const MotionSample& sample);
    bool setTrackStyle(int trackIndex, const QString& name, const QColor& color = {});
    bool finishTrack(int trackIndex);
    bool removeTrack(int trackIndex);
    bool setSampleSpacing(double pixels);
    void setSpeedColoring(bool enabled);
    bool setHistoryDuration(double seconds);
    int displayVertexCount(int trackIndex);
    // A hidden track continues to accept samples. Unknown track indices return false.
    bool setTrackVisible(int trackIndex, bool visible);
    bool isTrackVisible(int trackIndex) const;
    // Optional fixed lab station for display. Samples stay in local east, north, up metres.
    bool setLabReference(const GeographicFrame& fixedStation);
    int labSampleCount() const;
    double time() const;
    // Begin another acquisition, retaining the station, view and theme.
    void clearSamples();
    // The built-in controls are shown by default. Hosts can hide them.
    void setControlsVisible(bool visible);
    bool controlsVisible() const { return m_controlsVisible; }
    void setTheme(TrajectoryTheme theme);
    TrajectoryTheme theme() const { return m_theme; }
    void resetCamera();
    void setRangeLocked(bool locked);
    bool isRangeLocked() const { return m_rangeLocked; }
    void fitVisibleTracks();
    void setView(ViewMode mode);
    bool selectSampleAt(const QPointF& position);
    // appendLabSample uses track zero. Selecting a record only changes its readout.
    bool selectSample(int trackIndex, int sampleIndex);
    QString selectedSampleText() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    struct Point {
        double x;
        double y;
        double z;
    };

    struct Bounds {
        Point minimum{};
        Point maximum{};
        void include(const Bounds& other);
    };

    enum { sampleBlockSize = 128 };
    struct SampleBlock {
        std::array<MotionSample, sampleBlockSize> data;
        std::array<double, sampleBlockSize> speeds;
        double maxSpeed = -1.0;
        Bounds bounds;
    };
    struct SampleHistory {
        struct BlockView {
            size_t first;
            size_t end;
            const Bounds& bounds;
            double maxSpeed;
            bool includesExpiredSamples;
        };

        size_t size() const { return count; }
        bool empty() const { return count == 0; }
        const MotionSample& operator[](size_t i) const;
        const MotionSample& front() const { return (*this)[0]; }
        const MotionSample& back() const { return (*this)[count - 1]; }
        double speedAt(size_t i) const;
        size_t blockCount() const { return blocks.size(); }
        size_t blockIndex(size_t sampleIndex) const { return (firstOffset + sampleIndex) / sampleBlockSize; }
        BlockView block(size_t index) const;
        void append(const MotionSample& sample, const Bounds& bounds, double speed);
        size_t discardBefore(double cutoff);

    private:
        std::deque<SampleBlock> blocks;
        size_t firstOffset = 0;
        size_t count = 0;
    };
    enum class TrackState { Live, Idle, Finished };
    struct Track {
        SampleHistory samples;
        QString name;
        QColor color;
        TrackState state = TrackState::Live;
        qint64 lastArrivalNs = 0;
        QPolygonF path;
        QVector<double> pathSpeeds;
        size_t processed = 0;
        bool temporaryHead = false;
        quint64 projection = 0;
        QAction* legendAction = nullptr;
        bool visible = true;
    };

    void invalidateScene();
    void checkIdleTracks();
    void ensureScene();
    void createControls();
    void updateControlsTheme();
    void updateLegendAction(int trackIndex, const Track& track);
    void trimHistory(int trackIndex, Track& track);
    QString trackTitle(int trackIndex) const;
    QColor lineColor(int trackIndex) const;
    void refitVisibleTracks();
    void fitLabSamples();
    QRectF projectedBounds(const Bounds& bounds) const;
    const QPolygonF& labScreenPath(Track& track);
    void drawLabSamples(QPainter& painter, int trackIndex, Track& track);
    int sceneHeight() const;
    void drawGrid(QPainter& painter) const;
    void drawAxes(QPainter& painter) const;
    void drawOrientation(QPainter& painter) const;
    QRectF drawInteractionHint(QPainter& painter) const;
    void drawSelectedSample(QPainter& painter, const QRectF& hintBox) const;
    QPointF project(const Point& point, const QPointF& origin, double scale) const;
    QPointF project(const Point& point) const;
    Point normalized(const QVector3D& point) const;

    QMap<int, Track> m_tracks;
    QElapsedTimer m_receiptClock;
    QTimer m_idleTimer;
    double m_visibleMaxSpeed = -1.0;
    int m_latestVisibleTrack = -1;
    double m_latestTime = 0.0;
    Bounds m_visibleBounds;
    bool m_boundsDirty = false;
    double m_historySeconds = 0;
    double m_spacing = 3.0;
    quint64 m_projection = 0;
    bool m_usesLabReference = false;
    GeographicFrame m_labReference{};
    QPixmap m_scene;
    QWidget* m_controls = nullptr;
    QToolBar* m_legend = nullptr;
    QAction* m_themeAction = nullptr;
    QAction* m_speedAction = nullptr;
    QAction* m_lockAction = nullptr;
    bool m_rangeLocked = false;
    bool m_controlsVisible = false;
    TrajectoryTheme m_theme = TrajectoryTheme::Dark;
    Point m_center{0.0, 0.0, 0.0};
    double m_worldScale = 1.0;
    double m_floor = -1.0;
    double m_yaw = 0.0;
    double m_pitch = 0.0;
    double m_zoom = 1.0;
    QPointF m_origin;
    QPointF m_pan;
    double m_screenScale = 1.0;
    double m_cosYaw = 1.0;
    double m_sinYaw = 0.0;
    double m_cosPitch = 1.0;
    double m_sinPitch = 0.0;
    QPoint m_lastMouse;
    QPoint m_pressMouse;
    Qt::MouseButton m_dragButton = Qt::NoButton;
    bool m_dragging = false;
    int m_selectedTrack = -1;
    int m_selectedSample = -1;
};

}} // namespace vizkit::orbittrace
