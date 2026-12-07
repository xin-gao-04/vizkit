#pragma once

#include <QWidget>

namespace vizkit { namespace fluent {

class FluentAnimation;

class FluentSkeleton : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(Shape shape READ shape WRITE setShape NOTIFY shapeChanged)
    Q_PROPERTY(bool animated READ isAnimated WRITE setAnimated NOTIFY animatedChanged)

public:
    enum class Shape { Rectangle, Circle, TextLine };
    Q_ENUM(Shape)

    explicit FluentSkeleton(QWidget* parent = nullptr);
    Shape shape() const { return shape_; }
    bool isAnimated() const { return animated_; }
    void setShape(Shape value);
    void setAnimated(bool value);
    QSize sizeHint() const override;

signals:
    void shapeChanged(Shape value);
    void animatedChanged(bool value);

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void syncAnimation();
    FluentAnimation* animation_;
    Shape shape_ = Shape::Rectangle;
    bool animated_ = true;
};

}} // namespace vizkit::fluent
