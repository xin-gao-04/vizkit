#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QPixmap>
#include <QWidget>

namespace vizkit { namespace fluent {

class FluentAvatar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString initials READ initials WRITE setInitials NOTIFY initialsChanged)
    Q_PROPERTY(QPixmap image READ image WRITE setImage NOTIFY imageChanged)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged)
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(Shape shape READ shape WRITE setShape NOTIFY shapeChanged)
    Q_PROPERTY(Presence presence READ presence WRITE setPresence NOTIFY presenceChanged)

public:
    enum class Shape { Circular, Square };
    Q_ENUM(Shape)
    enum class Presence { None, Available, Away, Busy, Offline };
    Q_ENUM(Presence)

    explicit FluentAvatar(QWidget* parent = nullptr);
    QString initials() const { return initials_; }
    void setInitials(const QString& value);
    QPixmap image() const { return image_; }
    void setImage(const QPixmap& value);
    QString iconName() const { return iconName_; }
    void setIconName(const QString& value);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize value);
    Shape shape() const { return shape_; }
    void setShape(Shape value);
    Presence presence() const { return presence_; }
    void setPresence(Presence value);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void initialsChanged(const QString& value);
    void imageChanged(const QPixmap& value);
    void iconNameChanged(const QString& value);
    void controlSizeChanged(FluentSize value);
    void shapeChanged(Shape value);
    void presenceChanged(Presence value);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString initials_;
    QPixmap image_;
    QString iconName_;
    FluentSize size_ = FluentSize::Medium;
    Shape shape_ = Shape::Circular;
    Presence presence_ = Presence::None;
};

}} // namespace vizkit::fluent
