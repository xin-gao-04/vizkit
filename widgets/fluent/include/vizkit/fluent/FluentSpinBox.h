#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QSpinBox>

namespace vizkit { namespace fluent {

class FluentControl;

class FluentSpinBox : public QSpinBox
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)

public:
    explicit FluentSpinBox(QWidget* parent = nullptr);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void controlSizeChanged(FluentSize size);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    FluentControl* control_;
    FluentSize size_ = FluentSize::Medium;
};

}} // namespace vizkit::fluent
