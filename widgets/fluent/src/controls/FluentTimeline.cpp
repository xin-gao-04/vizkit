#include <vizkit/fluent/FluentTimeline.h>

#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentComboBox.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTheme.h>
#include <vizkit/fluent/FluentToggleButton.h>
#include <vizkit/fluent/FluentToolTip.h>

#include <QApplication>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLocale>
#include <QPointer>
#include <QVBoxLayout>
#include <QtMath>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace vizkit { namespace fluent {
namespace {

using T = FluentTokens;
using C = FluentColor;
using S = FluentSpace;
using Draw = FluentStyleHelper;
using Range = FluentTimeline::Range;
using Marker = FluentTimeline::Marker;

constexpr std::array<double, 7> speeds{{0.25, 0.5, 1, 2, 4, 8, 16}};

QStringList speedLabels()
{
    QStringList options;
    for (double speed : speeds)
        options.append(QStringLiteral("%1x").arg(speed));
    return options;
}

int space(S size) { return T::space(size); }

qreal trackX(Range visible, const QRectF& bounds, qint64 time)
{
    const auto span = visible.last - visible.first;
    return span ? bounds.left() + bounds.width() * (static_cast<qreal>(time - visible.first) / span)
                : bounds.left();
}

Range orderedRange(qint64 first, qint64 last, Range bounds)
{
    if (first > last)
        std::swap(first, last);
    return {qBound(bounds.first, first, bounds.last), qBound(bounds.first, last, bounds.last)};
}

qint64 roundedOffset(qreal value, qint64 limit)
{
    if (value >= static_cast<qreal>(limit))
        return limit;
    return value <= 0 ? 0 : qRound64(value);
}

qint64 markerEnd(const Marker& marker)
{
    return marker.time + qMin(marker.duration, std::numeric_limits<qint64>::max() - marker.time);
}

qint64 tickInterval(qreal minimumMs)
{
    // Milliseconds below one second, then a clock-friendly progression.
    constexpr qint64 intervals[] = {1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000,
        5000, 10000, 15000, 30000, 60000, 120000, 300000, 600000, 900000, 1800000, 3600000};
    const auto interval = std::lower_bound(std::begin(intervals), std::end(intervals), minimumMs);
    if (interval != std::end(intervals))
        return *interval;
    const auto hour = intervals[sizeof(intervals) / sizeof(*intervals) - 1];
    return roundedOffset(std::ceil(minimumMs / hour) * hour,
                         std::numeric_limits<qint64>::max());
}

} // namespace

FluentTimeline::FluentTimeline(QWidget* parent)
    : QWidget(parent), control_(new FluentControl(this)), trackArea_(new QWidget(this)),
      play_(new FluentButton(tr("Play"), this)), speeds_(new FluentComboBox(this)),
      loop_(new FluentToggleButton(tr("Loop"), this)), timeLabel_(new FluentLabel(this)),
      rangeLabel_(new FluentLabel(this)), tooltip_(new FluentToolTip(this, QString(), false))
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAccessibleName(tr("Timeline"));
    setAccessibleDescription(tr("Space plays or pauses. Left and Right step. Home and End seek to the limits."));
    trackArea_->setAttribute(Qt::WA_TransparentForMouseEvents);
    trackArea_->setFixedHeight(T::controlHeight(FluentSize::Large) + space(S::Xl));

    auto* layout = new QVBoxLayout(this);
    const int padding = space(S::M);
    layout->setContentsMargins(padding, padding, padding, padding);
    layout->setSpacing(space(S::S));
    auto* toolbar = new QHBoxLayout;
    toolbar->setSpacing(space(S::Xs));
    layout->addLayout(toolbar);
    layout->addWidget(trackArea_);

    const auto button = [this, toolbar](const QString& text, const QString& name) {
        auto* item = new FluentButton(text, this);
        item->setAccessibleName(name);
        item->setToolTip(name);
        item->setAppearance(FluentButton::Appearance::Subtle);
        toolbar->addWidget(item);
        return item;
    };
    auto* start = button(tr("Start"), tr("Jump to start"));
    auto* back = button({}, tr("Step back"));
    back->setIconName(FluentIcons::name(FluentIcons::Id::ChevronLeft));
    play_->setAppearance(FluentButton::Appearance::Primary);
    play_->setAccessibleName(play_->text());
    toolbar->addWidget(play_);
    auto* forward = button({}, tr("Step forward"));
    forward->setIconName(FluentIcons::name(FluentIcons::Id::ChevronRight));
    auto* end = button(tr("End"), tr("Jump to end"));

    speeds_->setItems(speedLabels());
    speeds_->setAccessibleName(tr("Playback speed"));
    speeds_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setSpeed(1);
    toolbar->addWidget(speeds_);
    loop_->setAccessibleName(tr("Loop playback"));
    toolbar->addWidget(loop_);
    toolbar->addStretch();
    timeLabel_->setTextStyle(FluentTextStyle::Body1Strong);
    rangeLabel_->setTextStyle(FluentTextStyle::Caption1);
    rangeLabel_->setTone(FluentLabel::Tone::Secondary);
    auto* readout = new QVBoxLayout;
    readout->setSpacing(0);
    readout->addWidget(timeLabel_, 0, Qt::AlignRight);
    readout->addWidget(rangeLabel_, 0, Qt::AlignRight);
    toolbar->addLayout(readout);
    updateTimeLabels();

    setTabOrder(this, start);
    setTabOrder(start, back);
    setTabOrder(back, play_);
    setTabOrder(play_, forward);
    setTabOrder(forward, end);
    setTabOrder(end, speeds_);
    setTabOrder(speeds_, loop_);
    connect(start, &FluentButton::clicked, this, [this] { emit seekRequested(range_.first); });
    connect(end, &FluentButton::clicked, this, [this] { emit seekRequested(range_.last); });
    connect(back, &FluentButton::clicked, this, [this] { emit stepRequested(-1); });
    connect(forward, &FluentButton::clicked, this, [this] { emit stepRequested(1); });
    connect(play_, &FluentButton::clicked, this, &FluentTimeline::togglePlayback);
    connect(loop_, &FluentToggleButton::toggled, this, [this] { update(trackArea_->geometry()); });
    connect(loop_, &FluentToggleButton::clicked, this, &FluentTimeline::loopEnabledChanged);
    connect(speeds_, &FluentComboBox::activated, this,
            [this](const QModelIndex&) { emit speedChanged(speed()); });
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, [this] { update(); });
}

QVector<double> FluentTimeline::supportedSpeeds()
{
    return {speeds[0], speeds[1], speeds[2], speeds[3], speeds[4], speeds[5], speeds[6]};
}

double FluentTimeline::speed() const
{
    const int index = speeds_->currentIndex();
    const int presetCount = static_cast<int>(speeds.size());
    if (index == presetCount)
        return customSpeed_;
    return index >= 0 && index < presetCount ? speeds.at(index) : 1.0;
}

void FluentTimeline::setSpeed(double value)
{
    if (!std::isfinite(value) || value <= 0)
        return;
    const auto it = std::find(speeds.begin(), speeds.end(), value);
    if (it != speeds.end()) {
        speeds_->setCurrentIndex(static_cast<int>(it - speeds.begin()));
        return;
    }

    const QPointer<FluentTimeline> guard(this);
    if (value != customSpeed_) {
        customSpeed_ = value;
        auto options = speedLabels();
        options.append(QString::number(value, 'g', QLocale::FloatingPointShortest) + QLatin1Char('x'));
        speeds_->setItems(options);
    }
    if (guard && customSpeed_ == value)
        speeds_->setCurrentIndex(static_cast<int>(speeds.size()));
}

void FluentTimeline::setRange(qint64 first, qint64 last)
{
    const Range next = orderedRange(first, last, {0, std::numeric_limits<qint64>::max()});
    if (range_.first == next.first && range_.last == next.last)
        return;
    const bool fullLoop = loopRange_.first == range_.first && loopRange_.last == range_.last;
    range_ = next;
    loopRange_ = fullLoop ? next : orderedRange(loopRange_.first, loopRange_.last, next);
    currentTime_ = qBound(next.first, currentTime_, next.last);
    updateTimeLabels();
    update();
    setVisibleRange(next.first, next.last);
}

void FluentTimeline::setCurrentTime(qint64 time)
{
    const auto next = qBound(range_.first, time, range_.last);
    if (next == currentTime_)
        return;
    currentTime_ = next;
    const QPointer<FluentTimeline> guard(this);
    const auto text = formatTime(next);
    if (!guard || currentTime_ != next)
        return;
    timeLabel_->setText(text);
    update(trackArea_->geometry());
}

void FluentTimeline::setPlaying(bool playing)
{
    if (playing_ == playing)
        return;
    playing_ = playing;
    play_->setText(playing_ ? tr("Pause") : tr("Play"));
    play_->setAccessibleName(play_->text());
}

void FluentTimeline::togglePlayback()
{
    setPlaying(!playing_);
    if (playing_)
        emit playRequested();
    else
        emit pauseRequested();
}

bool FluentTimeline::isLoopEnabled() const { return loop_->isChecked(); }
void FluentTimeline::setLoopEnabled(bool enabled) { loop_->setChecked(enabled); }

void FluentTimeline::setLoopRange(qint64 first, qint64 last)
{
    loopRange_ = orderedRange(first, last, range_);
    update(trackArea_->geometry());
}

void FluentTimeline::setTimeFormatter(TimeFormatter formatter)
{
    formatter_ = std::move(formatter);
    updateTimeLabels();
    update(trackArea_->geometry());
}

QString FluentTimeline::formatTime(qint64 time) const
{
    if (formatter_)
        return formatter_(time);
    time = qMax<qint64>(0, time);
    return QStringLiteral("%1:%2.%3")
        .arg(time / 60000, 2, 10, QLatin1Char('0'))
        .arg(time / 1000 % 60, 2, 10, QLatin1Char('0'))
        .arg(time % 1000, 3, 10, QLatin1Char('0'));
}

void FluentTimeline::updateTimeLabels()
{
    timeLabel_->setText(formatTime(currentTime_));
    rangeLabel_->setText(QStringLiteral("%1 - %2").arg(formatTime(range_.first), formatTime(range_.last)));
}

void FluentTimeline::setVisibleRange(qint64 first, qint64 last)
{
    auto next = orderedRange(first, last, range_);
    if (next.first == next.last && range_.first != range_.last) {
        if (next.last == range_.last)
            --next.first;
        else
            ++next.last;
    }
    if (visible_.first == next.first && visible_.last == next.last)
        return;
    visible_ = next;
    tooltip_->hide();
    update(trackArea_->geometry());
    emit visibleRangeChanged(next.first, next.last);
}

QRectF FluentTimeline::trackRect() const
{
    // Activate a pending layout so coordinate mapping also works before show().
    layout()->activate();
    const int inset = space(S::S);
    auto bounds = QRectF(trackArea_->geometry()).adjusted(inset, 0, -inset, 0);
    bounds.setWidth(qMax<qreal>(1, bounds.width()));
    return bounds;
}

qreal FluentTimeline::positionForTime(qint64 time) const
{
    return trackX(visible_, trackRect(), qBound(range_.first, time, range_.last));
}

qint64 FluentTimeline::timeAtPosition(qreal x) const
{
    const auto bounds = trackRect();
    const auto span = visible_.last - visible_.first;
    const auto fraction = qBound<qreal>(0, (x - bounds.left()) / bounds.width(), 1);
    return visible_.first + roundedOffset(fraction * span, span);
}

void FluentTimeline::zoomAt(qreal factor, qreal x)
{
    const auto full = range_.last - range_.first;
    if (!(factor > 0) || !std::isfinite(factor) || !full)
        return;
    const auto bounds = trackRect();
    const qreal fraction = qBound<qreal>(0, (x - bounds.left()) / bounds.width(), 1);
    const qint64 span = qMax<qint64>(1, roundedOffset((visible_.last - visible_.first) / factor, full));
    const qint64 first = qBound(range_.first, timeAtPosition(x) - roundedOffset(fraction * span, span),
                                range_.last - span);
    setVisibleRange(first, first + span);
}

void FluentTimeline::panFrom(qint64 start, qreal pixels)
{
    const auto span = visible_.last - visible_.first;
    const auto delta = pixels / trackRect().width() * span;
    const auto limit = range_.last - span;
    const auto first = delta < 0 ? start - roundedOffset(-delta, start - range_.first)
                                 : start + roundedOffset(delta, limit - start);
    setVisibleRange(first, first + span);
}

void FluentTimeline::addMarker(const Marker& marker)
{
    if (marker.id.isEmpty())
        return;
    auto item = marker;
    item.time = qMax<qint64>(0, item.time);
    item.duration = qMax<qint64>(0, item.duration);
    if (item.id == pressedMarker_)
        pressedMarker_.clear();
    if (item.id == tooltipMarker_)
        tooltip_->hide();
    markers_.insert(item.id, item);
    markersDirty_ = true;
    update(trackArea_->geometry());
}

bool FluentTimeline::removeMarker(const QString& id)
{
    if (!markers_.remove(id))
        return false;
    if (id == pressedMarker_)
        pressedMarker_.clear();
    markersDirty_ = true;
    tooltip_->hide();
    update(trackArea_->geometry());
    return true;
}

void FluentTimeline::clearMarkers()
{
    markers_.clear();
    sortedMarkers_.clear();
    durations_.clear();
    markersDirty_ = false;
    pressedMarker_.clear();
    tooltip_->hide();
    update(trackArea_->geometry());
}

void FluentTimeline::rebuildMarkerIndex() const
{
    if (!markersDirty_)
        return;
    sortedMarkers_.clear();
    sortedMarkers_.reserve(markers_.size());
    for (const auto& marker : markers_)
        sortedMarkers_.append(marker);
    std::sort(sortedMarkers_.begin(), sortedMarkers_.end(), [](const Marker& a, const Marker& b) {
        return a.time == b.time ? a.id < b.id : a.time < b.time;
    });
    durations_.clear();
    qint64 furthest = 0;
    // A span covered by an earlier span cannot own any columns.
    for (int i = 0; i < sortedMarkers_.size(); ++i) {
        const auto& marker = sortedMarkers_.at(i);
        if (marker.duration) {
            const auto end = markerEnd(marker);
            if (end > furthest) {
                furthest = end;
                durations_.append({i, end});
            }
        }
    }
    markersDirty_ = false;
}

QRectF FluentTimeline::loopHandle(qint64 time, bool out) const
{
    const auto bounds = trackRect();
    const auto width = space(S::S);
    const auto height = space(S::M);
    const qreal x = positionForTime(time);
    return QRectF(out ? x : x - width, bounds.bottom() - height, width, height);
}

const FluentTimeline::Marker* FluentTimeline::markerAtPoint(const QPointF& point) const
{
    const auto bounds = trackRect();
    const auto y = bounds.center().y();
    const int gap = space(S::Xs);
    const qreal deviceScale = devicePixelRatioF();
    if (!bounds.adjusted(-gap, 0, gap, 0).contains(point))
        return nullptr;
    rebuildMarkerIndex();
    const auto columnAt = [&](qint64 time) { return qRound(trackX(visible_, bounds, time) * deviceScale); };
    if (qAbs(point.y() - y) < gap) {
        const auto first = std::lower_bound(sortedMarkers_.cbegin(), sortedMarkers_.cend(), visible_.first,
            [](const Marker& marker, qint64 value) { return marker.time < value; });
        const auto last = std::upper_bound(first, sortedMarkers_.cend(), visible_.last,
            [](qint64 value, const Marker& marker) { return value < marker.time; });
        const auto xFor = [&](const Marker& marker) { return trackX(visible_, bounds, marker.time); };
        const auto after = std::partition_point(first, last,
            [&](const Marker& marker) { return xFor(marker) < point.x(); });
        auto best = last;
        const auto consider = [&](QVector<Marker>::const_iterator candidate) {
            const int column = columnAt(candidate->time);
            const auto drawn = std::partition_point(first, candidate,
                [&](const Marker& marker) { return columnAt(marker.time) < column; });
            if (qAbs(point.x() - xFor(*drawn)) <= gap &&
                (best == last || qAbs(point.x() - xFor(*drawn)) < qAbs(point.x() - xFor(*best))))
                best = drawn;
            return drawn;
        };
        if (after != first)
            consider(after - 1);
        if (after != last && xFor(*consider(after)) < point.x()) {
            const int column = columnAt(after->time);
            const auto next = std::partition_point(after, last,
                [&](const Marker& marker) { return columnAt(marker.time) <= column; });
            if (next != last)
                consider(next);
        }
        if (best != last)
            return &*best;
    }

    // The first end past this column identifies the only possible owner,
    // including spans whose start is outside the viewport.
    if (point.x() >= bounds.left() && point.x() < bounds.right() && y <= point.y() &&
        point.y() <= y + gap + T::stroke(FluentStroke::Thicker)) {
        const int column = qFloor(point.x() * deviceScale);
        const auto duration = std::partition_point(durations_.cbegin(), durations_.cend(),
            [&](const Duration& item) {
                return columnAt(qBound(visible_.first, item.end, visible_.last)) <= column;
            });
        if (duration != durations_.cend()) {
            const auto& marker = sortedMarkers_.at(duration->markerIndex);
            if (marker.time < visible_.last && columnAt(qMax(marker.time, visible_.first)) <= column)
                return &marker;
        }
    }
    return nullptr;
}

QString FluentTimeline::markerAt(const QPointF& position) const
{
    const auto* marker = markerAtPoint(position);
    return marker ? marker->id : QString();
}

bool FluentTimeline::event(QEvent* event)
{
    switch (event->type()) {
    case QEvent::ToolTip: {
        const auto point = static_cast<QHelpEvent*>(event)->pos();
        const auto* marker = drag_ == Drag::None ? markerAtPoint(point) : nullptr;
        if (marker) {
            tooltipMarker_ = marker->id;
            tooltip_->setText(marker->label.isEmpty() ? formatTime(marker->time)
                : QStringLiteral("%1\n%2").arg(marker->label, formatTime(marker->time)));
            tooltip_->showNear(QRect(point, point));
            return true;
        }
        tooltip_->hide();
        break;
    }
    case QEvent::Leave:
        tooltip_->hide();
        break;
    case QEvent::Hide:
        tooltip_->hide();
        Q_FALLTHROUGH();
    case QEvent::UngrabMouse:
    {
        const bool scrubbing = drag_ == Drag::Scrub;
        const auto time = lastScrubTime_;
        drag_ = Drag::None;
        pressedMarker_.clear();
        const QPointer<FluentTimeline> guard(this);
        const bool handled = QWidget::event(event);
        if (guard && scrubbing)
            emit scrubFinished(time);
        return handled;
    }
    default:
        break;
    }
    return QWidget::event(event);
}

void FluentTimeline::paintEvent(QPaintEvent*)
{
    const auto& tokens = FluentTheme::instance().tokens();
    const auto bounds = trackRect();
    const auto span = visible_.last - visible_.first;
    const auto xFor = [&](qint64 time) { return trackX(visible_, bounds, time); };
    const auto inView = [this](qint64 time) { return time >= visible_.first && time <= visible_.last; };
    const auto panel = QRectF(trackArea_->geometry()).adjusted(0, 0, -1, -1);
    const auto radius = T::radius(FluentRadius::Medium);
    const auto accent = tokens.color(isEnabled() ? C::CompoundBrandBackground : C::NeutralStrokeDisabled);
    const auto grid = tokens.color(C::ChartGridStroke);
    const auto ink = tokens.color(isEnabled() ? C::ChartAxisForeground : C::NeutralForegroundDisabled);
    const auto font = T::font(FluentTextStyle::Caption1);
    const QFontMetricsF metrics(font);
    const int gap = space(S::Xs);
    const qreal y = bounds.center().y();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    Draw::roundedRect(p, panel, radius, tokens.color(C::NeutralBackground2), tokens.color(C::NeutralStroke2));

    if (loopRange_.first <= visible_.last && loopRange_.last >= visible_.first) {
        const qreal left = xFor(qMax(loopRange_.first, visible_.first));
        const qreal right = xFor(qMin(loopRange_.last, visible_.last));
        p.fillRect(QRectF(left, y - gap, right - left, bounds.bottom() - y),
                   tokens.color(isLoopEnabled() ? C::BrandSubtleBackground : C::NeutralBackground4));
    }

    p.setFont(font);
    p.setPen(grid);
    p.drawLine(QPointF(bounds.left(), y), QPointF(bounds.right(), y));
    const qreal labelWidth = qMax(metrics.horizontalAdvance(formatTime(visible_.first)),
                                  metrics.horizontalAdvance(formatTime(visible_.last)));
    const qint64 interval = tickInterval(span * (labelWidth + space(S::M)) / bounds.width());
    const qint64 padding = (interval - visible_.first % interval) % interval;
    if (padding <= span) {
        qreal labelEnd = bounds.left() - gap;
        for (qint64 time = visible_.first + padding; ; time += interval) {
            const qreal x = xFor(time);
            const QString label = formatTime(time);
            const qreal width = metrics.horizontalAdvance(label);
            const qreal labelX = qMax(bounds.left(), qMin(bounds.right() - width, x - width / 2));
            p.setPen(grid);
            p.drawLine(QPointF(x, y - gap), QPointF(x, y + gap));
            if (labelX >= labelEnd + gap && labelX + width <= bounds.right()) {
                p.setPen(ink);
                p.drawText(QPointF(labelX, bounds.top() + gap + metrics.ascent()), label);
                labelEnd = labelX + width;
            }
            if (interval > visible_.last - time)
                break;
        }
    }

    rebuildMarkerIndex();
    const auto markerColor = [&](const Marker& marker) {
        return isEnabled() && marker.color.isValid() ? marker.color : accent;
    };
    const qreal deviceScale = devicePixelRatioF();
    p.save();
    p.setClipRect(bounds.adjusted(-gap, 0, gap, 0));
    auto duration = std::upper_bound(durations_.cbegin(), durations_.cend(), visible_.first,
        [](qint64 value, const Duration& item) { return value < item.end; });
    // The earliest covering span owns each column, matching hit testing.
    int coveredThrough = qRound(bounds.left() * deviceScale);
    const int finalColumn = qRound(bounds.right() * deviceScale);
    for (; duration != durations_.cend(); ++duration) {
        const auto& marker = sortedMarkers_.at(duration->markerIndex);
        if (marker.time > visible_.last)
            break;
        const int last = qRound(xFor(qMin(duration->end, visible_.last)) * deviceScale);
        if (last <= coveredThrough)
            continue;
        const int first = qMax(coveredThrough, qRound(xFor(qMax(marker.time, visible_.first)) * deviceScale));
        if (first < last)
            p.fillRect(QRectF(first / deviceScale, y + gap, (last - first) / deviceScale,
                             T::stroke(FluentStroke::Thicker)), markerColor(marker));
        coveredThrough = last;
        if (coveredThrough == finalColumn)
            break;
    }

    auto marker = std::lower_bound(sortedMarkers_.cbegin(), sortedMarkers_.cend(), visible_.first,
        [](const Marker& item, qint64 value) { return item.time < value; });
    int column = -1;
    p.setPen(Qt::NoPen);
    for (; marker != sortedMarkers_.cend() && marker->time <= visible_.last; ++marker) {
        const qreal x = xFor(marker->time);
        const int pixel = qRound(x * deviceScale);
        if (pixel == column)
            continue;
        column = pixel;
        p.setBrush(markerColor(*marker));
        p.drawEllipse(QPointF(x, y), gap / 2.0, gap / 2.0);
    }
    p.restore();

    const auto handleColor = isLoopEnabled() ? accent : tokens.color(C::NeutralStrokeAccessible);
    if (inView(loopRange_.first))
        Draw::roundedRect(p, loopHandle(loopRange_.first, false), T::radius(FluentRadius::Small), handleColor);
    if (inView(loopRange_.last))
        Draw::roundedRect(p, loopHandle(loopRange_.last, true), T::radius(FluentRadius::Small), handleColor);
    if (inView(currentTime_)) {
        const auto x = xFor(currentTime_);
        const auto top = bounds.top() + metrics.height() + gap;
        p.setPen(QPen(accent, T::stroke(FluentStroke::Thick)));
        p.drawLine(QPointF(x, top), QPointF(x, bounds.bottom() - gap));
        p.setPen(Qt::NoPen);
        p.setBrush(accent);
        const QPointF cap[] = {{x - gap, top}, {x + gap, top}, {x, top + gap}};
        p.drawPolygon(cap, 3);
    }
    if (control_->focusVisible())
        Draw::focusRing(p, panel, radius, tokens);
}

void FluentTimeline::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Space:
        if (!event->isAutoRepeat())
            togglePlayback();
        break;
    case Qt::Key_Left: emit stepRequested(-1); break;
    case Qt::Key_Right: emit stepRequested(1); break;
    case Qt::Key_Home: emit seekRequested(range_.first); break;
    case Qt::Key_End: emit seekRequested(range_.last); break;
    default:
        QWidget::keyPressEvent(event);
        return;
    }
    event->accept();
}

void FluentTimeline::mousePressEvent(QMouseEvent* event)
{
    if (drag_ != Drag::None) {
        event->ignore();
        return;
    }
    const auto point = event->localPos();
    const auto bounds = trackRect();
    if (!QRectF(trackArea_->geometry()).contains(point)) {
        QWidget::mousePressEvent(event);
        return;
    }
    const bool pan = event->button() == Qt::MiddleButton ||
        (event->button() == Qt::LeftButton && event->modifiers().testFlag(Qt::ShiftModifier));
    if (!pan && event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    setFocus(Qt::MouseFocusReason);
    tooltip_->hide();
    pressPosition_ = point;
    dragButton_ = event->button();
    const auto onHandle = [&](qint64 time, bool out) {
        return time >= visible_.first && time <= visible_.last && loopHandle(time, out).contains(point);
    };
    if (pan) {
        drag_ = Drag::Pan;
        pressTime_ = visible_.first;
    } else if (onHandle(loopRange_.first, false)) {
        drag_ = Drag::LoopIn;
        pressTime_ = loopRange_.first;
    } else if (onHandle(loopRange_.last, true)) {
        drag_ = Drag::LoopOut;
        pressTime_ = loopRange_.last;
    } else if (const auto* marker = markerAtPoint(point)) {
        drag_ = Drag::Marker;
        pressedMarker_ = marker->id;
        pressTime_ = qBound(range_.first, marker->time, range_.last);
    } else {
        drag_ = Drag::Scrub;
        lastScrubTime_ = timeAtPosition(qBound(bounds.left(), point.x(), bounds.right()));
        emit seekRequested(lastScrubTime_);
    }
    event->accept();
}

void FluentTimeline::moveDrag(const QPointF& point)
{
    if (drag_ == Drag::Marker &&
        (point - pressPosition_).manhattanLength() >= QApplication::startDragDistance()) {
        drag_ = Drag::Scrub;
        lastScrubTime_ = -1;
    }
    if (drag_ == Drag::Scrub) {
        const auto time = timeAtPosition(point.x());
        if (time != lastScrubTime_) {
            lastScrubTime_ = time;
            emit seekRequested(time);
        }
    } else if (drag_ == Drag::LoopIn || drag_ == Drag::LoopOut) {
        const auto time = timeAtPosition(positionForTime(pressTime_) + point.x() - pressPosition_.x());
        const auto first = drag_ == Drag::LoopIn ? qMin(time, loopRange_.last) : loopRange_.first;
        const auto last = drag_ == Drag::LoopOut ? qMax(time, loopRange_.first) : loopRange_.last;
        if (first != loopRange_.first || last != loopRange_.last) {
            setLoopRange(first, last);
            emit loopRangeChanged(first, last);
        }
    } else if (drag_ == Drag::Pan) {
        panFrom(pressTime_, pressPosition_.x() - point.x());
    }
}

void FluentTimeline::mouseMoveEvent(QMouseEvent* event)
{
    if (drag_ != Drag::None) {
        moveDrag(event->localPos());
        event->accept();
    } else {
        if (tooltip_->isVisible() && markerAt(event->localPos()) != tooltipMarker_)
            tooltip_->hide();
        QWidget::mouseMoveEvent(event);
    }
}

void FluentTimeline::mouseReleaseEvent(QMouseEvent* event)
{
    if (drag_ == Drag::None || event->button() != dragButton_) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    event->accept();
    const QPointer<FluentTimeline> guard(this);
    moveDrag(event->localPos());
    if (!guard)
        return;
    const auto completed = drag_;
    drag_ = Drag::None;
    const auto id = std::exchange(pressedMarker_, QString());
    if (completed == Drag::Marker && !id.isEmpty() && markerAt(event->localPos()) == id) {
        emit seekRequested(qBound(range_.first, pressTime_, range_.last));
        if (guard)
            emit markerClicked(id);
    } else if (completed == Drag::Scrub) {
        emit scrubFinished(lastScrubTime_);
    }
}

void FluentTimeline::wheelEvent(QWheelEvent* event)
{
    if (!QRectF(trackArea_->geometry()).contains(event->posF())) {
        QWidget::wheelEvent(event);
        return;
    }
    const auto delta = event->angleDelta();
    const auto pixels = event->pixelDelta();
    if (event->modifiers().testFlag(Qt::ControlModifier)) {
        const qreal steps = delta.y() ? delta.y() / 120.0 : pixels.y() / 40.0;
        if (!steps) {
            QWidget::wheelEvent(event);
            return;
        }
        zoomAt(std::pow(2.0, steps / 4.0), event->posF().x());
    } else if (visible_.last - visible_.first < range_.last - range_.first) {
        if (!pixels.isNull())
            panFrom(visible_.first, -(pixels.x() ? pixels.x() : pixels.y()));
        else
            panFrom(visible_.first, -(delta.x() ? delta.x() : delta.y()) * trackRect().width() / 960.0);
    } else {
        QWidget::wheelEvent(event);
        return;
    }
    event->accept();
}

}} // namespace vizkit::fluent
