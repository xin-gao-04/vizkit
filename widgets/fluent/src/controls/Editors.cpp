#include <vizkit/fluent/FluentTextInput.h>
#include <vizkit/fluent/FluentPasswordBox.h>
#include <vizkit/fluent/FluentSearchBox.h>
#include <vizkit/fluent/FluentTextArea.h>
#include <vizkit/fluent/FluentScrollBar.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>

#include "FieldPainting.h"
#include <QEvent>
#include <QSignalBlocker>
#include <QTextDocument>

namespace vizkit { namespace fluent {
using namespace detail;

FluentTextInput::FluentTextInput(QWidget* parent) : FluentTextInput(QString(), parent) {}

FluentTextInput::FluentTextInput(const QString& text, QWidget* parent)
    : QLineEdit(text, parent), control_(new FluentControl(this)),
      clear_(makeActionButton(FluentIcons::name(FluentIcons::Id::Close), tr("Clear text")))
{
    prepareEditor(this);
    setFont(controlFont(size_));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    clear_->hide();
    placeContent();
    connect(clear_, &FluentButton::clicked, this, [this] {
        setFocus(Qt::OtherFocusReason);
        if (!isReadOnly() && !this->text().isEmpty()) {
            selectAll();
            insert(QString());
        }
    });
    connect(this, &QLineEdit::textChanged, this, [this] { placeContent(); });
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this,
            [this] { setPalette(editorPalette()); });
}

FluentTextInput::~FluentTextInput()
{
    if (before_)
        disconnect(before_, &QObject::destroyed, this, nullptr);
    if (after_)
        disconnect(after_, &QObject::destroyed, this, nullptr);
}

FluentButton* FluentTextInput::makeActionButton(const QString& icon, const QString& accessibleName)
{
    auto* button = new FluentButton(this);
    button->setAppearance(FluentButton::Appearance::Subtle);
    button->setControlSize(FluentSize::Small);
    button->setIconName(icon);
    button->setAccessibleName(accessibleName);
    return button;
}

void FluentTextInput::setClearButtonEnabled(bool enabled)
{
    if (clearEnabled_ == enabled)
        return;
    clearEnabled_ = enabled;
    placeContent();
    emit clearButtonEnabledChanged(enabled);
}

void FluentTextInput::replaceContent(QPointer<QWidget>& slot, QWidget* widget)
{
    if (slot) {
        disconnect(slot, &QObject::destroyed, this, nullptr);
        slot->hide();
        slot->deleteLater();
    }
    slot = widget;
    if (widget) {
        widget->setParent(this);
        widget->show();
    }
    placeContent();
    updateGeometry();
}

void FluentTextInput::setContentBefore(QWidget* widget)
{
    if (before_ == widget || (widget && (after_ == widget || widget == this || widget->isAncestorOf(this))))
        return;
    replaceContent(before_, widget);
    if (widget) {
        connect(widget, &QObject::destroyed, this, [this] {
            before_.clear();
            placeContent();
            updateGeometry();
            emit contentBeforeChanged(nullptr);
        });
    }
    emit contentBeforeChanged(widget);
}

void FluentTextInput::setContentAfter(QWidget* widget)
{
    if (after_ == widget || (widget && (before_ == widget || widget == this || widget->isAncestorOf(this))))
        return;
    replaceContent(after_, widget);
    if (widget) {
        connect(widget, &QObject::destroyed, this, [this] {
            after_.clear();
            placeContent();
            updateGeometry();
            emit contentAfterChanged(nullptr);
        });
    }
    emit contentAfterChanged(widget);
}

int FluentTextInput::sideWidth(QWidget* widget) const
{
    return widget ? widget->sizeHint().expandedTo(widget->minimumSize()).width() + space(S::Xxs) : 0;
}

void FluentTextInput::placeContent()
{
    const int pad = space(S::Xs);
    const bool showClear = clearEnabled_ && !text().isEmpty() && !isReadOnly();
    clear_->setVisible(showClear);
    int leading = pad;
    int trailing = pad;
    const auto place = [this](QWidget* widget, int& used, bool leadingSide) {
        if (!widget)
            return;
        const auto hint = widget->sizeHint().expandedTo(widget->minimumSize());
        const int tall = qMin(hint.height(), height() - 2 * space(S::Xxs));
        const int wide = qMin(hint.width(), qMax(0, width() - used));
        const int left = leadingSide ? used : width() - used - wide;
        widget->setGeometry(logicalRect(this, QRect(left, (height() - tall) / 2, wide, tall)));
        used += wide + space(S::Xxs);
    };
    place(before_, leading, true);
    place(after_, trailing, false);
    if (showClear)
        place(clear_, trailing, false);
    if (layoutDirection() == Qt::RightToLeft)
        qSwap(leading, trailing);
    const auto margins = QMargins(leading, 0, trailing, T::stroke(FluentStroke::Thin));
    if (textMargins() != margins)
        setTextMargins(margins);
}

QSize FluentTextInput::sizeHint() const
{
    const int side = sideWidth(before_) + sideWidth(after_) + (clearEnabled_ ? sideWidth(clear_) : 0);
    const int content = fontMetrics().horizontalAdvance(placeholderText()) + space(S::Xl);
    return QSize(qMax(content, T::sliderLength()) + side, T::controlHeight(size_));
}

QSize FluentTextInput::minimumSizeHint() const
{
    const int side = sideWidth(before_) + sideWidth(after_) + (clearEnabled_ ? sideWidth(clear_) : 0);
    return QSize(T::minimumFieldWidth() + side, T::controlHeight(size_));
}

bool FluentTextInput::event(QEvent* event)
{
    const bool handled = QLineEdit::event(event);
    if (event->type() == QEvent::LayoutRequest || event->type() == QEvent::LayoutDirectionChange ||
        event->type() == QEvent::ReadOnlyChange || event->type() == QEvent::Show) {
        placeContent();
        updateGeometry();
    }
    return handled;
}

void FluentTextInput::resizeEvent(QResizeEvent* event)
{
    QLineEdit::resizeEvent(event);
    placeContent();
}

void FluentTextInput::paintEvent(QPaintEvent* event)
{
    {
        QPainter painter(this);
        paintField(painter, *this, control_->hovered(), control_->focusVisible(), appearance_, validation_);
    }
    QLineEdit::paintEvent(event);
}

FluentPasswordBox::FluentPasswordBox(QWidget* parent)
    : FluentTextInput(parent),
      reveal_(makeActionButton(FluentIcons::name(FluentIcons::Id::Eye), tr("Show password")))
{
    setEchoMode(QLineEdit::Password);
    reveal_->setCheckable(true);
    setContentAfter(reveal_.data());
    connect(reveal_.data(), &FluentButton::toggled, this, &FluentPasswordBox::setRevealed);
}

void FluentPasswordBox::setRevealed(bool revealed)
{
    if (isRevealed() == revealed)
        return;
    setEchoMode(revealed ? QLineEdit::Normal : QLineEdit::Password);
    if (reveal_) {
        const QSignalBlocker blocked(reveal_.data());
        reveal_->setChecked(revealed);
        reveal_->setIconName(FluentIcons::name(revealed ? FluentIcons::Id::EyeOff : FluentIcons::Id::Eye));
        reveal_->setAccessibleName(revealed ? tr("Hide password") : tr("Show password"));
    }
    emit revealedChanged(revealed);
}

FluentSearchBox::FluentSearchBox(QWidget* parent) : FluentTextInput(parent)
{
    setPlaceholderText(tr("Search"));
    setClearButtonEnabled(true);
    auto* search = makeActionButton(FluentIcons::name(FluentIcons::Id::Search), tr("Submit search"));
    setContentBefore(search);
    const auto submit = [this] {
        if (hasAcceptableInput())
            emit searchRequested(text());
    };
    connect(search, &FluentButton::clicked, this, submit);
    connect(this, &QLineEdit::returnPressed, this, submit);
}

FluentTextArea::FluentTextArea(QWidget* parent) : FluentTextArea(QString(), parent) {}

FluentTextArea::FluentTextArea(const QString& text, QWidget* parent)
    : QPlainTextEdit(text, parent), control_(new FluentControl(this))
{
    setFrameShape(QFrame::NoFrame);
    FluentScrollBar::installOn(this);
    setTabChangesFocus(true);
    setPalette(editorPalette());
    viewport()->setAutoFillBackground(false);
    viewport()->setAttribute(Qt::WA_OpaquePaintEvent, false);
    document()->setDocumentMargin(space(S::Xs));
    applyMetrics();
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, [this] {
        setPalette(editorPalette());
        viewport()->update();
    });
}

void FluentTextArea::applyMetrics()
{
    setFont(controlFont(size_));
    const int margin = space(S::Xs);
    setViewportMargins(margin, margin, margin, margin);
}

QSize FluentTextArea::sizeHint() const
{
    const int unit = T::controlHeight(size_);
    return QSize(T::sliderLength() * 2, unit * 3);
}

QSize FluentTextArea::minimumSizeHint() const
{
    return QSize(T::minimumFieldWidth(), T::controlHeight(size_) * 2);
}

bool FluentTextArea::event(QEvent* event)
{
    if (event->type() == QEvent::Paint) {
        QPainter painter(this);
        paintField(painter, *this, control_->hovered(), control_->focusVisible(), appearance_, validation_);
        return true;
    }
    return QPlainTextEdit::event(event);
}

void FluentTextInput::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    setFont(controlFont(size_));
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

void FluentTextInput::setAppearance(FluentFieldAppearance appearance)
{
    if (appearance_ == appearance)
        return;
    appearance_ = appearance;
    update();
    emit appearanceChanged(appearance);
}

void FluentTextInput::setValidation(FluentValidation validation)
{
    if (validation_ == validation)
        return;
    validation_ = validation;
    update();
    emit validationChanged(validation);
}

void FluentTextArea::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    applyMetrics();
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

void FluentTextArea::setAppearance(FluentFieldAppearance appearance)
{
    if (appearance_ == appearance)
        return;
    appearance_ = appearance;
    update();
    emit appearanceChanged(appearance);
}

void FluentTextArea::setValidation(FluentValidation validation)
{
    if (validation_ == validation)
        return;
    validation_ = validation;
    update();
    emit validationChanged(validation);
}

}} // namespace vizkit::fluent
