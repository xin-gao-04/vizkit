#pragma once

#include <vizkit/fluent/FluentPopupSurface.h>

class QVBoxLayout;

namespace vizkit { namespace fluent {

class FluentFlyout : public FluentPopupSurface
{
    Q_OBJECT
public:
    explicit FluentFlyout(QWidget* parent = nullptr);
    QWidget* contentWidget() const { return content_; }
    void setContentWidget(QWidget* widget);
    void showFor(QWidget* anchor);

private:
    QVBoxLayout* layout_;
    QPointer<QWidget> content_;
};

}} // namespace vizkit::fluent
