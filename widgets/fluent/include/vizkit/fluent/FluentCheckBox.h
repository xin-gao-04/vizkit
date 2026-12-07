#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QCheckBox>

namespace vizkit { namespace fluent {

class FluentControl;

class FluentCheckBox : public QCheckBox
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)

public:
    explicit FluentCheckBox(QWidget* parent = nullptr);
    explicit FluentCheckBox(const QString& text, QWidget* parent = nullptr);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;

signals:
    void controlSizeChanged(FluentSize size);

protected:
    void paintEvent(QPaintEvent* event) override;
    bool hitButton(const QPoint& position) const override;

private:
    FluentControl* control_;
    FluentSize size_ = FluentSize::Medium;
};

}} // namespace vizkit::fluent
