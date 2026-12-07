#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QProgressBar>

namespace vizkit { namespace fluent {

class FluentAnimation;

class FluentProgressBar : public QProgressBar
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(FluentStatus status READ status WRITE setStatus NOTIFY statusChanged)

public:
    explicit FluentProgressBar(QWidget* parent = nullptr);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    FluentStatus status() const { return status_; }
    void setStatus(FluentStatus status);
    void setIndeterminate(bool enabled);
    bool isIndeterminate() const;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void controlSizeChanged(FluentSize size);
    void statusChanged(FluentStatus status);

protected:
    void paintEvent(QPaintEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    virtual void paintProgress(QPainter& painter);
    qreal fraction() const;
    qreal phase() const;
    QColor activeColor() const;

private:
    void syncMotion();

    FluentAnimation* motion_;
    FluentSize size_ = FluentSize::Medium;
    FluentStatus status_ = FluentStatus::Brand;
    int savedMinimum_ = 0;
    int savedMaximum_ = 100;
};

}} // namespace vizkit::fluent
