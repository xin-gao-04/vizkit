#pragma once

#include <vizkit/fluent/FluentProgressRing.h>

namespace vizkit { namespace fluent {

class FluentSpinner : public FluentProgressRing
{
    Q_OBJECT

public:
    explicit FluentSpinner(QWidget* parent = nullptr);
};

}} // namespace vizkit::fluent
