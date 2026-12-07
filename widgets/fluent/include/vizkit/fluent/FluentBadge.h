#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QWidget>

namespace vizkit { namespace fluent {

class FluentBadge : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged)
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(FluentStatus status READ status WRITE setStatus NOTIFY statusChanged)
    Q_PROPERTY(Appearance appearance READ appearance WRITE setAppearance NOTIFY appearanceChanged)
    Q_PROPERTY(Shape shape READ shape WRITE setShape NOTIFY shapeChanged)

public:
    enum class Appearance { Filled, Tint, Outline, Seamless };
    Q_ENUM(Appearance)
    enum class Shape { Pill, Rounded };
    Q_ENUM(Shape)

    explicit FluentBadge(QWidget* parent = nullptr);
    explicit FluentBadge(const QString& text, QWidget* parent = nullptr);
    QString text() const { return text_; }
    void setText(const QString& value);
    QString iconName() const { return iconName_; }
    void setIconName(const QString& value);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize value);
    FluentStatus status() const { return status_; }
    void setStatus(FluentStatus value);
    Appearance appearance() const { return appearance_; }
    void setAppearance(Appearance value);
    Shape shape() const { return shape_; }
    void setShape(Shape value);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void textChanged(const QString& value);
    void iconNameChanged(const QString& value);
    void controlSizeChanged(FluentSize value);
    void statusChanged(FluentStatus value);
    void appearanceChanged(Appearance value);
    void shapeChanged(Shape value);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString text_;
    QString iconName_;
    FluentSize size_ = FluentSize::Medium;
    FluentStatus status_ = FluentStatus::Neutral;
    Appearance appearance_ = Appearance::Tint;
    Shape shape_ = Shape::Pill;
};

}} // namespace vizkit::fluent
