#pragma once

#include <vizkit/fluent/FluentFlyout.h>

class QHBoxLayout;

namespace vizkit { namespace fluent {

class FluentLabel;

class FluentTeachingTip : public FluentFlyout
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString message READ message WRITE setMessage NOTIFY messageChanged)

public:
    explicit FluentTeachingTip(QWidget* parent = nullptr);
    QString title() const;
    void setTitle(const QString& title);
    QString message() const;
    void setMessage(const QString& message);
    void addActionWidget(QWidget* widget);

signals:
    void titleChanged(const QString& title);
    void messageChanged(const QString& message);

private:
    using FluentFlyout::setContentWidget;
    FluentLabel* title_;
    FluentLabel* message_;
    QHBoxLayout* actions_;
};

}} // namespace vizkit::fluent
