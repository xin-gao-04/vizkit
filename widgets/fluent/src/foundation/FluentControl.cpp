#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentTheme.h>

#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>

namespace vizkit { namespace fluent {

FluentControl::FluentControl(QWidget* widget, QWidget* interactionSurface)
    : QObject(widget), widget_(widget), surface_(interactionSurface ? interactionSurface : widget)
{
    widget->installEventFilter(this);
    if (surface_ != widget_)
        surface_->installEventFilter(this);
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this,
            [this] {
        widget_->update();
        if (surface_ && surface_ != widget_)
            surface_->update();
    });
}

bool FluentControl::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != widget_ && watched != surface_)
        return false;
    switch (event->type()) {
    case QEvent::Enter:
        hovered_ = widget_->isEnabled();
        break;
    case QEvent::Leave:
        hovered_ = false;
        break;
    case QEvent::Hide:
        hovered_ = false;
        pressed_ = false;
        break;
    case QEvent::UngrabMouse:
    case QEvent::EnabledChange:
        pressed_ = false;
        hovered_ = widget_->isEnabled() && surface_ && surface_->underMouse();
        break;
    case QEvent::MouseButtonPress:
        if (static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
            pressed_ = widget_->isEnabled();
            focusVisible_ = false;
        }
        break;
    case QEvent::MouseButtonRelease:
        pressed_ = false;
        break;
    case QEvent::FocusIn: {
        const auto reason = static_cast<QFocusEvent*>(event)->reason();
        if (reason != Qt::PopupFocusReason && reason != Qt::ActiveWindowFocusReason)
            focusVisible_ = reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason ||
                            reason == Qt::ShortcutFocusReason;
        break;
    }
    case QEvent::FocusOut:
        break;
    case QEvent::KeyPress: {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up ||
            key == Qt::Key_Down || key == Qt::Key_Tab || key == Qt::Key_Backtab ||
            key == Qt::Key_Space || key == Qt::Key_Home || key == Qt::Key_End ||
            key == Qt::Key_PageUp || key == Qt::Key_PageDown || key == Qt::Key_Return ||
            key == Qt::Key_Enter) {
            focusVisible_ = true;
        }
        break;
    }
    default:
        return false;
    }
    widget_->update();
    if (surface_ && surface_ != widget_)
        surface_->update();
    return false;
}

}} // namespace vizkit::fluent
