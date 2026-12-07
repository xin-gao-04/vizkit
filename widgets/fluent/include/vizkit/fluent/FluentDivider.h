#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QWidget>

namespace vizkit { namespace fluent {

class FluentDivider : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(Qt::Orientation orientation READ orientation WRITE setOrientation NOTIFY orientationChanged)
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)

public:
    explicit FluentDivider(QWidget* parent = nullptr);
    Qt::Orientation orientation() const { return orientation_; }
    void setOrientation(Qt::Orientation value);
    QString text() const { return text_; }
    void setText(const QString& value);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void orientationChanged(Qt::Orientation value);
    void textChanged(const QString& value);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Qt::Orientation orientation_ = Qt::Horizontal;
    QString text_;
};

}} // namespace vizkit::fluent
