#include <vizkit/fluent/FluentProgressBar.h>
#include <vizkit/fluent/FluentProgressRing.h>
#include <vizkit/fluent/FluentSpinner.h>
#include <vizkit/fluent/FluentAnimation.h>
#include <vizkit/fluent/FluentControl.h>

#include "ControlPainting.h"
#include "StatusColors.h"
namespace vizkit { namespace fluent {
using namespace detail;

FluentProgressBar::FluentProgressBar(QWidget* parent)
    : QProgressBar(parent), motion_(new FluentAnimation(this))
{
    new FluentControl(this);
    setFont(T::font(FluentTextStyle::Caption1));
    setTextVisible(false);
    connect(motion_, &FluentAnimation::valueChanged, this, [this] { update(); });
    connect(&FluentTheme::instance(), &FluentTheme::reduceMotionChanged, this, [this] { update(); });
}

void FluentProgressBar::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

void FluentProgressBar::setStatus(FluentStatus status)
{
    if (status_ == status)
        return;
    status_ = status;
    update();
    emit statusChanged(status);
}

bool FluentProgressBar::isIndeterminate() const { return minimum() == 0 && maximum() == 0; }

void FluentProgressBar::setIndeterminate(bool enabled)
{
    if (enabled == isIndeterminate())
        return;
    if (enabled) {
        savedMinimum_ = minimum();
        savedMaximum_ = maximum();
        setRange(0, 0);
    } else {
        setRange(savedMinimum_, savedMaximum_);
    }
}

QSize FluentProgressBar::sizeHint() const
{
    const int breadth = T::controlHeight(size_);
    const int length = T::sliderLength();
    return orientation() == Qt::Horizontal ? QSize(length, breadth) : QSize(breadth, length);
}

QSize FluentProgressBar::minimumSizeHint() const
{
    const int breadth = T::controlHeight(size_);
    return orientation() == Qt::Horizontal ? QSize(breadth * 2, breadth) : QSize(breadth, breadth * 2);
}

void FluentProgressBar::syncMotion()
{
    const bool animated = isIndeterminate() && isVisible() && isEnabled() && !FluentTheme::instance().reduceMotion();
    if (animated && !motion_->isRunning())
        motion_->repeat(T::busyCycleDuration());
    else if (!animated)
        motion_->stop();
}

void FluentProgressBar::hideEvent(QHideEvent* event)
{
    motion_->stop();
    QProgressBar::hideEvent(event);
}

qreal FluentProgressBar::fraction() const
{
    if (value() < minimum())
        return 0;
    const auto range = qint64(maximum()) - minimum();
    return range > 0 ? qreal(qint64(value()) - minimum()) / qreal(range) : qreal(1);
}

qreal FluentProgressBar::phase() const { return motion_->isRunning() ? motion_->value() : 0; }

QColor FluentProgressBar::activeColor() const
{
    auto ink = statusInk(status_);
    if (status_ == FluentStatus::Brand)
        ink = C::CompoundBrandBackground;
    return foreground(this, ink);
}

void FluentProgressBar::paintEvent(QPaintEvent*)
{
    syncMotion();
    QPainter p(this);
    paintProgress(p);
}

void FluentProgressBar::paintProgress(QPainter& p)
{
    p.save();
    const bool vertical = orientation() == Qt::Vertical;
    if (vertical) {
        p.translate(0, height());
        p.rotate(-90);
    }
    const int length = vertical ? height() : width();
    const int breadth = vertical ? width() : height();
    const int thickness = T::progressThickness(size_);
    const bool labeled = isTextVisible() && !text().isEmpty() && !isIndeterminate();
    const int labelHeight = labeled ? fontMetrics().height() + space(S::Xs) : 0;
    const qreal top = qMax(labelHeight, (breadth + labelHeight - thickness) / 2);
    const QRectF track(0, top, length, thickness);
    const auto radius = thickness / 2.0;
    Draw::roundedRect(p, track, radius, color(C::NeutralStroke2));
    const bool reversed = invertedAppearance() != (!vertical && layoutDirection() == Qt::RightToLeft);
    qreal start = 0;
    qreal end = fraction();
    if (isIndeterminate()) {
        const qreal segment = 0.28;
        start = motion_->isRunning() ? (1 + segment) * phase() - segment : 0.09;
        end = qMin(qreal(1), start + segment);
        start = qMax(qreal(0), start);
    }
    if (reversed) {
        const qreal left = 1 - end;
        end = 1 - start;
        start = left;
    }
    Draw::roundedRect(p, QRectF(start * length, top, (end - start) * length, thickness), radius, activeColor());
    if (labeled) {
        p.setFont(font());
        p.setPen(foreground(this));
        const QRect name(0, qRound(top) - labelHeight, length, labelHeight);
        if (vertical && textDirection() == TopToBottom) {
            p.translate(length, 2 * name.top() + name.height());
            p.rotate(180);
        }
        p.drawText(name, Qt::AlignCenter, text());
    }
    p.restore();
}

FluentProgressRing::FluentProgressRing(QWidget* parent) : FluentProgressBar(parent)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize FluentProgressRing::sizeHint() const
{
    const int edge = T::controlHeight(controlSize());
    return QSize(edge, edge);
}

QSize FluentProgressRing::minimumSizeHint() const { return sizeHint(); }

void FluentProgressRing::paintProgress(QPainter& p)
{
    const int edge = qMin(qMin(width(), height()), T::controlHeight(controlSize()));
    const auto bounds = Draw::centered(rect(), QSizeF(edge, edge));
    const int thickness = T::progressThickness(controlSize());
    const qreal inset = thickness / 2.0;
    const auto track = bounds.adjusted(inset, inset, -inset, -inset);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(color(C::NeutralStroke2), thickness));
    p.drawEllipse(track);
    if (isIndeterminate()) {
        busyArc(p, bounds, activeColor(), thickness, phase());
    } else if (fraction() > 0) {
        p.setPen(QPen(activeColor(), thickness, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(track, 90 * 16, qRound((invertedAppearance() ? 360 : -360) * 16 * fraction()));
    }
    if (isTextVisible() && !isIndeterminate()) {
        p.setPen(foreground(this));
        p.setFont(T::font(FluentTextStyle::Caption2));
        p.drawText(bounds, Qt::AlignCenter, Draw::elide(p.fontMetrics(), text(), edge - 2 * thickness));
    }
}

FluentSpinner::FluentSpinner(QWidget* parent) : FluentProgressRing(parent)
{
    setIndeterminate(true);
}

}} // namespace vizkit::fluent
