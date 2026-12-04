#include <vizkit/orbittrace/TrajectoryCanvas.h>

#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QFontMetrics>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QStringList>
#include <QThread>
#include <QToolBar>
#include <QToolButton>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace vizkit { namespace orbittrace {

namespace {

constexpr double gridRadius = 1.2;
constexpr double sampleHitRadius = 8.0;
constexpr int idleTimeoutMs = 2000;
constexpr qint64 nsPerMs = 1000000;
constexpr int speedSteps = 32;

double segmentSpeed(const MotionSample& previous, const MotionSample& current)
{
    const double dx = double(current.position.x()) - previous.position.x();
    const double dy = double(current.position.y()) - previous.position.y();
    const double dz = double(current.position.z()) - previous.position.z();
    const double speed = std::sqrt(dx * dx + dy * dy + dz * dz) / (current.time - previous.time);
    return std::isfinite(speed) ? speed : -1.0;
}

QString sampleTimeText(double seconds)
{
    return QStringLiteral("%1 s").arg(seconds, 0, 'f', 3);
}

QString speedText(double speed)
{
    if (speed < 0.0)
        return QStringLiteral("\u901f\u5ea6 \u2014");
    const bool scientific = speed >= 1e6 || (speed > 0.0 && speed < 0.005);
    return QStringLiteral("\u901f\u5ea6 %1 m/s").arg(speed, 0, scientific ? 'g' : 'f', scientific ? 3 : 2);
}

int speedBand(double speed, double maximum)
{
    if (speed < 0.0)
        return -1;
    return maximum > 0.0 ? qRound(std::min(1.0, speed / maximum) * speedSteps) : 0;
}

QColor speedColor(int band, TrajectoryTheme theme)
{
    const bool light = theme == TrajectoryTheme::Light;
    const QColor slow = light ? QColor(41, 85, 182) : QColor(100, 153, 255);
    const QColor medium = light ? QColor(0, 135, 117) : QColor(60, 215, 175);
    const QColor fast = light ? QColor(199, 76, 13) : QColor(255, 140, 65);
    const bool lower = band <= speedSteps / 2;
    const QColor& a = lower ? slow : medium;
    const QColor& b = lower ? medium : fast;
    const double t = (lower ? band : band - speedSteps / 2) / double(speedSteps / 2);
    return QColor(qRound(a.red() + t * (b.red() - a.red())),
                  qRound(a.green() + t * (b.green() - a.green())),
                  qRound(a.blue() + t * (b.blue() - a.blue())));
}

const QString interactionHint = QStringLiteral("\u5355\u51fb\u53d6\u70b9\uff0c\u5de6\u952e\u65cb\u8f6c\uff0c\u53f3\u952e\u5e73\u79fb\uff0c\u6eda\u8f6e\u7f29\u653e");

QColor trackColor(int trackIndex, TrajectoryTheme theme)
{
    static const QColor colors[] = {{103, 224, 224}, {255, 174, 94}, {177, 156, 255}, {123, 214, 142}};
    return trajectoryDisplayColor(colors[trackIndex % 4], theme);
}

QString trackName(int trackIndex)
{
    return trackIndex < 26 ? QString(QChar('A' + trackIndex)) : QString::number(trackIndex);
}

struct CanvasColors {
    QColor background;
    QColor minorGrid;
    QColor majorGrid;
    QColor axes[3];
    QColor orientation;
    QColor legendBorder;
    QColor legend;
    QColor legendText;
    QColor secondaryText;
    QColor cardBorder;
    QColor card;
    QColor cardText;
    QColor selectionOutline;
    QColor headOutline;
};

const CanvasColors& canvasColors(TrajectoryTheme theme)
{
    static const CanvasColors dark{
        QColor(13, 22, 33), QColor(41, 65, 83), QColor(58, 88, 105),
        {QColor(248, 135, 140), QColor(137, 218, 151), QColor(130, 176, 253)},
        QColor(18, 29, 41), QColor(50, 70, 89), QColor(20, 32, 46, 235),
        QColor(205, 219, 234), QColor(158, 181, 201), QColor(73, 103, 126),
        QColor(20, 32, 46, 247), QColor(223, 234, 245), QColor(235, 246, 255),
        QColor(16, 27, 39)
    };
    static const CanvasColors light{
        QColor(244, 247, 251), QColor(211, 222, 233), QColor(181, 198, 214),
        {QColor(162, 46, 67), QColor(25, 114, 62), QColor(33, 88, 163)},
        QColor(229, 237, 245), QColor(168, 187, 205), QColor(255, 255, 255, 245),
        QColor(32, 53, 72), QColor(72, 96, 119), QColor(145, 168, 190),
        QColor(255, 255, 255, 252), QColor(25, 44, 63), QColor(24, 48, 69),
        QColor(255, 255, 255)
    };
    return theme == TrajectoryTheme::Light ? light : dark;
}

bool finite(const QVector3D& point)
{
    return std::isfinite(point.x()) && std::isfinite(point.y()) && std::isfinite(point.z());
}

QColor withAlpha(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

double distanceSquared(const QPointF& delta)
{
    return QPointF::dotProduct(delta, delta);
}

double segmentDistanceSquared(const QPointF& position, const QPointF& from, const QPointF& to)
{
    const QPointF span = to - from;
    const double lengthSquared = distanceSquared(span);
    if (lengthSquared == 0.0)
        return distanceSquared(position - from);
    const double fraction = qBound(0.0, QPointF::dotProduct(position - from, span) / lengthSquared, 1.0);
    return distanceSquared(position - (from + fraction * span));
}

QString cartesianTick(double coordinate, double step)
{
    if (std::abs(coordinate) < step * 0.005)
        return QStringLiteral("0");
    const int decimals = std::max(0, 1 - int(std::floor(std::log10(step))));
    if (decimals <= 8 && std::abs(coordinate) < 100000.0) {
        QString label = QString::number(coordinate, 'f', decimals);
        if (decimals > 0) {
            while (label.endsWith(QLatin1Char('0')))
                label.chop(1);
            if (label.endsWith(QLatin1Char('.')))
                label.chop(1);
        }
        return label == QStringLiteral("-0") ? QStringLiteral("0") : label;
    }
    const int digits = qBound(3, 2 + int(std::ceil(std::log10(std::abs(coordinate) / step))), 10);
    return QString::number(coordinate, 'g', digits);
}

}

TrajectoryCanvas::TrajectoryCanvas(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("trajectoryCanvas"));
    setAccessibleDescription(interactionHint);
    setMinimumSize(240, 180);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setCursor(Qt::OpenHandCursor);
    m_receiptClock.start();
    m_idleTimer.setSingleShot(true);
    m_idleTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_idleTimer, &QTimer::timeout, this, &TrajectoryCanvas::checkIdleTracks);
    resetCamera();
    setControlsVisible(true);
}

bool TrajectoryCanvas::appendLabSample(const MotionSample& sample)
{
    return appendTrackSample(0, sample);
}

void TrajectoryCanvas::Bounds::include(const Bounds& other)
{
    minimum = {std::min(minimum.x, other.minimum.x), std::min(minimum.y, other.minimum.y),
               std::min(minimum.z, other.minimum.z)};
    maximum = {std::max(maximum.x, other.maximum.x), std::max(maximum.y, other.maximum.y),
               std::max(maximum.z, other.maximum.z)};
}

const MotionSample& TrajectoryCanvas::SampleHistory::operator[](size_t i) const
{
    const size_t offset = firstOffset + i;
    return blocks[offset / sampleBlockSize].data[offset % sampleBlockSize];
}

double TrajectoryCanvas::SampleHistory::speedAt(size_t i) const
{
    const size_t offset = firstOffset + i;
    return blocks[offset / sampleBlockSize].speeds[offset % sampleBlockSize];
}

void TrajectoryCanvas::SampleHistory::append(const MotionSample& sample, const Bounds& bounds, double speed)
{
    const size_t slot = (firstOffset + count) % sampleBlockSize;
    if (slot == 0) {
        blocks.emplace_back();
        blocks.back().bounds = bounds;
    } else {
        blocks.back().bounds.include(bounds);
    }
    blocks.back().data[slot] = sample;
    blocks.back().speeds[slot] = speed;
    blocks.back().maxSpeed = std::max(blocks.back().maxSpeed, speed);
    ++count;
}

void TrajectoryCanvas::SampleHistory::popFront()
{
    --count;
    if (++firstOffset == sampleBlockSize) {
        blocks.pop_front();
        firstOffset = 0;
    }
}

bool TrajectoryCanvas::appendTrackSample(int trackIndex, const MotionSample& sample)
{
    if (QThread::currentThread() != thread() || trackIndex < 0 || !std::isfinite(sample.time)
        || sample.time < 0.0 || !finite(sample.position))
        return false;
    auto& track = m_tracks[trackIndex];
    if (track.state == TrackState::Finished || (!track.samples.empty() && sample.time <= track.samples.back().time))
        return false;

    const Point point{sample.position.x(), sample.position.y(), sample.position.z()};
    const Bounds sampleBounds{point, point};
    if (track.samples.empty()) {
        auto* action = m_legend->addAction(QStringLiteral("\u8f68\u8ff9 %1").arg(trackName(trackIndex)));
        action->setCheckable(true);
        action->setChecked(track.visible);
        action->setObjectName(QStringLiteral("trackLegend%1").arg(trackIndex));
        track.legendAction = action;
        updateLegendAction(trackIndex, track);
        connect(action, &QAction::triggered, this, [this, trackIndex](bool checked) {
            setTrackVisible(trackIndex, checked);
        });
    }
    const double speed = track.samples.empty() ? -1.0 : segmentSpeed(track.samples.back(), sample);
    track.samples.append(sample, sampleBounds, speed);
    track.lastArrivalNs = m_receiptClock.nsecsElapsed();
    if (track.state == TrackState::Idle) {
        track.state = TrackState::Live;
        updateLegendAction(trackIndex, track);
    }
    if (!m_idleTimer.isActive())
        m_idleTimer.start(idleTimeoutMs);
    trimHistory(trackIndex, track);
    m_latestTime = std::max(m_latestTime, sample.time);
    if (!track.visible)
        return true;

    m_visibleMaxSpeed = std::max(m_visibleMaxSpeed, speed);
    if (m_latestVisibleTrack < 0) {
        m_visibleBounds = sampleBounds;
        m_latestVisibleTrack = trackIndex;
        invalidateScene();
    } else {
        m_visibleBounds.include(sampleBounds);
        if (sample.time > m_tracks.constFind(m_latestVisibleTrack)->samples.back().time)
            m_latestVisibleTrack = trackIndex;
    }
    if (!m_boundsDirty)
        fitLabSamples();
    update();
    return true;
}

bool TrajectoryCanvas::setTrackStyle(int trackIndex, const QString& name, const QColor& color)
{
    if (QThread::currentThread() != thread() || trackIndex < 0)
        return false;
    auto& track = m_tracks[trackIndex];
    track.name = name.trimmed();
    track.color = color;
    updateLegendAction(trackIndex, track);
    update();
    return true;
}

QString TrajectoryCanvas::trackTitle(int trackIndex) const
{
    const auto& name = m_tracks.constFind(trackIndex)->name;
    return name.isEmpty() ? QStringLiteral("\u8f68\u8ff9 %1").arg(trackName(trackIndex)) : name;
}

QColor TrajectoryCanvas::lineColor(int trackIndex) const
{
    const auto& color = m_tracks.constFind(trackIndex)->color;
    return color.isValid() ? trajectoryDisplayColor(color, m_theme) : trackColor(trackIndex, m_theme);
}

void TrajectoryCanvas::checkIdleTracks()
{
    const qint64 now = m_receiptClock.nsecsElapsed();
    qint64 next = -1;
    for (auto it = m_tracks.begin(); it != m_tracks.end(); ++it) {
        if (it->samples.empty() || it->state != TrackState::Live)
            continue;
        const qint64 remaining = idleTimeoutMs * nsPerMs - (now - it->lastArrivalNs);
        if (remaining > 0) {
            if (next < 0 || remaining < next)
                next = remaining;
            continue;
        }
        it->state = TrackState::Idle;
        updateLegendAction(it.key(), it.value());
        if (it->visible)
            update();
    }
    if (next > 0)
        m_idleTimer.start(int((next + nsPerMs - 1) / nsPerMs));
}

bool TrajectoryCanvas::finishTrack(int trackIndex)
{
    if (QThread::currentThread() != thread())
        return false;
    auto it = m_tracks.find(trackIndex);
    if (it == m_tracks.end() || it->samples.empty())
        return false;
    it->state = TrackState::Finished;
    updateLegendAction(trackIndex, it.value());
    update();
    return true;
}

bool TrajectoryCanvas::removeTrack(int trackIndex)
{
    if (QThread::currentThread() != thread())
        return false;
    auto it = m_tracks.find(trackIndex);
    if (it == m_tracks.end())
        return false;
    delete it->legendAction;
    m_tracks.erase(it);
    if (m_selectedTrack == trackIndex) {
        m_selectedTrack = -1;
        m_selectedSample = -1;
    }
    m_latestTime = 0.0;
    for (const auto& track : qAsConst(m_tracks)) {
        if (!track.samples.empty())
            m_latestTime = std::max(m_latestTime, track.samples.back().time);
    }
    refitVisibleTracks();
    invalidateScene();
    return true;
}

bool TrajectoryCanvas::setSampleSpacing(double pixels)
{
    if (QThread::currentThread() != thread() || !std::isfinite(pixels) || pixels < 0)
        return false;
    m_spacing = pixels;
    ++m_projection;
    update();
    return true;
}

void TrajectoryCanvas::trimHistory(int trackIndex, Track& track)
{
    if (m_historySeconds == 0.0 || track.samples.empty())
        return;
    const double cutoff = track.samples.back().time - m_historySeconds;
    int removed = 0;
    while (track.samples.front().time < cutoff) {
        track.samples.popFront();
        ++removed;
    }
    if (removed > 0) {
        track.projection = 0;
        if (track.visible)
            m_boundsDirty = true;
        if (m_selectedTrack == trackIndex) {
            m_selectedSample -= removed;
            if (m_selectedSample < 0)
                m_selectedSample = m_selectedTrack = -1;
        }
    }
}

bool TrajectoryCanvas::setHistoryDuration(double seconds)
{
    if (QThread::currentThread() != thread() || !std::isfinite(seconds) || seconds < 0)
        return false;
    m_historySeconds = seconds;
    for (auto it = m_tracks.begin(); it != m_tracks.end(); ++it)
        trimHistory(it.key(), it.value());
    update();
    return true;
}

bool TrajectoryCanvas::setTrackVisible(int trackIndex, bool visible)
{
    if (QThread::currentThread() != thread())
        return false;
    auto track = m_tracks.find(trackIndex);
    if (track == m_tracks.end())
        return false;
    if (track->visible == visible)
        return true;
    track->visible = visible;
    if (track->legendAction)
        track->legendAction->setChecked(visible);
    updateLegendAction(trackIndex, track.value());
    if (!visible && m_selectedTrack == trackIndex) {
        m_selectedTrack = -1;
        m_selectedSample = -1;
    }
    refitVisibleTracks();
    invalidateScene();
    return true;
}

bool TrajectoryCanvas::isTrackVisible(int trackIndex) const
{
    const auto track = m_tracks.constFind(trackIndex);
    return track != m_tracks.cend() && track->visible;
}

double TrajectoryCanvas::time() const
{
    return m_latestTime;
}

int TrajectoryCanvas::labSampleCount() const
{
    int count = 0;
    for (const auto& track : m_tracks)
        count += int(track.samples.size());
    return count;
}

bool TrajectoryCanvas::setLabReference(const GeographicFrame& fixedStation)
{
    if (QThread::currentThread() != thread()
        || !std::isfinite(fixedStation.longitudeDeg) || std::abs(fixedStation.longitudeDeg) > 180.0
        || !std::isfinite(fixedStation.latitudeDeg) || std::abs(fixedStation.latitudeDeg) >= 89.999999
        || !std::isfinite(fixedStation.altitudeMeters))
        return false;
    m_labReference = fixedStation;
    m_usesLabReference = true;
    invalidateScene();
    return true;
}

void TrajectoryCanvas::refitVisibleTracks()
{
    m_boundsDirty = false;
    m_latestVisibleTrack = -1;
    m_visibleMaxSpeed = -1.0;
    double latest = -1.0;
    for (auto it = m_tracks.cbegin(); it != m_tracks.cend(); ++it) {
        if (!it->visible || it->samples.empty())
            continue;
        const auto& first = it->samples.front().position;
        const Point firstPoint{first.x(), first.y(), first.z()};
        if (m_latestVisibleTrack < 0)
            m_visibleBounds = {firstPoint, firstPoint};
        for (size_t block = 0; block < it->samples.blocks.size(); ++block) {
            if (block != 0 || it->samples.firstOffset == 0) {
                m_visibleBounds.include(it->samples.blocks[block].bounds);
                m_visibleMaxSpeed = std::max(m_visibleMaxSpeed, it->samples.blocks[block].maxSpeed);
                continue;
            }
            // The leading block may still bound expired points. Fit only its retained suffix.
            const size_t end = std::min(it->samples.size(), size_t(sampleBlockSize - it->samples.firstOffset));
            for (size_t i = 0; i < end; ++i) {
                const auto& p = it->samples[i].position;
                const Point v{p.x(), p.y(), p.z()};
                m_visibleBounds.include({v, v});
                m_visibleMaxSpeed = std::max(m_visibleMaxSpeed, it->samples.speedAt(i));
            }
        }
        if (it->samples.back().time > latest) {
            latest = it->samples.back().time;
            m_latestVisibleTrack = it.key();
        }
    }
    fitLabSamples();
}

void TrajectoryCanvas::fitLabSamples()
{
    if (m_rangeLocked)
        return;
    if (m_latestVisibleTrack < 0) {
        m_center = {};
        m_worldScale = 1.0;
        m_floor = -1.0;
        return;
    }
    const Point& low = m_visibleBounds.minimum;
    const Point& high = m_visibleBounds.maximum;
    const double altitudeSpan = high.z - low.z;
    const double span = std::max({high.x - low.x, high.y - low.y, altitudeSpan});
    const double scale = span > 0.0 ? span * 0.5 : 1.0;
    const Point center{(low.x + high.x) * 0.5, (low.y + high.y) * 0.5, (low.z + high.z) * 0.5};
    const double floor = -0.5 * altitudeSpan / scale - 0.12;
    if (m_worldScale == scale && m_center.x == center.x && m_center.y == center.y
        && m_center.z == center.z && m_floor == floor)
        return;
    m_center = center;
    m_worldScale = scale;
    m_floor = floor;
    invalidateScene();
}

void TrajectoryCanvas::clearSamples()
{
    for (const auto& track : qAsConst(m_tracks))
        delete track.legendAction;
    m_tracks.clear();
    m_idleTimer.stop();
    m_visibleMaxSpeed = -1.0;
    m_boundsDirty = false;
    m_latestTime = 0.0;
    m_latestVisibleTrack = -1;
    m_selectedTrack = -1;
    m_selectedSample = -1;
    setRangeLocked(false);
}

void TrajectoryCanvas::setTheme(TrajectoryTheme theme)
{
    if (m_theme == theme)
        return;
    m_theme = theme;
    updateControlsTheme();
    invalidateScene();
}

void TrajectoryCanvas::setControlsVisible(bool visible)
{
    if (visible == m_controlsVisible)
        return;
    m_controlsVisible = visible;
    if (visible && !m_controls)
        createControls();
    m_controls->setVisible(visible);
    layout()->activate();
    invalidateScene();
}

void TrajectoryCanvas::createControls()
{
    m_controls = new QWidget(this);
    m_controls->setObjectName(QStringLiteral("canvasViewControls"));
    m_controls->setAttribute(Qt::WA_StyledBackground);

    auto* reset = new QToolButton(m_controls);
    reset->setObjectName(QStringLiteral("canvasReset"));
    reset->setFocusPolicy(Qt::StrongFocus);
    reset->setText(QStringLiteral("\u91cd\u7f6e\u89c6\u89d2"));
    reset->setAccessibleName(QStringLiteral("\u91cd\u7f6e\u89c6\u89d2\u3001\u89c6\u56fe\u4e0e\u4e3b\u9898"));
    reset->setToolTip(reset->accessibleName());
    auto* views = new QMenu(reset);
    const auto addView = [this, views](const QString& text, const QString& name, ViewMode mode) {
        auto* action = views->addAction(text);
        action->setObjectName(name);
        connect(action, &QAction::triggered, this, [this, mode] { setView(mode); });
    };
    addView(QStringLiteral("\u9ed8\u8ba4\u4e09\u7ef4"), QStringLiteral("canvasView3D"), ViewMode::Perspective);
    addView(QStringLiteral("XY"), QStringLiteral("canvasViewXY"), ViewMode::XY);
    addView(QStringLiteral("XZ"), QStringLiteral("canvasViewXZ"), ViewMode::XZ);
    addView(QStringLiteral("YZ"), QStringLiteral("canvasViewYZ"), ViewMode::YZ);
    views->addSeparator();
    m_speedAction = views->addAction(QStringLiteral("\u6309\u901f\u5ea6\u7740\u8272"));
    m_speedAction->setObjectName(QStringLiteral("canvasSpeedColor"));
    m_speedAction->setCheckable(true);
    m_speedAction->setChecked(true);
    connect(m_speedAction, &QAction::toggled, this, [this] { update(); });
    m_themeAction = views->addAction(QString());
    m_themeAction->setObjectName(QStringLiteral("canvasTheme"));
    connect(m_themeAction, &QAction::triggered, this, [this] {
        setTheme(m_theme == TrajectoryTheme::Dark ? TrajectoryTheme::Light : TrajectoryTheme::Dark);
    });
    reset->setMenu(views);
    reset->setPopupMode(QToolButton::MenuButtonPopup);

    m_lockAction = new QAction(QStringLiteral("\u9501\u5b9a\u8303\u56f4"), m_controls);
    m_lockAction->setObjectName(QStringLiteral("rangeLock"));
    m_lockAction->setCheckable(true);
    connect(m_lockAction, &QAction::triggered, this, &TrajectoryCanvas::setRangeLocked);
    auto* lockButton = new QToolButton(m_controls);
    lockButton->setObjectName(QStringLiteral("rangeLockButton"));
    lockButton->setDefaultAction(m_lockAction);
    lockButton->setToolTip(QStringLiteral("\u4fdd\u6301\u5f53\u524d\u5750\u6807\u8303\u56f4\uff0c\u518d\u6b21\u70b9\u51fb\u6062\u590d\u81ea\u52a8\u53d6\u666f"));
    auto* fitButton = new QToolButton(m_controls);
    fitButton->setText(QStringLiteral("\u9002\u914d\u8303\u56f4"));
    fitButton->setObjectName(QStringLiteral("fitVisible"));
    connect(fitButton, &QToolButton::clicked, this, &TrajectoryCanvas::fitVisibleTracks);
    auto* row = new QHBoxLayout(m_controls);
    row->setContentsMargins(8, 5, 8, 5);
    m_legend = new QToolBar(QStringLiteral("\u8f68\u8ff9\u56fe\u4f8b"), m_controls);
    m_legend->setObjectName(QStringLiteral("trackLegend"));
    m_legend->setAccessibleName(m_legend->windowTitle());
    m_legend->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_legend->setIconSize(QSize(18, 14));
    m_legend->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    row->addWidget(m_legend, 1);
    row->addWidget(lockButton);
    row->addWidget(fitButton);
    row->addWidget(reset);
    m_controls->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->setSizeConstraint(QLayout::SetNoConstraint);
    column->addStretch();
    column->addWidget(m_controls);
    connect(reset, &QToolButton::clicked, this, &TrajectoryCanvas::resetCamera);
    updateControlsTheme();
}

void TrajectoryCanvas::setSpeedColoring(bool enabled)
{
    m_speedAction->setChecked(enabled);
}

void TrajectoryCanvas::updateControlsTheme()
{
    if (!m_controls)
        return;
    m_themeAction->setText(m_theme == TrajectoryTheme::Dark
        ? QStringLiteral("\u6d45\u8272\u4e3b\u9898") : QStringLiteral("\u6df1\u8272\u4e3b\u9898"));
    const auto& colors = canvasColors(m_theme);
    m_controls->setStyleSheet(QStringLiteral(
        "QWidget#canvasViewControls { background: %1; border-top: 1px solid %2; }"
        "QToolButton { color: %3; background: %4; border: 1px solid %2;"
        " border-radius: 4px; padding: 3px 5px; }"
        "QToolButton:hover { background: %5; }"
        "QToolButton:focus { border-color: %6; }"
        "QToolButton#rangeLockButton:checked { color: %6; border-color: %6; }"
        "QToolBar#trackLegend { background: transparent; border: none; spacing: 4px; }"
        "QToolBar#trackLegend QToolButton:!checked { color: %7; background: transparent; }"
        "QMenu { background: %4; color: %3;"
        " selection-background-color: %5; selection-color: %3; }")
        .arg(colors.background.name(), colors.legendBorder.name(), colors.legendText.name(),
             colors.legend.name(), colors.orientation.name(), colors.axes[2].name(),
             colors.secondaryText.name()));
    for (auto it = m_tracks.cbegin(); it != m_tracks.cend(); ++it)
        updateLegendAction(it.key(), it.value());
}

void TrajectoryCanvas::updateLegendAction(int trackIndex, const Track& track)
{
    if (!track.legendAction)
        return;
    const QString title = trackTitle(trackIndex);
    track.legendAction->setText(track.state == TrackState::Live ? title : title + QStringLiteral(" \u00b7 \u5df2\u7ed3\u675f"));
    const auto color = track.visible ? lineColor(trackIndex) : canvasColors(m_theme).secondaryText;
    QPixmap swatch(36, 28);
    swatch.setDevicePixelRatio(2.0);
    swatch.fill(Qt::transparent);
    QPainter painter(&swatch);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, 2, track.visible ? Qt::SolidLine : Qt::DashLine, Qt::RoundCap));
    painter.drawLine(QPointF(1, 7), QPointF(17, 7));
    if (track.visible) {
        painter.setBrush(color);
        painter.drawEllipse(QPointF(9, 7), 2.2, 2.2);
    }
    painter.end();
    track.legendAction->setIcon(QIcon(swatch));
    track.legendAction->setToolTip((track.visible ? QStringLiteral("\u9690\u85cf %1") : QStringLiteral("\u663e\u793a %1"))
                                   .arg(title));
}

int TrajectoryCanvas::sceneHeight() const
{
    return m_controlsVisible ? std::max(1, height() - m_controls->height()) : height();
}

void TrajectoryCanvas::setRangeLocked(bool locked)
{
    if (locked && m_boundsDirty)
        refitVisibleTracks();
    m_rangeLocked = locked && m_latestVisibleTrack >= 0;
    if (m_lockAction)
        m_lockAction->setChecked(m_rangeLocked);
    if (!m_rangeLocked)
        refitVisibleTracks();
    invalidateScene();
}

void TrajectoryCanvas::fitVisibleTracks()
{
    m_pan = {};
    m_zoom = 1.0;
    setRangeLocked(false);
}

void TrajectoryCanvas::resetCamera()
{
    m_yaw = 31.0;
    m_pitch = 26.0;
    fitVisibleTracks();
}

void TrajectoryCanvas::setView(ViewMode mode)
{
    switch (mode) {
    case ViewMode::XY:
        m_yaw = 0.0;
        m_pitch = 90.0;
        break;
    case ViewMode::XZ:
        m_yaw = 0.0;
        m_pitch = 0.0;
        break;
    case ViewMode::YZ:
        m_yaw = 90.0;
        m_pitch = 0.0;
        break;
    default:
        resetCamera();
        return;
    }
    invalidateScene();
}

void TrajectoryCanvas::invalidateScene()
{
    m_scene = QPixmap();
    update();
}

TrajectoryCanvas::Point TrajectoryCanvas::normalized(const QVector3D& point) const
{
    return {(point.x() - m_center.x) / m_worldScale,
            (point.y() - m_center.y) / m_worldScale,
            (point.z() - m_center.z) / m_worldScale};
}

QPointF TrajectoryCanvas::project(const Point& point, const QPointF& origin, double scale) const
{
    const double horizontal = point.x * m_cosYaw + point.y * m_sinYaw;
    const double depth = -point.x * m_sinYaw + point.y * m_cosYaw;
    const double vertical = depth * m_sinPitch + point.z * m_cosPitch;
    return origin + QPointF(horizontal * scale, -vertical * scale);
}

QPointF TrajectoryCanvas::project(const Point& point) const
{
    return project(point, m_origin, m_screenScale);
}

bool TrajectoryCanvas::selectSampleAt(const QPointF& position)
{
    m_selectedTrack = m_selectedSample = -1;
    if (!QRectF(0, 0, width(), sceneHeight()).contains(position)) {
        update();
        return false;
    }
    ensureScene();
    double bestPoint = sampleHitRadius * sampleHitRadius;
    double bestSegment = bestPoint;
    int segmentTrack = -1, segmentSample = -1;
    for (auto it = m_tracks.cbegin(); it != m_tracks.cend(); ++it) {
        if (!it->visible || it->samples.empty())
            continue;
        const auto& samples = it->samples;
        QPointF previous;
        size_t first = 0;
        for (size_t block = 0; block < it->samples.blocks.size(); ++block) {
            const size_t end = std::min(samples.size(), (block + 1) * sampleBlockSize - it->samples.firstOffset);
            QRectF box = projectedBounds(it->samples.blocks[block].bounds);
            if (first != 0) {
                // The segment from the preceding block may cross the pick radius.
                box.setCoords(std::min(box.left(), previous.x()), std::min(box.top(), previous.y()),
                              std::max(box.right(), previous.x()), std::max(box.bottom(), previous.y()));
            }
            if (box.adjusted(-sampleHitRadius, -sampleHitRadius, sampleHitRadius, sampleHitRadius).contains(position)) {
                for (size_t i = first; i < end; ++i) {
                    const QPointF pt = project(normalized(samples[i].position));
                    const double d = distanceSquared(position - pt);
                    if (d <= bestPoint) {
                        bestPoint = d;
                        m_selectedTrack = it.key();
                        m_selectedSample = int(i);
                    }
                    if (i > 0 && m_selectedSample < 0) {
                        const double ds = segmentDistanceSquared(position, previous, pt);
                        if (ds <= bestSegment) {
                            bestSegment = ds;
                            segmentTrack = it.key();
                            segmentSample = d <= distanceSquared(position - previous) ? int(i) : int(i - 1);
                        }
                    }
                    previous = pt;
                }
            } else {
                previous = project(normalized(samples[end - 1].position));
            }
            first = end;
        }
    }
    if (m_selectedSample < 0) {
        m_selectedTrack = segmentTrack;
        m_selectedSample = segmentSample;
    }
    update();
    return m_selectedSample >= 0;
}

bool TrajectoryCanvas::selectSample(int trackIndex, int sampleIndex)
{
    const auto track = m_tracks.constFind(trackIndex);
    if (track == m_tracks.cend() || !track->visible || sampleIndex < 0 || size_t(sampleIndex) >= track->samples.size())
        return false;
    m_selectedTrack = trackIndex;
    m_selectedSample = sampleIndex;
    update();
    return true;
}

QString TrajectoryCanvas::selectedSampleText() const
{
    if (m_selectedSample < 0)
        return {};

    const auto& samples = m_tracks.constFind(m_selectedTrack)->samples;
    const MotionSample& sample = samples[m_selectedSample];
    const QString title = trackTitle(m_selectedTrack) + QStringLiteral(" \u00b7 \u91c7\u6837\u70b9\n")
                          + speedText(samples.speedAt(m_selectedSample));
    if (m_usesLabReference) {
        return title + QStringLiteral("\n\u6837\u672c\u65f6\u95f4 %1\n\u7ecf\u5ea6 %2\n\u7eac\u5ea6 %3\n\u9ad8\u5ea6 %4")
            .arg(sampleTimeText(sample.time))
            .arg(m_labReference.axisLabel(0, sample.position.x(), 0.001),
                 m_labReference.axisLabel(1, sample.position.y(), 0.001),
                 m_labReference.axisLabel(2, sample.position.z(), 0.001));
    }
    return title + QStringLiteral("\n\u6837\u672c\u65f6\u95f4 %1\nX %2\nY %3\nZ %4")
        .arg(sampleTimeText(sample.time)).arg(sample.position.x(), 0, 'g', 9)
        .arg(sample.position.y(), 0, 'g', 9).arg(sample.position.z(), 0, 'g', 9);
}

QRectF TrajectoryCanvas::drawInteractionHint(QPainter& painter) const
{
    constexpr int padding = 7;
    constexpr int margin = 13;
    constexpr int textFlags = Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWrapAnywhere;
    const int availableWidth = width() - 84 - margin - 2 * padding;
    const QRectF textBounds = painter.boundingRect(QRectF(0, 0, availableWidth, sceneHeight()),
                                                    textFlags, interactionHint);
    QRectF box(0, 0, std::min(textBounds.width(), double(availableWidth)) + 2 * padding,
               textBounds.height() + 2 * padding);
    box.moveBottomRight(QPointF(width() - margin, sceneHeight() - margin));
    const auto& colors = canvasColors(m_theme);
    painter.setPen(colors.legendBorder);
    painter.setBrush(colors.legend);
    painter.drawRoundedRect(box, 5.0, 5.0);
    painter.setPen(colors.secondaryText);
    painter.drawText(box.adjusted(padding, padding, -padding, -padding), textFlags, interactionHint);
    return box;
}

void TrajectoryCanvas::drawSelectedSample(QPainter& painter, const QRectF& hintBox) const
{
    if (m_latestVisibleTrack < 0)
        return;
    const bool selected = m_selectedSample >= 0;
    const int track = selected ? m_selectedTrack : m_latestVisibleTrack;
    const auto& samples = m_tracks.constFind(track)->samples;
    const MotionSample& sample = selected ? samples[m_selectedSample] : samples.back();
    QString text = selectedSampleText();
    if (!selected) {
        const QString x = m_usesLabReference
            ? QStringLiteral("\u7ecf\u5ea6 %1").arg(m_labReference.axisLabel(0, sample.position.x(), 0.001))
            : QStringLiteral("X %1").arg(sample.position.x(), 0, 'g', 5);
        const QString y = m_usesLabReference
            ? QStringLiteral("\u7eac\u5ea6 %1").arg(m_labReference.axisLabel(1, sample.position.y(), 0.001))
            : QStringLiteral("Y %1").arg(sample.position.y(), 0, 'g', 5);
        const QString z = m_usesLabReference
            ? QStringLiteral("\u9ad8\u5ea6 %1").arg(m_labReference.axisLabel(2, sample.position.z(), 0.001))
            : QStringLiteral("Z %1").arg(sample.position.z(), 0, 'g', 5);
        const QString coordinates = QStringLiteral("%1   %2   %3").arg(x, y, z);
        const QString title = trackTitle(track) + (m_tracks.constFind(track)->state == TrackState::Live
            ? QStringLiteral(" \u00b7 \u5b9e\u65f6\u4f4d\u7f6e") : QStringLiteral(" \u00b7 \u6700\u7ec8\u4f4d\u7f6e"));
        text = title + QStringLiteral("\nt %1   %2\n")
            .arg(sampleTimeText(sample.time), speedText(samples.speedAt(samples.size() - 1)));
        if (painter.fontMetrics().horizontalAdvance(coordinates) <= width() - 46)
            text += coordinates;
        else
            text += QStringLiteral("%1\n%2\n%3").arg(x, y, z);
    }

    const auto& colors = canvasColors(m_theme);
    const QColor color = lineColor(track);
    const QPointF point = project(normalized(sample.position));
    if (selected) {
        painter.setPen(QPen(colors.selectionOutline, 1.5));
        painter.setBrush(withAlpha(color, 105));
        painter.drawEllipse(point, 6.0, 6.0);
    }

    const QStringList lines = text.split(QLatin1Char('\n'));
    const QFontMetrics metrics(painter.font());
    const int step = metrics.height() + 3;
    constexpr int padding = 10;
    int labelWidth = 0;
    for (const QString& line : lines)
        labelWidth = std::max(labelWidth, metrics.horizontalAdvance(line));
    const bool showScale = m_speedAction->isChecked() && m_visibleMaxSpeed >= 0.0;
    const QString upper = QString::number(m_visibleMaxSpeed, 'g', 4) + QStringLiteral(" m/s");
    const QString lower = QStringLiteral("\u901f\u5ea6  0");
    const int zeroWidth = metrics.horizontalAdvance(lower);
    const int upperWidth = metrics.horizontalAdvance(upper);
    const int scaleWidth = zeroWidth + upperWidth + 96;
    const bool scaleInFooter = showScale && hintBox.left() >= 84 + scaleWidth + 2 * padding + 8;
    const bool scaleInCard = showScale && !scaleInFooter;
    if (scaleInCard)
        labelWidth = std::max(labelWidth, scaleWidth);
    labelWidth = std::min(labelWidth, width() - 2 * (13 + padding));
    QRectF box(13.0, 13.0, labelWidth + 2 * padding, (lines.size() + int(scaleInCard)) * step + 2 * padding);
    if (box.adjusted(-8.0, -8.0, 8.0, 8.0).contains(point)) {
        box.moveRight(width() - 13.0);
        box.moveTop(std::max(13.0, hintBox.top() - box.height() - 8.0));
    }
    painter.setPen(colors.cardBorder);
    painter.setBrush(colors.card);
    painter.drawRoundedRect(box, 5.0, 5.0);
    for (int i = 0; i < lines.size(); ++i) {
        painter.setPen(i == 0 ? color : colors.cardText);
        painter.drawText(QRectF(box.left() + padding, box.top() + padding + i * step, labelWidth, step),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         metrics.elidedText(lines[i], Qt::ElideRight, labelWidth));
    }
    if (showScale) {
        QRectF row(box.left() + padding, box.top() + padding + lines.size() * step, labelWidth, step);
        if (scaleInFooter) {
            QRectF footer(84, hintBox.bottom() - step - 12, scaleWidth + 2 * padding, step + 12);
            painter.setPen(colors.legendBorder);
            painter.setBrush(colors.legend);
            painter.drawRoundedRect(footer, 5, 5);
            row = footer.adjusted(padding, 6, -padding, -6);
        }
        const QRectF bar(row.left() + zeroWidth + 6, row.center().y() - 3,
                         row.width() - zeroWidth - upperWidth - 12, 6);
        painter.setPen(colors.secondaryText);
        painter.drawText(row, Qt::AlignLeft | Qt::AlignVCenter, lower);
        painter.drawText(row, Qt::AlignRight | Qt::AlignVCenter, upper);
        QLinearGradient gradient(bar.topLeft(), bar.topRight());
        gradient.setColorAt(0, speedColor(0, m_theme));
        gradient.setColorAt(0.5, speedColor(m_visibleMaxSpeed > 0 ? speedSteps / 2 : 0, m_theme));
        gradient.setColorAt(1, speedColor(m_visibleMaxSpeed > 0 ? speedSteps : 0, m_theme));
        painter.fillRect(bar, gradient);
    }
}

void TrajectoryCanvas::drawGrid(QPainter& painter) const
{
    const auto& colors = canvasColors(m_theme);
    painter.setBrush(Qt::NoBrush);
    for (int i = -6; i <= 6; ++i) {
        const double step = i * (gridRadius / 6.0);
        painter.setPen(QPen(i % 3 == 0 ? colors.majorGrid : colors.minorGrid, 1.0));
        painter.drawLine(project({step, -gridRadius, m_floor}), project({step, gridRadius, m_floor}));
        painter.drawLine(project({-gridRadius, step, m_floor}), project({gridRadius, step, m_floor}));
    }
}

void TrajectoryCanvas::drawAxes(QPainter& painter) const
{
    const auto& colors = canvasColors(m_theme);
    const Point corner{-gridRadius, -gridRadius, m_floor};
    const bool cartesian = !m_usesLabReference;
    const Point top{-gridRadius, -gridRadius, gridRadius};
    const Point ends[] = {{gridRadius, -gridRadius, m_floor},
                          {-gridRadius, gridRadius, m_floor}, top};
    const QString titles[] = {cartesian ? QStringLiteral("X") : QStringLiteral("X \u7ecf\u5ea6"),
                              cartesian ? QStringLiteral("Y") : QStringLiteral("Y \u7eac\u5ea6"),
                              cartesian ? QStringLiteral("Z") : QStringLiteral("Z \u9ad8\u5ea6 (m)")};
    const QPointF tickOffsets[] = {QPointF(0, 12), QPointF(-8, -12), QPointF(-18, 0)};
    const QPointF titleOffsets[] = {QPointF(0, 22), QPointF(-14, -22), QPointF(0, -15)};
    const QFontMetrics metrics(painter.font());
    QVector<QRectF> placed;
    painter.setBrush(Qt::NoBrush);

    const auto drawLabel = [&](const QPointF& anchor, const QString& text, const QColor& color) {
        const double textWidth = metrics.horizontalAdvance(text);
        QRectF rect(anchor.x() - textWidth / 2.0 - 2.0,
                    anchor.y() - metrics.height() / 2.0, textWidth + 4.0, metrics.height());
        if (!QRectF(2.0, 2.0, width() - 4.0, sceneHeight() - 4.0).contains(rect))
            return;
        if (std::any_of(placed.cbegin(), placed.cend(), [&rect](const QRectF& other) { return other.intersects(rect); }))
            return;
        placed.append(rect);
        painter.fillRect(rect, withAlpha(colors.background, 205));
        painter.setPen(color);
        painter.drawText(rect, Qt::AlignCenter, text);
    };

    for (int axis = 0; axis < 3; ++axis) {
        painter.setPen(QPen(withAlpha(colors.axes[axis], 155), 1.25));
        painter.drawLine(project(corner), project(ends[axis]));
    }
    if (m_latestVisibleTrack < 0)
        return;

    for (int axis = 0; axis < 3; ++axis)
        drawLabel(project(ends[axis]) + titleOffsets[axis], titles[axis], colors.axes[axis]);

    for (int axis = 0; axis < 3; ++axis) {
        const QColor color = colors.axes[axis];
        const bool altitude = axis == 2;
        const double lower = altitude ? m_floor + 0.05 : -gridRadius;
        const double upper = altitude ? top.z - 0.12 : gridRadius;
        const double step = (upper - lower) / 4.0;
        const double scale = m_worldScale;
        const double center = axis == 0 ? m_center.x : axis == 1 ? m_center.y : m_center.z;
        for (int i = 1; i <= 3; ++i) {
            const double position = lower + step * i;
            auto point = corner;
            if (axis == 0)
                point.x = position;
            else if (axis == 1)
                point.y = position;
            else
                point.z = position;
            const QPointF tick = project(point);
            painter.setPen(QPen(withAlpha(color, 160), 1.0));
            const QPointF direction = altitude ? QPointF(1.0, 0.0) : QPointF(0.0, 1.0);
            painter.drawLine(tick - 3.0 * direction, tick + 3.0 * direction);
            QPointF labelPosition = tick + tickOffsets[axis];
            const double coordinate = center + position * scale;
            const QString text = cartesian ? cartesianTick(coordinate, step * scale)
                : m_labReference.axisLabel(axis, coordinate, step * scale);
            if (altitude) {
                labelPosition.setX(tick.x() - metrics.horizontalAdvance(text) * 0.5 - 8.0);
            }
            drawLabel(labelPosition, text, color);
        }
    }
}

void TrajectoryCanvas::drawOrientation(QPainter& painter) const
{
    const auto& colors = canvasColors(m_theme);
    const QPointF origin(42.0, sceneHeight() - 39.0);
    const Point directions[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const QString axes = QStringLiteral("XYZ");
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors.orientation);
    painter.drawEllipse(origin, 34.0, 34.0);
    for (int i = 0; i < 3; ++i) {
        const QPointF endpoint = project(directions[i], origin, 24.0);
        painter.setPen(QPen(colors.axes[i], 1.5));
        painter.drawLine(origin, endpoint);
        const QPointF title = project(directions[i], origin, 29.0);
        painter.drawText(QRectF(title.x() - 6.0, title.y() - 7.0, 12.0, 14.0), Qt::AlignCenter, axes.mid(i, 1));
    }
}

void TrajectoryCanvas::ensureScene()
{
    if (m_boundsDirty)
        refitVisibleTracks();
    const qreal ratio = devicePixelRatioF();
    const int viewportHeight = sceneHeight();
    const QSize pixelSize(qCeil(width() * ratio), qCeil(viewportHeight * ratio));
    if (!m_scene.isNull() && m_scene.size() == pixelSize && m_scene.devicePixelRatio() == ratio)
        return;
    const auto& colors = canvasColors(m_theme);
    m_scene = QPixmap(pixelSize);
    m_scene.setDevicePixelRatio(ratio);
    m_scene.fill(colors.background);
    ++m_projection;
    m_origin = QPointF(width() * 0.5, viewportHeight * 0.47) + m_pan;
    m_screenScale = std::min(width(), viewportHeight) * 0.27 * m_zoom;
    const double yaw = qDegreesToRadians(m_yaw);
    const double pitch = qDegreesToRadians(m_pitch);
    m_cosYaw = std::cos(yaw);
    m_sinYaw = std::sin(yaw);
    m_cosPitch = std::cos(pitch);
    m_sinPitch = std::sin(pitch);

    QPainter painter(&m_scene);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setFont(font());
    drawGrid(painter);
    drawAxes(painter);
    if (m_latestVisibleTrack < 0) {
        painter.setPen(colors.secondaryText);
        painter.drawText(QRectF(0.0, 0.0, width(), viewportHeight), Qt::AlignCenter,
                         m_legend->actions().isEmpty() ? QStringLiteral("\u7b49\u5f85\u8f68\u8ff9\u6570\u636e") : QStringLiteral("\u6240\u6709\u8f68\u8ff9\u5df2\u9690\u85cf"));
    }
}

QRectF TrajectoryCanvas::projectedBounds(const Bounds& bounds) const
{
    const Point& lo = bounds.minimum;
    const Point& hi = bounds.maximum;
    const Point mid{((lo.x + hi.x) * 0.5 - m_center.x) / m_worldScale,
                    ((lo.y + hi.y) * 0.5 - m_center.y) / m_worldScale,
                    ((lo.z + hi.z) * 0.5 - m_center.z) / m_worldScale};
    const QPointF center = project(mid);
    const double factor = 0.5 * m_screenScale / m_worldScale;
    const double dx = (hi.x - lo.x) * factor, dy = (hi.y - lo.y) * factor;
    const double dz = (hi.z - lo.z) * factor;
    const double w = dx * std::abs(m_cosYaw) + dy * std::abs(m_sinYaw);
    const double h = (dx * std::abs(m_sinYaw) + dy * std::abs(m_cosYaw)) * std::abs(m_sinPitch)
                     + dz * std::abs(m_cosPitch);
    return QRectF(center.x() - w, center.y() - h, 2 * w, 2 * h);
}

const QPolygonF& TrajectoryCanvas::labScreenPath(Track& track)
{
    auto& path = track.path;
    if (track.projection != m_projection) {
        path.clear();
        track.pathSpeeds.clear();
        track.processed = 0;
        track.temporaryHead = false;
        track.projection = m_projection;
    }
    if (track.processed == track.samples.size())
        return path;
    if (track.temporaryHead) {
        path.removeLast();
        track.pathSpeeds.removeLast();
    }
    const double minDistance = m_spacing * m_spacing;
    size_t i = track.processed;
    while (i < track.samples.size()) {
        const size_t block = (i + track.samples.firstOffset) / sampleBlockSize;
        const size_t end = std::min(track.samples.size(), (block + 1) * sampleBlockSize - track.samples.firstOffset);
        if (m_spacing > 0 && !path.isEmpty() && end - i >= 10) {
            // If the whole projected block lies inside the last vertex's radius, skip it at once.
            const QRectF rect = projectedBounds(track.samples.blocks[block].bounds);
            const double dx = std::max(std::abs(rect.left() - path.last().x()), std::abs(rect.right() - path.last().x()));
            const double dy = std::max(std::abs(rect.top() - path.last().y()), std::abs(rect.bottom() - path.last().y()));
            if (dx * dx + dy * dy < minDistance) {
                i = end;
                continue;
            }
        }
        for (; i < end; ++i) {
            const QPointF point = project(normalized(track.samples[i].position));
            if (path.isEmpty() || distanceSquared(point - path.last()) >= minDistance) {
                path.append(point);
                track.pathSpeeds.append(track.samples.speedAt(i));
            }
        }
    }
    const QPointF head = project(normalized(track.samples.back().position));
    track.temporaryHead = path.last() != head;
    if (track.temporaryHead) {
        path.append(head);
        track.pathSpeeds.append(track.samples.speedAt(track.samples.size() - 1));
    }
    track.processed = track.samples.size();
    return path;
}

int TrajectoryCanvas::displayVertexCount(int trackIndex)
{
    if (QThread::currentThread() != thread())
        return 0;
    auto track = m_tracks.find(trackIndex);
    if (track == m_tracks.end() || !track->visible || track->samples.empty())
        return 0;
    ensureScene();
    return labScreenPath(track.value()).size();
}

void TrajectoryCanvas::drawLabSamples(QPainter& painter, int trackIndex, Track& track)
{
    const QPolygonF& path = labScreenPath(track);
    const QColor color = lineColor(trackIndex);
    const bool bySpeed = m_speedAction->isChecked();
    QPen stroke(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(stroke);
    painter.setBrush(Qt::NoBrush);
    if (bySpeed) {
        // Each displayed edge uses its endpoint's original sample speed.
        for (int first = 1; first < path.size();) {
            const int band = speedBand(track.pathSpeeds[first], m_visibleMaxSpeed);
            int end = first + 1;
            while (end < path.size() && speedBand(track.pathSpeeds[end], m_visibleMaxSpeed) == band)
                ++end;
            stroke.setColor(band < 0 ? color : speedColor(band, m_theme));
            painter.setPen(stroke);
            painter.drawPolyline(path.constData() + first - 1, end - first + 1);
            first = end;
        }
    } else if (path.size() > 1) {
        painter.drawPolyline(path);
    }
    const int band = speedBand(track.samples.speedAt(track.samples.size() - 1), m_visibleMaxSpeed);
    painter.setPen(QPen(color, 2.0));
    painter.setBrush(bySpeed && band >= 0 ? speedColor(band, m_theme) : color);
    QString label = track.name.isEmpty() ? trackName(trackIndex) : track.name;
    if (track.state == TrackState::Live) {
        painter.drawEllipse(path.last(), 3.9, 3.9);
    } else {
        painter.drawRect(QRectF(path.last() - QPointF(5, 5), QSizeF(10, 10)));
        label += QStringLiteral(" \u00b7 \u7ed3\u675f");
    }
    painter.setPen(color);
    const int labelWidth = painter.fontMetrics().horizontalAdvance(label);
    const qreal dx = path.last().x() + labelWidth + 8 < width() ? 8.0 : -labelWidth - 8.0;
    const qreal dy = path.last().y() < painter.fontMetrics().height() + 6 ? painter.fontMetrics().height() : -7;
    painter.drawText(path.last() + QPointF(dx, dy), label);
}

void TrajectoryCanvas::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    ensureScene();

    QPainter painter(this);
    painter.setClipRect(0, 0, width(), sceneHeight());
    painter.drawPixmap(0, 0, m_scene);
    painter.setRenderHint(QPainter::Antialiasing);
    for (auto track = m_tracks.begin(); track != m_tracks.end(); ++track) {
        if (track->visible && !track->samples.empty())
            drawLabSamples(painter, track.key(), track.value());
    }

    drawOrientation(painter);
    drawSelectedSample(painter, drawInteractionHint(painter));
}

void TrajectoryCanvas::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    invalidateScene();
}

void TrajectoryCanvas::mousePressEvent(QMouseEvent* event)
{
    if ((event->button() != Qt::LeftButton && event->button() != Qt::RightButton) || event->pos().y() >= sceneHeight()) {
        QWidget::mousePressEvent(event);
        return;
    }

    m_dragButton = event->button();
    m_dragging = false;
    m_pressMouse = event->pos();
    m_lastMouse = event->pos();
    event->accept();
}

void TrajectoryCanvas::mouseMoveEvent(QMouseEvent* event)
{
    if (m_dragButton == Qt::NoButton || !(event->buttons() & m_dragButton)) {
        QWidget::mouseMoveEvent(event);
        return;
    }

    if (!m_dragging) {
        if ((event->pos() - m_pressMouse).manhattanLength() < QApplication::startDragDistance()) {
            event->accept();
            return;
        }
        m_dragging = true;
        setCursor(Qt::ClosedHandCursor);
    }
    const QPoint delta = event->pos() - m_lastMouse;
    m_lastMouse = event->pos();
    if (m_dragButton == Qt::RightButton) {
        m_pan += delta;
    } else {
        m_yaw = std::remainder(m_yaw + delta.x() * 0.45, 360.0);
        m_pitch = qBound(-80.0, m_pitch + delta.y() * 0.4, 80.0);
    }
    invalidateScene();
    event->accept();
}

void TrajectoryCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != m_dragButton) {
        QWidget::mouseReleaseEvent(event);
        return;
    }

    if (m_dragButton == Qt::LeftButton && !m_dragging
        && (event->pos() - m_pressMouse).manhattanLength() < QApplication::startDragDistance())
        selectSampleAt(event->localPos());
    m_dragButton = Qt::NoButton;
    m_dragging = false;
    setCursor(Qt::OpenHandCursor);
    event->accept();
}

void TrajectoryCanvas::wheelEvent(QWheelEvent* event)
{
    const int delta = event->angleDelta().y();
    if (delta == 0) {
        QWidget::wheelEvent(event);
        return;
    }

    ensureScene();
    const double zoom = qBound(0.1, m_zoom * std::pow(1.15, delta / 120.0), 100.0);
    m_pan += (event->posF() - m_origin) * (1.0 - zoom / m_zoom);
    m_zoom = zoom;
    invalidateScene();
    event->accept();
}

}} // namespace vizkit::orbittrace
