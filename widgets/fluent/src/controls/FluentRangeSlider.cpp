#include <vizkit/fluent/FluentRangeSlider.h>
#include <vizkit/fluent/FluentControl.h>

#include "ControlPainting.h"
#include <QAccessibleWidget>
#include <QKeyEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPointer>
#include <utility>

namespace vizkit { namespace fluent {
using namespace detail;

namespace {

class RangeHandle : public QWidget
{
    Q_OBJECT

public:
    RangeHandle(FluentRangeSlider* slider, bool upper)
        : QWidget(slider), slider(slider), upper(upper) {}

    FluentRangeSlider* const slider;
    const bool upper;
};

#ifndef QT_NO_ACCESSIBILITY
class AccessibleRangeHandle : public QAccessibleWidget, public QAccessibleValueInterface
{
public:
    explicit AccessibleRangeHandle(RangeHandle* handle)
        : QAccessibleWidget(handle, QAccessible::Slider), handle_(handle) {}

    void* interface_cast(QAccessible::InterfaceType type) override
    {
        if (type == QAccessible::ValueInterface)
            return static_cast<QAccessibleValueInterface*>(this);
        return QAccessibleWidget::interface_cast(type);
    }

    QVariant currentValue() const override
    {
        const auto* slider = handle_->slider;
        return handle_->upper ? slider->upperValue() : slider->lowerValue();
    }

    void setCurrentValue(const QVariant& value) override
    {
        bool ok = false;
        const int endpoint = value.toInt(&ok);
        if (!ok || !handle_->isEnabled())
            return;
        if (handle_->upper)
            handle_->slider->setUpperValue(endpoint);
        else
            handle_->slider->setLowerValue(endpoint);
    }

    QVariant minimumValue() const override
    {
        const auto* slider = handle_->slider;
        return handle_->upper ? slider->lowerValue() + slider->minimumGap() : slider->minimum();
    }

    QVariant maximumValue() const override
    {
        const auto* slider = handle_->slider;
        return handle_->upper ? slider->maximum() : slider->upperValue() - slider->minimumGap();
    }

    QVariant minimumStepSize() const override { return handle_->slider->singleStep(); }

private:
    RangeHandle* const handle_;
};

QAccessibleInterface* accessibleRangeHandle(const QString& name, QObject* object)
{
    if (name == QLatin1String(RangeHandle::staticMetaObject.className()))
        return new AccessibleRangeHandle(static_cast<RangeHandle*>(object));
    return nullptr;
}

void notifyAccessibleValue(QWidget* handle, int value)
{
    QAccessibleValueChangeEvent event(handle, value);
    QAccessible::updateAccessibility(&event);
}
#endif

} // namespace

FluentRangeSlider::FluentRangeSlider(QWidget* parent)
    : QWidget(parent), lowerHandle_(new RangeHandle(this, false)), upperHandle_(new RangeHandle(this, true)),
      control_(new FluentControl(this))
{
#ifndef QT_NO_ACCESSIBILITY
    static const bool factoryInstalled = [] {
        QAccessible::installFactory(accessibleRangeHandle);
        return true;
    }();
    Q_UNUSED(factoryInstalled);
#endif
    setAccessibleName(tr("Range slider"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    lowerHandle_->setAccessibleName(tr("Lower value"));
    upperHandle_->setAccessibleName(tr("Upper value"));
    for (auto* handle : {lowerHandle_, upperHandle_}) {
        handle->setFocusPolicy(Qt::StrongFocus);
        handle->setAttribute(Qt::WA_TransparentForMouseEvents);
        handle->installEventFilter(this);
    }
    lowerControl_ = new FluentControl(lowerHandle_);
    upperControl_ = new FluentControl(upperHandle_);
    setFocusProxy(lowerHandle_);
    setTabOrder(lowerHandle_, upperHandle_);
    applyValues(lower_, upper_);
}

void FluentRangeSlider::setRange(int minimum, int maximum)
{
    minimum_ = minimum;
    maximum_ = qMax(minimum, maximum);
    setMinimumGap(minimumGap_);
}

void FluentRangeSlider::setSingleStep(int step)
{
    step_ = qMax(1, step);
    update();
}

void FluentRangeSlider::setMinimumGap(int gap)
{
    minimumGap_ = int(qBound<qint64>(0, gap, qint64(maximum_) - minimum_));
    setValues(lower_, upper_);
}

void FluentRangeSlider::setLowerValue(int lower)
{
    moveHandle(false, lower);
}

void FluentRangeSlider::setUpperValue(int upper)
{
    moveHandle(true, upper);
}

void FluentRangeSlider::setValues(int lower, int upper)
{
    lower = qBound(minimum_, lower, maximum_ - minimumGap_);
    upper = qBound(lower + minimumGap_, upper, maximum_);
    applyValues(lower, upper);
}

void FluentRangeSlider::moveHandle(bool upper, qint64 value)
{
    if (upper)
        applyValues(lower_, int(qBound<qint64>(lower_ + minimumGap_, value, maximum_)));
    else
        applyValues(int(qBound<qint64>(minimum_, value, upper_ - minimumGap_)), upper_);
}

void FluentRangeSlider::applyValues(int lower, int upper)
{
    const bool changed = lower_ != lower || upper_ != upper;
    if (changed)
        ++valueRevision_;
    const auto revision = valueRevision_;
    lower_ = lower;
    upper_ = upper;
    placeHandles();
    update();
    if (!changed)
        return;

    const QPointer<FluentRangeSlider> guard(this);
    // A nested update owns the remaining notifications, including a pending endpoint.
    if (notifiedLower_ != lower) {
        notifiedLower_ = lower;
        emit lowerValueChanged(lower);
#ifndef QT_NO_ACCESSIBILITY
        if (guard && lower_ == lower)
            notifyAccessibleValue(lowerHandle_, lower);
#endif
        if (!guard || revision != valueRevision_)
            return;
    }
    if (notifiedUpper_ != upper) {
        notifiedUpper_ = upper;
        emit upperValueChanged(upper);
#ifndef QT_NO_ACCESSIBILITY
        if (guard && upper_ == upper)
            notifyAccessibleValue(upperHandle_, upper);
#endif
        if (!guard || revision != valueRevision_)
            return;
    }
    emit rangeChanged(lower, upper);
}

void FluentRangeSlider::setTickInterval(int interval)
{
    tickInterval_ = qMax(0, interval);
    update();
}

void FluentRangeSlider::setTickPosition(QSlider::TickPosition position)
{
    tickPosition_ = position;
    update();
}

void FluentRangeSlider::setValueLabelsVisible(bool visible)
{
    if (labelsVisible_ == visible)
        return;
    labelsVisible_ = visible;
    placeHandles();
    updateGeometry();
    update();
}

void FluentRangeSlider::setLabelFormatter(LabelFormatter formatter)
{
    formatter_ = std::move(formatter);
    update();
}

void FluentRangeSlider::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    placeHandles();
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

QSize FluentRangeSlider::sizeHint() const
{
    return QSize(T::sliderLength(), minimumSizeHint().height());
}

QSize FluentRangeSlider::minimumSizeHint() const
{
    return QSize(T::minimumFieldWidth(), T::controlHeight(size_) + labelHeight());
}

int FluentRangeSlider::labelHeight() const
{
    return labelsVisible_ ? T::typography(FluentTextStyle::Caption1).lineHeight + space(S::Xs) : 0;
}

int FluentRangeSlider::handleDiameter() const
{
    return T::controlHeight(size_) - 2 * space(S::Sn);
}

qreal FluentRangeSlider::availableWidth() const
{
    return qMax(0, width() - handleDiameter() - 2 * space(S::Xxs));
}

qreal FluentRangeSlider::trackY() const
{
    return (height() + labelHeight()) / 2.0;
}

qreal FluentRangeSlider::position(int value) const
{
    qreal fraction = minimum_ == maximum_ ? 0.0 : qreal(qint64(value) - minimum_) / qreal(qint64(maximum_) - minimum_);
    if (layoutDirection() == Qt::RightToLeft)
        fraction = 1.0 - fraction;
    return handleDiameter() / 2.0 + space(S::Xxs) + fraction * availableWidth();
}

QRectF FluentRangeSlider::handleRect(int value) const
{
    const int diameter = handleDiameter();
    return QRectF(position(value) - diameter / 2.0, trackY() - diameter / 2.0, diameter, diameter);
}

qint64 FluentRangeSlider::deltaForPixels(qreal pixels) const
{
    const auto span = qint64(maximum_) - minimum_;
    if (span == 0 || availableWidth() == 0)
        return 0;
    const qreal fraction = qBound(-1.0, pixels / availableWidth(), 1.0);
    const auto delta = qAbs(fraction) == 1.0 ? qRound64(fraction * qreal(span)) :
                       qRound64(fraction * qreal(span) / step_) * step_;
    return layoutDirection() == Qt::RightToLeft ? -delta : delta;
}

qint64 FluentRangeSlider::draggedValue(int initial, qreal pixels) const
{
    if (availableWidth() == 0 || pixels == 0)
        return initial;
    const auto target = position(initial) + pixels;
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    if (target <= position(rtl ? maximum_ : minimum_) + 0.5)
        return rtl ? maximum_ : minimum_;
    if (target >= position(rtl ? minimum_ : maximum_) - 0.5)
        return rtl ? minimum_ : maximum_;
    return initial + deltaForPixels(pixels);
}

void FluentRangeSlider::placeHandles()
{
    lowerHandle_->setGeometry(handleRect(lower_).toAlignedRect());
    upperHandle_->setGeometry(handleRect(upper_).toAlignedRect());
}

void FluentRangeSlider::paintTicks(QPainter& painter, const QRectF& track) const
{
    if (tickPosition_ == QSlider::NoTicks)
        return;
    const auto span = qint64(maximum_) - minimum_;
    const int interval = tickInterval_ > 0 ? tickInterval_ : step_;
    const auto maxTicks = qMax(1, int(availableWidth()) / space(S::Xs));
    const auto stride = interval * qMax<qint64>(1, (span / interval + maxTicks - 1) / maxTicks);
    const auto gap = space(S::Xs);
    const auto length = space(S::Xxs);
    const auto draw = [&](int value) {
        const qreal x = position(value);
        if (tickPosition_ & QSlider::TicksAbove)
            painter.drawLine(QPointF(x, track.top() - gap), QPointF(x, track.top() - gap - length));
        if (tickPosition_ & QSlider::TicksBelow)
            painter.drawLine(QPointF(x, track.bottom() + gap), QPointF(x, track.bottom() + gap + length));
    };
    painter.setPen(foreground(this, C::NeutralStrokeAccessible));
    for (qint64 value = minimum_; value < maximum_; value += stride)
        draw(int(value));
    draw(maximum_);
}

void FluentRangeSlider::paintLabels(QPainter& painter, qreal lowerX, qreal upperX) const
{
    if (!labelsVisible_)
        return;
    painter.setFont(T::font(FluentTextStyle::Caption1));
    painter.setPen(foreground(this));
    const QFontMetrics metrics(painter.font());
    const auto rectFor = [&](int value, qreal x) {
        const auto label = formatter_ ? formatter_(value) : locale().toString(value);
        const int wide = qMin(width(), metrics.horizontalAdvance(label) + 2 * space(S::Xs));
        return qMakePair(label, QRectF(qBound(0.0, x - wide / 2.0, qreal(width() - wide)), 0, wide, labelHeight()));
    };
    auto left = rectFor(lower_, lowerX);
    const auto drawLabel = [&](const QPair<QString, QRectF>& label) {
        painter.drawText(label.second, Qt::AlignCenter, Draw::elide(metrics, label.first, label.second.width()));
    };
    if (lower_ == upper_) {
        drawLabel(left);
        return;
    }
    auto right = rectFor(upper_, upperX);
    if (layoutDirection() == Qt::RightToLeft)
        qSwap(left, right);
    if (left.second.intersects(right.second)) {
        const qreal gap = space(S::Xxs);
        const qreal available = qMax(0.0, width() - gap);
        const qreal leftWidth = qMin(left.second.width(), available - qMin(right.second.width(), available / 2));
        const qreal rightWidth = qMin(right.second.width(), available - leftWidth);
        const qreal middle = qBound(leftWidth, (lowerX + upperX - gap) / 2,
                                    qMax(leftWidth, available - rightWidth));
        left.second.setWidth(leftWidth);
        left.second.moveRight(middle);
        right.second.setWidth(rightWidth);
        right.second.moveLeft(middle + gap);
    }
    drawLabel(left);
    drawLabel(right);
}

void FluentRangeSlider::paintEvent(QPaintEvent*)
{
    const auto lower = handleRect(lower_);
    const auto upper = handleRect(upper_);
    const qreal lowerX = lower.center().x();
    const qreal upperX = upper.center().x();
    const qreal thickness = T::stroke(FluentStroke::Thicker);
    const qreal half = thickness / 2.0;
    const qreal y = trackY() - half;
    const auto stroke = color(isEnabled() ? C::NeutralStroke1 : C::NeutralStrokeDisabled);
    const auto brand = foreground(this, drag_ != Drag::None ? C::CompoundBrandBackgroundPressed :
                                  control_->hovered() ? C::CompoundBrandBackgroundHover : C::CompoundBrandBackground);
    QPainter painter(this);
    const QRectF track(qMin(position(minimum_), position(maximum_)), y, availableWidth(), thickness);
    paintTicks(painter, track);
    Draw::roundedRect(painter, track, half, stroke);
    Draw::roundedRect(painter, QRectF(qMin(lowerX, upperX), y, qAbs(upperX - lowerX), thickness), half, brand);

    const auto drawHandle = [&](const QRectF& bounds, bool focus, bool pressed) {
        const int pad = space(pressed && size_ != FluentSize::Small ? S::S : S::Xs);
        const qreal radius = bounds.width() / 2.0;
        Draw::roundedRect(painter, bounds, radius,
                          color(isEnabled() ? C::NeutralBackground1 : C::NeutralBackgroundDisabled), stroke);
        Draw::roundedRect(painter, bounds.adjusted(pad, pad, -pad, -pad), radius, brand);
        if (focus) {
            const int inset = space(S::Xxs);
            Draw::focusRing(painter, bounds.adjusted(-inset, -inset, inset, inset), radius + inset, tokens());
        }
    };
    if (lowerHandle_->hasFocus()) {
        drawHandle(upper, false, drag_ == Drag::Upper);
        drawHandle(lower, lowerControl_->focusVisible(), drag_ == Drag::Lower);
    } else {
        drawHandle(lower, false, drag_ == Drag::Lower);
        drawHandle(upper, upperControl_->focusVisible(), drag_ == Drag::Upper);
    }
    paintLabels(painter, lowerX, upperX);
}

bool FluentRangeSlider::event(QEvent* event)
{
    if (event->type() == QEvent::Resize || event->type() == QEvent::LayoutDirectionChange)
        placeHandles();
    else if (event->type() == QEvent::UngrabMouse || event->type() == QEvent::Hide) {
        drag_ = Drag::None;
        update();
    }
    return QWidget::event(event);
}

bool FluentRangeSlider::eventFilter(QObject* watched, QEvent* event)
{
    const bool upper = watched == upperHandle_;
    if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)
        update();
    if (event->type() == QEvent::KeyPress) {
        const auto key = static_cast<QKeyEvent*>(event)->key();
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        const int value = upper ? upper_ : lower_;
        switch (key) {
        case Qt::Key_Left: moveHandle(upper, qint64(value) + (rtl ? step_ : -step_)); return true;
        case Qt::Key_Right: moveHandle(upper, qint64(value) + (rtl ? -step_ : step_)); return true;
        case Qt::Key_Up: moveHandle(upper, qint64(value) + step_); return true;
        case Qt::Key_Down: moveHandle(upper, qint64(value) - step_); return true;
        case Qt::Key_Home: moveHandle(upper, minimum_); return true;
        case Qt::Key_End: moveHandle(upper, maximum_); return true;
        default: break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void FluentRangeSlider::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    event->accept();
    const QPointer<FluentRangeSlider> guard(this);
    const auto point = event->localPos();
    const auto lower = handleRect(lower_);
    const auto upper = handleRect(upper_);
    const auto left = qMin(lower.center().x(), upper.center().x());
    const auto right = qMax(lower.center().x(), upper.center().x());
    const bool onLower = lower.contains(point);
    const bool onUpper = upper.contains(point);
    dragX_ = point.x();
    dragLower_ = lower_;
    dragUpper_ = upper_;

    if (onLower && onUpper && lower_ == upper_) {
        drag_ = Drag::Overlap;
    } else if (!onLower && !onUpper && point.x() > left && point.x() < right &&
               qAbs(point.y() - trackY()) <= handleDiameter() / 2.0) {
        drag_ = Drag::Range;
    } else {
        const bool useUpper = onUpper != onLower ? onUpper :
                              qAbs(point.x() - upper.center().x()) < qAbs(point.x() - lower.center().x());
        drag_ = useUpper ? Drag::Upper : Drag::Lower;
        (useUpper ? upperHandle_ : lowerHandle_)->setFocus(Qt::MouseFocusReason);
        if (!guard)
            return;
        if (!onLower && !onUpper) {
            const auto value = useUpper ? upper_ : lower_;
            moveHandle(useUpper, draggedValue(value, point.x() - position(value)));
            if (!guard)
                return;
            dragLower_ = lower_;
            dragUpper_ = upper_;
        }
    }
    update();
}

void FluentRangeSlider::mouseMoveEvent(QMouseEvent* event)
{
    if (drag_ == Drag::None || !event->buttons().testFlag(Qt::LeftButton))
        return;
    event->accept();
    const auto pixels = event->localPos().x() - dragX_;
    const auto target = draggedValue(dragLower_, pixels);
    if (drag_ == Drag::Overlap && target != dragLower_) {
        drag_ = target > dragLower_ ? Drag::Upper : Drag::Lower;
        const QPointer<FluentRangeSlider> guard(this);
        (drag_ == Drag::Upper ? upperHandle_ : lowerHandle_)->setFocus(Qt::MouseFocusReason);
        if (!guard)
            return;
    }
    if (drag_ == Drag::Range) {
        const auto delta = deltaForPixels(pixels);
        const auto limited = qBound(qint64(minimum_) - dragLower_, delta, qint64(maximum_) - dragUpper_);
        setValues(int(dragLower_ + limited), int(dragUpper_ + limited));
    } else if (drag_ == Drag::Upper) {
        moveHandle(true, draggedValue(dragUpper_, pixels));
    } else if (drag_ == Drag::Lower) {
        moveHandle(false, target);
    }
}

void FluentRangeSlider::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && drag_ != Drag::None) {
        event->accept();
        const QPointer<FluentRangeSlider> guard(this);
        if (drag_ == Drag::Overlap)
            lowerHandle_->setFocus(Qt::MouseFocusReason);
        if (!guard)
            return;
        drag_ = Drag::None;
        update();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

}} // namespace vizkit::fluent

#include "FluentRangeSlider.moc"
