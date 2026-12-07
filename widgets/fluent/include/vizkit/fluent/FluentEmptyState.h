#pragma once

#include <QWidget>

class QVBoxLayout;

namespace vizkit { namespace fluent {

class FluentButton;
class FluentLabel;

class FluentEmptyState : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString description READ description WRITE setDescription NOTIFY descriptionChanged)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged)
    Q_PROPERTY(QString actionText READ actionText WRITE setActionText NOTIFY actionTextChanged)

public:
    explicit FluentEmptyState(QWidget* parent = nullptr);
    QString title() const;
    QString description() const;
    QString iconName() const { return iconName_; }
    QString actionText() const;
    void setTitle(const QString& value);
    void setDescription(const QString& value);
    void setIconName(const QString& value);
    void setActionText(const QString& value);

signals:
    void titleChanged(const QString& value);
    void descriptionChanged(const QString& value);
    void iconNameChanged(const QString& value);
    void actionTextChanged(const QString& value);
    void actionTriggered();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QWidget* iconSlot_;
    FluentLabel* title_;
    FluentLabel* description_;
    FluentButton* action_;
    QString iconName_;
};

}} // namespace vizkit::fluent
