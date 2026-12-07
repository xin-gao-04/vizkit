#pragma once

#include <vizkit/fluent/FluentButton.h>

namespace vizkit { namespace fluent {

class FluentToggleButton : public FluentButton
{
    Q_OBJECT

public:
    explicit FluentToggleButton(QWidget* parent = nullptr);
    explicit FluentToggleButton(const QString& text, QWidget* parent = nullptr);
};

}} // namespace vizkit::fluent
