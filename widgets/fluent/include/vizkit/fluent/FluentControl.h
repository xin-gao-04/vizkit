#pragma once

#include <QObject>
#include <QPointer>
#include <QWidget>

namespace vizkit { namespace fluent {

// Attach to the actual Qt control. Input handling remains with the widget.
class FluentControl : public QObject
{
public:
    explicit FluentControl(QWidget* widget, QWidget* interactionSurface = nullptr);

    bool hovered() const { return hovered_; }
    bool pressed() const { return pressed_; }
    bool focusVisible() const { return focusVisible_ && widget_->isEnabled() && widget_->hasFocus(); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QWidget* widget_;
    QPointer<QWidget> surface_;
    bool hovered_ = false;
    bool pressed_ = false;
    bool focusVisible_ = false;
};

}} // namespace vizkit::fluent
