#include <vizkit/fluent/FluentCheckBox.h>
#include <vizkit/fluent/FluentRadioButton.h>
#include <vizkit/fluent/FluentSwitch.h>
#include <vizkit/fluent/FluentSlider.h>
#include <vizkit/fluent/FluentAnimation.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentToolTip.h>

#include "ControlPainting.h"
#include <QProxyStyle>
#include <QStyleOptionSlider>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

int switchWidth(FluentSize size)
{
    return T::controlHeight(size) + space(S::Xs);
}

int selectionTextFlags(const QWidget& widget)
{
    return QStyle::visualAlignment(widget.layoutDirection(), Qt::AlignLeft) |
           Qt::AlignVCenter | Qt::TextWordWrap | Qt::TextShowMnemonic;
}

int selectionHeight(const QAbstractButton& button, FluentSize size, int indicator, int width)
{
    const int labelWidth = qMax(1, width - indicator - 2 * space(S::Xs) - space(S::Sn));
    const int textHeight = button.fontMetrics().boundingRect(QRect(0, 0, labelWidth, 0),
                          selectionTextFlags(button), button.text()).height();
    return qMax(T::controlHeight(size), textHeight + 2 * space(S::Xs));
}

QSize selectionSize(const QAbstractButton& button, FluentSize size, int indicator, bool minimum)
{
    const int labelWidth = minimum ? button.fontMetrics().horizontalAdvance(QLatin1Char('M'))
                                   : button.fontMetrics().horizontalAdvance(buttonCaption(button.text()));
    const int width = indicator + 2 * space(S::Xs) + (button.text().isEmpty() ? 0 : space(S::Sn) + labelWidth);
    return QSize(width, T::controlHeight(size));
}

QRectF indicatorBox(const QWidget* widget, int width, int height)
{
    return logicalRect(widget, QRect(space(S::Xs), (widget->height() - height) / 2, width, height));
}

void selectionLabel(QPainter& painter, const QAbstractButton* button, int indicator, bool focused)
{
    if (!button->text().isEmpty()) {
        const int inset = 2 * space(S::Xs) + indicator + space(S::Sn);
        const auto bounds = logicalRect(button, QRect(inset - space(S::Xs), space(S::Xxs),
                             button->width() - inset, button->height() - 2 * space(S::Xxs)));
        painter.setPen(foreground(button));
        painter.setFont(button->font());
        painter.drawText(bounds, selectionTextFlags(*button), button->text());
    }
    if (focused)
        Draw::focusRing(painter, button->rect(), controlRadius(), tokens());
}

QColor selectionFill(const QAbstractButton* button, const FluentControl* control, bool selected)
{
    if (!button->isEnabled())
        return color(C::NeutralBackgroundDisabled);
    if (selected)
        return color(button->isDown() ? C::BrandBackgroundPressed :
                     control->hovered() ? C::BrandBackgroundHover : C::BrandBackground);
    return color(button->isDown() ? C::NeutralBackground1Pressed :
                 control->hovered() ? C::NeutralBackground1Hover : C::NeutralBackground1);
}

QColor selectionStroke(const QAbstractButton* button, bool selected)
{
    return color(!button->isEnabled() ? C::NeutralStrokeDisabled :
                 selected ? C::BrandStroke1 : C::NeutralStrokeAccessible);
}

class SliderStyle final : public QProxyStyle
{
public:
    explicit SliderStyle(FluentSlider* slider) : slider_(slider) { setParent(slider); }

    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override
    {
        if (metric == PM_SliderLength || metric == PM_SliderControlThickness)
            return T::indicatorSize(slider_->controlSize());
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

    int styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget,
                  QStyleHintReturn* result) const override
    {
        if (hint == SH_Slider_AbsoluteSetButtons)
            return static_cast<int>(Qt::LeftButton | Qt::MiddleButton);
        if (hint == SH_Slider_PageSetButtons)
            return Qt::NoButton;
        return QProxyStyle::styleHint(hint, option, widget, result);
    }

    QRect subControlRect(ComplexControl control, const QStyleOptionComplex* option,
                         SubControl part, const QWidget* widget) const override
    {
        const auto* slider = qstyleoption_cast<const QStyleOptionSlider*>(option);
        if (control == CC_Slider && slider) {
            const auto bounds = slider->rect;
            if (part == SC_SliderGroove)
                return bounds;
            if (part == SC_SliderHandle) {
                const bool horizontal = slider->orientation == Qt::Horizontal;
                const int length = horizontal ? bounds.width() : bounds.height();
                const int diameter = qMin(T::indicatorSize(slider_->controlSize()), length);
                const int pos = QStyle::sliderPositionFromValue(slider->minimum, slider->maximum,
                                slider->sliderPosition, length - diameter, slider->upsideDown);
                if (horizontal)
                    return QRect(bounds.left() + pos, bounds.top() + (bounds.height() - diameter) / 2,
                                 diameter, diameter);
                return QRect(bounds.left() + (bounds.width() - diameter) / 2, bounds.top() + pos,
                             diameter, diameter);
            }
        }
        return QProxyStyle::subControlRect(control, option, part, widget);
    }

    SubControl hitTestComplexControl(ComplexControl control, const QStyleOptionComplex* option,
                                     const QPoint& pos, const QWidget* widget) const override
    {
        if (control == CC_Slider) {
            if (subControlRect(control, option, SC_SliderHandle, widget).contains(pos))
                return SC_SliderHandle;
            return option->rect.contains(pos) ? SC_SliderGroove : SC_None;
        }
        return QProxyStyle::hitTestComplexControl(control, option, pos, widget);
    }

private:
    FluentSlider* slider_;
};

void drawTicks(QPainter& p, const FluentSlider& slider, const QStyleOptionSlider& option,
               const QRectF& track, int diameter)
{
    if (slider.tickPosition() == QSlider::NoTicks)
        return;
    const bool horizontal = option.orientation == Qt::Horizontal;
    const qint64 range = qint64(option.maximum) - option.minimum;
    const int span = qMax(1, (horizontal ? slider.width() : slider.height()) - diameter);
    const int requested = slider.tickInterval() > 0 ? slider.tickInterval() : qMax(1, slider.pageStep());
    const qint64 visibleStep = qMax(qint64(requested), (range * space(S::Xs) + span - 1) / span);
    p.setPen(QPen(foreground(&slider, C::NeutralStrokeAccessible), T::stroke(FluentStroke::Thin)));
    qint64 value = option.minimum;
    for (;;) {
        const qreal along = QStyle::sliderPositionFromValue(option.minimum, option.maximum,
                            int(value), span, option.upsideDown) + diameter / 2.0;
        const qreal tick = space(S::Xs);
        const qreal offset = diameter / 2.0;
        if (horizontal) {
            const qreal y = track.center().y();
            if (slider.tickPosition() & QSlider::TicksAbove)
                p.drawLine(QPointF(along, y - offset), QPointF(along, y - offset - tick));
            if (slider.tickPosition() & QSlider::TicksBelow)
                p.drawLine(QPointF(along, y + offset), QPointF(along, y + offset + tick));
        } else {
            const qreal x = track.center().x();
            if (slider.tickPosition() & QSlider::TicksLeft)
                p.drawLine(QPointF(x - offset, along), QPointF(x - offset - tick, along));
            if (slider.tickPosition() & QSlider::TicksRight)
                p.drawLine(QPointF(x + offset, along), QPointF(x + offset + tick, along));
        }
        if (value == option.maximum)
            break;
        value = qMin(qint64(option.maximum), value + visibleStep);
    }
}

} // namespace

FluentCheckBox::FluentCheckBox(QWidget* parent) : FluentCheckBox(QString(), parent) {}

FluentCheckBox::FluentCheckBox(const QString& text, QWidget* parent)
    : QCheckBox(text, parent), control_(new FluentControl(this))
{
    setFont(controlFont(size_));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
}

void FluentCheckBox::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    setFont(controlFont(size_));
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

QSize FluentCheckBox::sizeHint() const
{
    return selectionSize(*this, size_, T::indicatorSize(size_), false);
}

QSize FluentCheckBox::minimumSizeHint() const
{
    return selectionSize(*this, size_, T::indicatorSize(size_), true);
}

bool FluentCheckBox::hasHeightForWidth() const { return true; }

int FluentCheckBox::heightForWidth(int width) const
{
    return selectionHeight(*this, size_, T::indicatorSize(size_), width);
}

bool FluentCheckBox::hitButton(const QPoint& position) const { return rect().contains(position); }

FluentRadioButton::FluentRadioButton(QWidget* parent) : FluentRadioButton(QString(), parent) {}

FluentRadioButton::FluentRadioButton(const QString& text, QWidget* parent)
    : QRadioButton(text, parent), control_(new FluentControl(this))
{
    setFont(controlFont(size_));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
}

void FluentRadioButton::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    setFont(controlFont(size_));
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

QSize FluentRadioButton::sizeHint() const
{
    return selectionSize(*this, size_, T::indicatorSize(size_), false);
}

QSize FluentRadioButton::minimumSizeHint() const
{
    return selectionSize(*this, size_, T::indicatorSize(size_), true);
}

bool FluentRadioButton::hasHeightForWidth() const { return true; }

int FluentRadioButton::heightForWidth(int width) const
{
    return selectionHeight(*this, size_, T::indicatorSize(size_), width);
}

bool FluentRadioButton::hitButton(const QPoint& position) const { return rect().contains(position); }

FluentSwitch::FluentSwitch(QWidget* parent) : FluentSwitch(QString(), parent) {}

FluentSwitch::FluentSwitch(const QString& text, QWidget* parent)
    : QAbstractButton(parent), control_(new FluentControl(this)), motion_(new FluentAnimation(this))
{
    setFont(controlFont(size_));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    setText(text);
    setCheckable(true);
    setFocusPolicy(Qt::StrongFocus);
    connect(motion_, &FluentAnimation::valueChanged, this, [this] { update(); });
    connect(this, &QAbstractButton::toggled, this, [this](bool on) {
        const qreal from = motion_->isRunning() ? motion_->value() : (on ? 0 : 1);
        if (isVisible())
            motion_->transition(from, on ? 1 : 0, FluentMotion::Fast, FluentCurve::Decelerate);
    });
}

void FluentSwitch::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    setFont(controlFont(size_));
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

QSize FluentSwitch::sizeHint() const
{
    return selectionSize(*this, size_, switchWidth(size_), false);
}

QSize FluentSwitch::minimumSizeHint() const
{
    return selectionSize(*this, size_, switchWidth(size_), true);
}

bool FluentSwitch::hasHeightForWidth() const { return true; }

int FluentSwitch::heightForWidth(int width) const
{
    return selectionHeight(*this, size_, switchWidth(size_), width);
}

bool FluentSwitch::hitButton(const QPoint& position) const { return rect().contains(position); }

void FluentCheckBox::paintEvent(QPaintEvent*)
{
    const int edge = T::indicatorSize(size_);
    const auto box = indicatorBox(this, edge, edge);
    const bool selected = checkState() != Qt::Unchecked;
    const QColor ink = foreground(this, C::NeutralForegroundOnBrand);
    QPainter p(this);
    Draw::roundedRect(p, box, controlRadius(), selectionFill(this, control_, selected),
                      selectionStroke(this, selected));
    if (checkState() == Qt::Checked) {
        FluentIcons::paint(p, box, FluentIcons::Id::Check, ink);
    } else if (checkState() == Qt::PartiallyChecked) {
        const int h = T::stroke(FluentStroke::Thick);
        Draw::roundedRect(p, Draw::centered(box, QSizeF(edge / 2.0, h)), h, ink);
    }
    selectionLabel(p, this, edge, control_->focusVisible());
}

void FluentRadioButton::paintEvent(QPaintEvent*)
{
    const int edge = T::indicatorSize(size_);
    const auto box = indicatorBox(this, edge, edge);
    const bool selected = isChecked();
    QPainter p(this);
    QColor border = selectionStroke(this, selected);
    if (isEnabled() && selected)
        border = color(C::BrandForeground1);
    Draw::roundedRect(p, box, edge / 2.0, selectionFill(this, control_, false), border,
                      T::stroke(selected ? FluentStroke::Thick : FluentStroke::Thin));
    if (selected) {
        Draw::roundedRect(p, Draw::centered(box, QSizeF(edge / 2.0, edge / 2.0)), edge / 2.0,
                          foreground(this, C::BrandForeground1));
    }
    selectionLabel(p, this, edge, control_->focusVisible());
}

void FluentSwitch::hideEvent(QHideEvent* event)
{
    motion_->stop();
    QAbstractButton::hideEvent(event);
}

void FluentSwitch::paintEvent(QPaintEvent*)
{
    const int width = switchWidth(size_);
    const int height = T::indicatorSize(size_) + space(S::Xxs);
    const auto box = indicatorBox(this, width, height);
    const auto fill = isChecked() || control_->hovered() || isDown() || !isEnabled()
                      ? selectionFill(this, control_, isChecked()) : QColor();
    QPainter p(this);
    Draw::roundedRect(p, box, height / 2.0, fill, selectionStroke(this, isChecked()));
    qreal position = motion_->isRunning() ? motion_->value() : (isChecked() ? 1 : 0);
    if (layoutDirection() == Qt::RightToLeft)
        position = 1 - position;
    const auto margin = space(S::Xs);
    const int thumb = height - margin * 2;
    const auto x = box.left() + margin + position * (width - height);
    const auto y = box.top() + margin;
    Draw::roundedRect(p, QRectF(x, y, thumb, thumb), thumb / 2.0,
                      foreground(this, isChecked() ? C::NeutralForegroundOnBrand : C::NeutralForeground2));
    selectionLabel(p, this, width, control_->focusVisible());
}

FluentSlider::FluentSlider(QWidget* parent) : FluentSlider(Qt::Horizontal, parent) {}

FluentSlider::FluentSlider(Qt::Orientation orientation, QWidget* parent)
    : QSlider(orientation, parent), control_(new FluentControl(this)),
      tooltip_(new FluentToolTip(this, QString(), false))
{
    setStyle(new SliderStyle(this));
    connect(this, &QSlider::sliderPressed, this, &FluentSlider::updateToolTip);
    connect(this, &QSlider::sliderMoved, this, &FluentSlider::updateToolTip);
    connect(this, &QSlider::sliderReleased, tooltip_, &FluentToolTip::hide);
}

void FluentSlider::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

void FluentSlider::setValueToolTipEnabled(bool enabled)
{
    if (tooltipEnabled_ == enabled)
        return;
    tooltipEnabled_ = enabled;
    updateToolTip();
    emit valueToolTipEnabledChanged(enabled);
}

QSize FluentSlider::sizeHint() const
{
    const int length = T::sliderLength();
    const int breadth = T::controlHeight(size_);
    return orientation() == Qt::Horizontal ? QSize(length, breadth) : QSize(breadth, length);
}

QSize FluentSlider::minimumSizeHint() const
{
    const int breadth = T::controlHeight(size_);
    const int length = breadth + space(S::Xxl);
    return orientation() == Qt::Horizontal ? QSize(length, breadth) : QSize(breadth, length);
}

void FluentSlider::updateToolTip()
{
    if (tooltipEnabled_ && isSliderDown()) {
        QStyleOptionSlider option;
        initStyleOption(&option);
        tooltip_->setText(locale().toString(sliderPosition()));
        tooltip_->showNear(style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this));
    } else {
        tooltip_->hide();
    }
}

void FluentSlider::hideEvent(QHideEvent* event)
{
    tooltip_->hide();
    QSlider::hideEvent(event);
}

void FluentSlider::paintEvent(QPaintEvent*)
{
    QStyleOptionSlider option;
    initStyleOption(&option);
    const bool horizontal = orientation() == Qt::Horizontal;
    const auto handle = QRectF(style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this));
    const qreal inset = handle.width() / 2.0;
    const int thickness = T::stroke(FluentStroke::Thicker);
    const qreal half = thickness / 2.0;
    const QPointF center = handle.center();
    const auto track = horizontal ? QRectF(inset, center.y() - half, width() - inset * 2, thickness) :
                                   QRectF(center.x() - half, inset, thickness, height() - inset * 2);
    QPainter p(this);
    drawTicks(p, *this, option, track, qRound(handle.width()));
    Draw::roundedRect(p, track, half, color(isEnabled() ? C::NeutralStroke1 : C::NeutralStrokeDisabled));

    QRectF active = track;
    if (horizontal) {
        if (option.upsideDown)
            active.setLeft(center.x());
        else
            active.setRight(center.x());
    } else if (option.upsideDown) {
        active.setTop(center.y());
    } else {
        active.setBottom(center.y());
    }
    const auto brand = foreground(this, isSliderDown() ? C::CompoundBrandBackgroundPressed :
                                  control_->hovered() ? C::CompoundBrandBackgroundHover : C::CompoundBrandBackground);
    Draw::roundedRect(p, active, half, brand);
    Draw::roundedRect(p, handle, inset, color(isEnabled() ? C::NeutralBackground1 : C::NeutralBackgroundDisabled),
                      color(isEnabled() ? C::NeutralStroke1 : C::NeutralStrokeDisabled));
    const int pad = space(isSliderDown() ? S::S : control_->hovered() ? S::Xxs : S::Xs);
    Draw::roundedRect(p, handle.adjusted(pad, pad, -pad, -pad), inset, brand);
    if (control_->focusVisible())
        Draw::focusRing(p, rect(), controlRadius(), tokens());
}

}} // namespace vizkit::fluent
