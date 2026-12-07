#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QPushButton>

namespace vizkit { namespace fluent {

class FluentAnimation;
class FluentControl;
class FluentSplitButton;

class FluentButton : public QPushButton
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(Appearance appearance READ appearance WRITE setAppearance NOTIFY appearanceChanged)
    Q_PROPERTY(Shape shape READ shape WRITE setShape NOTIFY shapeChanged)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged)
    Q_PROPERTY(bool loading READ isLoading WRITE setLoading NOTIFY loadingChanged)

public:
    enum class Appearance { Secondary, Primary, Outline, Subtle, Transparent, Danger };
    Q_ENUM(Appearance)
    enum class Shape { Rounded, Circular, Square };
    Q_ENUM(Shape)

    explicit FluentButton(QWidget* parent = nullptr);
    explicit FluentButton(const QString& text, QWidget* parent = nullptr);

    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    Appearance appearance() const { return appearance_; }
    void setAppearance(Appearance appearance);
    Shape shape() const { return shape_; }
    void setShape(Shape shape);
    QString iconName() const { return iconName_; }
    void setIconName(const QString& name);
    bool isLoading() const { return loading_; }
    void setLoading(bool loading);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void controlSizeChanged(FluentSize size);
    void appearanceChanged(Appearance appearance);
    void shapeChanged(Shape shape);
    void iconNameChanged(const QString& name);
    void loadingChanged(bool loading);

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool hitButton(const QPoint& position) const override;
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;

private:
    friend class FluentSplitButton;
    enum class Segment { Whole, Leading, Trailing };
    void updateMotion();

    FluentControl* control_;
    FluentAnimation* motion_;
    FluentSize size_ = FluentSize::Medium;
    Appearance appearance_ = Appearance::Secondary;
    Shape shape_ = Shape::Rounded;
    Segment segment_ = Segment::Whole;
    QString iconName_;
    bool loading_ = false;
};

}} // namespace vizkit::fluent
