#include <vizkit/fluent/FluentUnitSpinBox.h>

#include "ControlPainting.h"
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QWheelEvent>
#include <cmath>

namespace vizkit { namespace fluent {
using namespace detail;

FluentUnitSpinBox::FluentUnitSpinBox(QWidget* parent)
    : FluentTextInput(parent), unitLabel_(new QLabel(this))
{
    setAccessibleName(tr("Unit value"));
    setAccessibleDescription(tr("Enter a value with a unit, or use Up and Down to adjust it."));
    unitLabel_->setForegroundRole(QPalette::WindowText);
    unitLabel_->setTextFormat(Qt::PlainText);
    unitLabel_->setCursor(Qt::SizeHorCursor);
    unitLabel_->setAlignment(Qt::AlignCenter);
    unitLabel_->setMargin(space(S::Xs));
    unitLabel_->installEventFilter(this);
    setContentAfter(unitLabel_);
    connect(this, &QLineEdit::textEdited, this, [this] { setValidation(FluentValidation::None); });
    connect(this, &QLineEdit::editingFinished, this, [this] { finishInput(); });
    setUnitCategory(QStringLiteral("length"));
}

void FluentUnitSpinBox::setRange(double minimum, double maximum)
{
    if (!std::isfinite(minimum) || !std::isfinite(maximum))
        return;
    minimum_ = minimum;
    maximum_ = qMax(minimum, maximum);
    setValue(value_);
}

void FluentUnitSpinBox::setSingleStep(double step)
{
    if (std::isfinite(step) && step > 0.0)
        step_ = step;
}

void FluentUnitSpinBox::setDecimals(int decimals)
{
    decimals_ = qBound(0, decimals, 15);
    updateDisplay();
}

void FluentUnitSpinBox::setUnitCategory(const QString& name)
{
    if (name == category_.name)
        return;
    const auto category = FluentUnitTable::category(name);
    if (category.name.isEmpty())
        return;
    category_ = category;
    setDisplayUnit(category_.baseUnit);
    emit unitCategoryChanged(category_.name);
}

void FluentUnitSpinBox::setDisplayUnit(const QString& name)
{
    const auto* unit = category_.findUnit(name);
    if (!unit)
        return;
    const bool changed = unit_ != unit->symbol;
    unit_ = unit->symbol;
    if (unitLabel_)
        unitLabel_->setText(unit_);
    setValidation(FluentValidation::None);
    updateDisplay();
    if (changed)
        emit displayUnitChanged(unit_);
}

void FluentUnitSpinBox::setValue(double value)
{
    if (std::isfinite(value))
        applyValue(value, FluentValidation::None);
}

void FluentUnitSpinBox::applyValue(double value, FluentValidation validation)
{
    const auto clamped = qBound(minimum_, value, maximum_);
    const bool changed = clamped != value_;
    value_ = clamped;
    updateDisplay();
    setValidation(validation);
    if (changed)
        emit valueChanged(value_);
}

void FluentUnitSpinBox::updateDisplay()
{
    double shown = value_;
    category_.fromBase(value_, unit_, &shown);
    displayedText_ = QString::number(shown, 'f', decimals_);
    setText(displayedText_);
    setModified(false);
}

void FluentUnitSpinBox::finishInput(double step)
{
    if (isReadOnly())
        return;
    double base = value_;
    if (isModified() || (!text().isEmpty() && text() != displayedText_)) {
        if (!category_.parse(text(), unit_, &base)) {
            applyValue(value_, FluentValidation::Error);
            return;
        }
    } else if (step == 0.0) {
        return;
    }
    applyValue(qBound(minimum_, base, maximum_) + step, FluentValidation::None);
}

double FluentUnitSpinBox::stepFor(Qt::KeyboardModifiers modifiers) const
{
    if (modifiers.testFlag(Qt::ControlModifier))
        return step_ * 10.0;
    if (modifiers.testFlag(Qt::ShiftModifier))
        return step_ / 10.0;
    return step_;
}

void FluentUnitSpinBox::keyPressEvent(QKeyEvent* event)
{
    if (!isReadOnly() && (event->key() == Qt::Key_Up || event->key() == Qt::Key_Down)) {
        const auto step = stepFor(event->modifiers());
        finishInput(event->key() == Qt::Key_Up ? step : -step);
        event->accept();
        emit editingFinished();
        return;
    }
    FluentTextInput::keyPressEvent(event);
}

void FluentUnitSpinBox::wheelEvent(QWheelEvent* event)
{
    if (!hasFocus() || isReadOnly() || !event->angleDelta().y()) {
        event->ignore();
        return;
    }
    constexpr int wheelNotch = 120;
    wheelDelta_ += event->angleDelta().y();
    const int steps = wheelDelta_ / wheelNotch;
    wheelDelta_ %= wheelNotch;
    event->accept();
    if (steps) {
        finishInput(steps * stepFor(event->modifiers()));
        emit editingFinished();
    }
}

bool FluentUnitSpinBox::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != unitLabel_ || isReadOnly())
        return FluentTextInput::eventFilter(watched, event);
    if (event->type() == QEvent::MouseButtonPress) {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            setFocus(Qt::MouseFocusReason);
            scrubX_ = mouse->globalX();
            scrubRemainder_ = 0;
            scrubbing_ = true;
            return true;
        }
    } else if (event->type() == QEvent::MouseMove && scrubbing_) {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        const int pixelsPerStep = space(S::Xs);
        const int delta = scrubRemainder_ + mouse->globalX() - scrubX_;
        scrubX_ = mouse->globalX();
        scrubRemainder_ = delta % pixelsPerStep;
        const int steps = delta / pixelsPerStep;
        if (steps)
            finishInput(steps * stepFor(mouse->modifiers()));
        return true;
    } else if (event->type() == QEvent::MouseButtonRelease && scrubbing_) {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            scrubbing_ = false;
            emit editingFinished();
            return true;
        }
    } else if (event->type() == QEvent::UngrabMouse || event->type() == QEvent::Hide) {
        scrubbing_ = false;
    }
    return FluentTextInput::eventFilter(watched, event);
}

}} // namespace vizkit::fluent
