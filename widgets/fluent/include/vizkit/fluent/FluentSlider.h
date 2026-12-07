#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QSlider>

namespace vizkit { namespace fluent {

class FluentControl;
class FluentToolTip;

class FluentSlider : public QSlider
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(bool valueToolTipEnabled READ isValueToolTipEnabled WRITE setValueToolTipEnabled
               NOTIFY valueToolTipEnabledChanged)

public:
    explicit FluentSlider(QWidget* parent = nullptr);
    explicit FluentSlider(Qt::Orientation orientation, QWidget* parent = nullptr);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool isValueToolTipEnabled() const { return tooltipEnabled_; }
    void setValueToolTipEnabled(bool enabled);

signals:
    void controlSizeChanged(FluentSize size);
    void valueToolTipEnabledChanged(bool enabled);

protected:
    void paintEvent(QPaintEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void updateToolTip();
    FluentControl* control_;
    FluentToolTip* tooltip_;
    FluentSize size_ = FluentSize::Medium;
    bool tooltipEnabled_ = true;
};

}} // namespace vizkit::fluent
