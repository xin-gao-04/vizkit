#pragma once

#include <vizkit/fluent/FluentProgressBar.h>

namespace vizkit { namespace fluent {

class FluentProgressRing : public FluentProgressBar
{
    Q_OBJECT

public:
    explicit FluentProgressRing(QWidget* parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintProgress(QPainter& painter) override;
};

}} // namespace vizkit::fluent
