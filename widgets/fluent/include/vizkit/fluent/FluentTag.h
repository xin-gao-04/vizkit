#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QWidget>

namespace vizkit { namespace fluent {

class FluentButton;

class FluentTag : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged)
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(Appearance appearance READ appearance WRITE setAppearance NOTIFY appearanceChanged)
    Q_PROPERTY(bool dismissable READ isDismissable WRITE setDismissable NOTIFY dismissableChanged)

public:
    enum class Appearance { Filled, Outline, Brand };
    Q_ENUM(Appearance)

    explicit FluentTag(QWidget* parent = nullptr);
    explicit FluentTag(const QString& text, QWidget* parent = nullptr);
    QString text() const { return text_; }
    void setText(const QString& value);
    QString iconName() const { return iconName_; }
    void setIconName(const QString& value);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize value);
    Appearance appearance() const { return appearance_; }
    void setAppearance(Appearance value);
    bool isDismissable() const { return dismissable_; }
    void setDismissable(bool value);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void textChanged(const QString& value);
    void iconNameChanged(const QString& value);
    void controlSizeChanged(FluentSize value);
    void appearanceChanged(Appearance value);
    void dismissableChanged(bool value);
    void dismissed();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void placeDismissButton();
    FluentButton* dismiss_;
    QString text_;
    QString iconName_;
    FluentSize size_ = FluentSize::Medium;
    Appearance appearance_ = Appearance::Filled;
    bool dismissable_ = false;
};

}} // namespace vizkit::fluent
