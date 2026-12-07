#pragma once

#include <vizkit/fluent/FluentInfoBar.h>
#include <QPointer>
#include <QVector>

namespace vizkit { namespace fluent {

class FluentToast : public FluentInfoBar
{
    Q_OBJECT
public:
    explicit FluentToast(QWidget* parent = nullptr);
};

class FluentToastManager : public QObject
{
    Q_OBJECT
public:
    explicit FluentToastManager(QWidget* window);
    ~FluentToastManager() override;
    FluentToast* post(const QString& title, const QString& message,
                      FluentInfoBar::Severity severity = FluentInfoBar::Severity::Info,
                      int milliseconds = 4000);
    int count() const;

signals:
    void countChanged(int count);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void arrange();
    QPointer<QWidget> window_;
    QVector<QPointer<FluentToast>> toasts_;
};

}} // namespace vizkit::fluent
