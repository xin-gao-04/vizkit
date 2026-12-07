#include <vizkit/fluent/FluentSpinBox.h>
#include <vizkit/fluent/FluentDoubleSpinBox.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>

#include "FieldPainting.h"
#include <QLineEdit>
#include <QProxyStyle>
#include <QStyleOptionSpinBox>
#include <functional>
#include <utility>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

class SpinStyle final : public QProxyStyle
{
public:
    SpinStyle(QAbstractSpinBox* box, std::function<FluentSize()> size)
        : size_(std::move(size))
    {
        setParent(box);
    }

    QRect subControlRect(ComplexControl control, const QStyleOptionComplex* option,
                         SubControl part, const QWidget* widget) const override
    {
        const auto* spin = qstyleoption_cast<const QStyleOptionSpinBox*>(option);
        if (control != CC_SpinBox || !spin)
            return QProxyStyle::subControlRect(control, option, part, widget);

        const auto box = spin->rect;
        const bool stepped = spin->buttonSymbols != QAbstractSpinBox::NoButtons;
        const int inset = space(S::Xs);
        const int edge = qMin(T::controlHeight(size_()) - 2 * inset, qMax(0, (box.width() - inset) / 3));
        const int top = box.top() + inset;
        const int tall = box.height() - 2 * inset;
        const int right = box.right() + 1 - inset;
        QRect bounds;
        switch (part) {
        case SC_SpinBoxUp:
            if (stepped)
                bounds = QRect(right - edge, top, edge, tall);
            break;
        case SC_SpinBoxDown:
            if (stepped)
                bounds = QRect(right - 2 * edge, top, edge, tall);
            break;
        case SC_SpinBoxEditField:
            bounds = QRect(box.left() + inset, top, qMax(0, right - box.left() - inset - (stepped ? 2 * edge : 0)), tall);
            break;
        case SC_SpinBoxFrame:
            return box;
        default:
            return QRect();
        }
        return visualRect(spin->direction, box, bounds);
    }

    SubControl hitTestComplexControl(ComplexControl control, const QStyleOptionComplex* option,
                                     const QPoint& position, const QWidget* widget) const override
    {
        if (control == CC_SpinBox) {
            for (auto part : {SC_SpinBoxUp, SC_SpinBoxDown, SC_SpinBoxEditField}) {
                if (subControlRect(control, option, part, widget).contains(position))
                    return part;
            }
            return SC_None;
        }
        return QProxyStyle::hitTestComplexControl(control, option, position, widget);
    }

    void drawComplexControl(ComplexControl control, const QStyleOptionComplex* option,
                            QPainter* painter, const QWidget* widget) const override
    {
        const auto* spin = qstyleoption_cast<const QStyleOptionSpinBox*>(option);
        if (control != CC_SpinBox || !spin) {
            QProxyStyle::drawComplexControl(control, option, painter, widget);
            return;
        }

        for (auto part : {SC_SpinBoxDown, SC_SpinBoxUp}) {
            if (!spin->subControls.testFlag(part))
                continue;
            const QRect box = subControlRect(control, spin, part, widget);
            if (box.isEmpty())
                continue;
            const bool up = part == SC_SpinBoxUp;
            const auto step = up ? QAbstractSpinBox::StepUpEnabled : QAbstractSpinBox::StepDownEnabled;
            const bool enabled = spin->state.testFlag(State_Enabled) && spin->stepEnabled.testFlag(step);
            if (enabled && spin->activeSubControls.testFlag(part)) {
                const auto layer = spin->state.testFlag(State_Sunken) ? C::SubtleBackgroundPressed : C::SubtleBackgroundHover;
                Draw::roundedRect(*painter, box, controlRadius(), color(layer));
            }
            const int edge = T::iconSize(FluentSize::Small);
            using Id = FluentIcons::Id;
            const Id glyph = spin->buttonSymbols == QAbstractSpinBox::PlusMinus ?
                             (up ? Id::Add : Id::Remove) : (up ? Id::ChevronUp : Id::ChevronDown);
            const auto ink = color(enabled ? C::NeutralForeground1 : C::NeutralForegroundDisabled);
            FluentIcons::paint(*painter, Draw::centered(box, QSizeF(edge, edge)), glyph, ink);
        }
    }

private:
    std::function<FluentSize()> size_;
};

void setupSpin(QAbstractSpinBox* box, QLineEdit* editor, std::function<FluentSize()> size)
{
    box->setFrame(false);
    box->setFont(controlFont(size()));
    box->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    box->setAttribute(Qt::WA_Hover);
    box->setStyle(new SpinStyle(box, std::move(size)));
    prepareEditor(editor);
    const auto applyTheme = [editor] { editor->setPalette(editorPalette()); };
    QObject::connect(&FluentTheme::instance(), &FluentTheme::themeChanged, box, applyTheme);
}

void updateSpinGeometry(QAbstractSpinBox& box, QLineEdit& editor, const QStyleOptionSpinBox& option)
{
    editor.setGeometry(box.style()->subControlRect(QStyle::CC_SpinBox, &option, QStyle::SC_SpinBoxEditField, &box));
    box.updateGeometry();
    box.update();
}

QSize spinSizeHint(int baseWidth, FluentSize size)
{
    const int height = T::controlHeight(size);
    return QSize(qMax(T::minimumFieldWidth() + height, baseWidth), height);
}

} // namespace

FluentSpinBox::FluentSpinBox(QWidget* parent) : QSpinBox(parent), control_(new FluentControl(this))
{
    setupSpin(this, lineEdit(), [this] { return size_; });
}

void FluentSpinBox::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    setFont(controlFont(size_));
    QStyleOptionSpinBox option;
    initStyleOption(&option);
    updateSpinGeometry(*this, *lineEdit(), option);
    emit controlSizeChanged(size);
}

QSize FluentSpinBox::sizeHint() const
{
    return spinSizeHint(QSpinBox::sizeHint().width(), size_);
}

QSize FluentSpinBox::minimumSizeHint() const { return sizeHint(); }

void FluentSpinBox::paintEvent(QPaintEvent* event)
{
    {
        QPainter p(this);
        paintField(p, *this, control_->hovered(), control_->focusVisible(),
                   FluentFieldAppearance::Outline, FluentValidation::None);
    }
    QSpinBox::paintEvent(event);
}

FluentDoubleSpinBox::FluentDoubleSpinBox(QWidget* parent) : QDoubleSpinBox(parent), control_(new FluentControl(this))
{
    setupSpin(this, lineEdit(), [this] { return size_; });
}

void FluentDoubleSpinBox::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    setFont(controlFont(size_));
    QStyleOptionSpinBox option;
    initStyleOption(&option);
    updateSpinGeometry(*this, *lineEdit(), option);
    emit controlSizeChanged(size);
}

QSize FluentDoubleSpinBox::sizeHint() const
{
    return spinSizeHint(QDoubleSpinBox::sizeHint().width(), size_);
}

QSize FluentDoubleSpinBox::minimumSizeHint() const { return sizeHint(); }

void FluentDoubleSpinBox::paintEvent(QPaintEvent* event)
{
    {
        QPainter p(this);
        paintField(p, *this, control_->hovered(), control_->focusVisible(),
                   FluentFieldAppearance::Outline, FluentValidation::None);
    }
    QDoubleSpinBox::paintEvent(event);
}

}} // namespace vizkit::fluent
