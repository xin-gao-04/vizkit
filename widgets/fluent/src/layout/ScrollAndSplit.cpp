#include <vizkit/fluent/FluentScrollBar.h>
#include <vizkit/fluent/FluentScrollArea.h>
#include <vizkit/fluent/FluentSplitter.h>
#include <vizkit/fluent/FluentControl.h>

#include "../controls/ControlPainting.h"
#include <QKeyEvent>
#include <QProxyStyle>
#include <QStyleOptionSlider>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

class ScrollStyle final : public QProxyStyle
{
public:
    int pixelMetric(PixelMetric which, const QStyleOption* opt, const QWidget* widget) const override
    {
        if (which == PM_ScrollBarExtent)
            return space(S::Mn);
        if (which == PM_ScrollBarSliderMin)
            return space(S::Xxl);
        return QProxyStyle::pixelMetric(which, opt, widget);
    }

    QRect subControlRect(ComplexControl control, const QStyleOptionComplex* option,
                         SubControl part, const QWidget* widget) const override
    {
        const auto* slider = qstyleoption_cast<const QStyleOptionSlider*>(option);
        if (control != CC_ScrollBar || !slider)
            return QProxyStyle::subControlRect(control, option, part, widget);
        const auto r = slider->rect;
        const bool horizontal = slider->orientation == Qt::Horizontal;
        const int length = horizontal ? r.width() : r.height();
        const qint64 range = qint64(slider->maximum) - slider->minimum;
        const qint64 total = range + slider->pageStep;
        const int estimate = total > 0 ? int(qint64(length) * slider->pageStep / total) : length;
        const int extent = range > 0 ? qBound(qMin(length, space(S::Xxl)), estimate, length) : length;
        const int position = sliderPositionFromValue(slider->minimum, slider->maximum, slider->sliderPosition,
                                                     length - extent, slider->upsideDown);
        const auto segment = [&r, horizontal](int start, int size) {
            return horizontal ? QRect(r.x() + start, r.y(), size, r.height())
                              : QRect(r.x(), r.y() + start, r.width(), size);
        };
        switch (part) {
        case SC_ScrollBarGroove: return r;
        case SC_ScrollBarSlider: return segment(position, extent);
        case SC_ScrollBarSubPage:
        case SC_ScrollBarAddPage:
            return (part == SC_ScrollBarSubPage) != slider->upsideDown ?
                   segment(0, position) : segment(position + extent, length - position - extent);
        default: return QRect();
        }
    }

    SubControl hitTestComplexControl(ComplexControl control, const QStyleOptionComplex* option,
                                    const QPoint& pos, const QWidget* widget) const override
    {
        if (control == CC_ScrollBar) {
            for (const auto part : {SC_ScrollBarSlider, SC_ScrollBarSubPage, SC_ScrollBarAddPage}) {
                if (subControlRect(control, option, part, widget).contains(pos))
                    return part;
            }
            return SC_None;
        }
        return QProxyStyle::hitTestComplexControl(control, option, pos, widget);
    }

    void drawComplexControl(ComplexControl control, const QStyleOptionComplex* option,
                            QPainter* p, const QWidget* widget) const override
    {
        const auto* slider = qstyleoption_cast<const QStyleOptionSlider*>(option);
        if (control != CC_ScrollBar || !slider) {
            QProxyStyle::drawComplexControl(control, option, p, widget);
            return;
        }
        if (slider->minimum == slider->maximum)
            return;
        const bool active = slider->state & (State_MouseOver | State_Sunken);
        const bool enabled = slider->state & State_Enabled;
        const bool horizontal = slider->orientation == Qt::Horizontal;
        const auto track = subControlRect(control, option, SC_ScrollBarSlider, widget);
        const int thick = space(active ? S::S : S::Xxs);
        const auto thumb = Draw::centered(track, horizontal ?
            QSizeF(qMax(1, track.width() - space(S::Xs)), thick) :
            QSizeF(thick, qMax(1, track.height() - space(S::Xs))));
        Draw::roundedRect(*p, thumb, T::radius(FluentRadius::Circular),
                          color(!enabled ? C::NeutralStrokeDisabled :
                                active ? C::NeutralStrokeAccessible : C::NeutralForeground3));
    }
};

class Handle final : public QSplitterHandle
{
public:
    Handle(Qt::Orientation orientation, QSplitter* splitter)
        : QSplitterHandle(orientation, splitter), state_(new FluentControl(this))
    {
        setFocusPolicy(Qt::TabFocus);
        setAccessibleName(tr("Pane divider"));
        setAccessibleDescription(tr("Use the arrow keys along the split axis to resize the panes."));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const bool active = state_->pressed() || state_->hovered();
        const int cross = T::stroke(active ? FluentStroke::Thicker : FluentStroke::Thick);
        const int longSide = space(S::Xl);
        const QSizeF size = orientation() == Qt::Horizontal ? QSizeF(cross, longSide) : QSizeF(longSide, cross);
        Draw::roundedRect(p, Draw::centered(rect(), size), T::radius(FluentRadius::Circular),
                          foreground(this, active ? C::CompoundBrandBackground : C::NeutralStrokeAccessible));
        if (state_->focusVisible())
            Draw::focusRing(p, rect(), T::radius(FluentRadius::Small), tokens());
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        const bool horizontal = orientation() == Qt::Horizontal;
        const int back = horizontal ? Qt::Key_Left : Qt::Key_Up;
        const int forward = horizontal ? Qt::Key_Right : Qt::Key_Down;
        if (event->key() != back && event->key() != forward) {
            QSplitterHandle::keyPressEvent(event);
            return;
        }
        const int step = space(event->modifiers() & Qt::ShiftModifier ? S::Xxl : S::Sn);
        const bool rtl = horizontal && splitter()->isRightToLeft();
        const int position = horizontal ? x() + (rtl ? width() : 0) : y();
        moveSplitter(position + (event->key() == back ? -step : step));
        event->accept();
    }

private:
    FluentControl* state_;
};

} // namespace

FluentScrollBar::FluentScrollBar(Qt::Orientation orientation, QWidget* parent)
    : QScrollBar(orientation, parent), control_(new FluentControl(this))
{
    auto* scrollStyle = new ScrollStyle;
    scrollStyle->setParent(this);
    setStyle(scrollStyle);
    setMouseTracking(true);
    setFocusPolicy(Qt::TabFocus);
    setAccessibleName(orientation == Qt::Horizontal ? tr("Horizontal scroll position") : tr("Vertical scroll position"));
}

void FluentScrollBar::paintEvent(QPaintEvent* event)
{
    QScrollBar::paintEvent(event);
    if (control_->focusVisible()) {
        QPainter p(this);
        Draw::focusRing(p, rect(), T::radius(FluentRadius::Small), tokens());
    }
}

QSize FluentScrollBar::sizeHint() const
{
    const QSize axis(3 * space(S::Xxl), space(S::Mn));
    return orientation() == Qt::Horizontal ? axis : axis.transposed();
}

void FluentScrollBar::installOn(QAbstractScrollArea* area)
{
    if (!area)
        return;
    for (auto* old : {area->horizontalScrollBar(), area->verticalScrollBar()}) {
        if (qobject_cast<FluentScrollBar*>(old))
            continue;
        auto* bar = new FluentScrollBar(old->orientation(), area);
        bar->setRange(old->minimum(), old->maximum());
        bar->setPageStep(old->pageStep());
        bar->setSingleStep(old->singleStep());
        bar->setValue(old->value());
        bar->setTracking(old->hasTracking());
        bar->setInvertedAppearance(old->invertedAppearance());
        bar->setInvertedControls(old->invertedControls());
        bar->setFocusPolicy(old->focusPolicy());
        if (!old->accessibleName().isEmpty())
            bar->setAccessibleName(old->accessibleName());
        bar->setAccessibleDescription(old->accessibleDescription());
        if (bar->orientation() == Qt::Horizontal)
            area->setHorizontalScrollBar(bar);
        else
            area->setVerticalScrollBar(bar);
    }
}

FluentScrollArea::FluentScrollArea(QWidget* parent) : QScrollArea(parent)
{
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    FluentScrollBar::installOn(this);
    const auto applyTheme = [this] { setPalette(tokens().widgetPalette()); };
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, applyTheme);
    applyTheme();
}

FluentSplitter::FluentSplitter(QWidget* parent) : FluentSplitter(Qt::Horizontal, parent) {}
FluentSplitter::FluentSplitter(Qt::Orientation orientation, QWidget* parent) : QSplitter(orientation, parent)
{
    setHandleWidth(space(S::Sn));
}

QSplitterHandle* FluentSplitter::createHandle()
{
    return new Handle(orientation(), this);
}

}} // namespace vizkit::fluent
