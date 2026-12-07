#pragma once

#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QTimer>

class QLabel;
class QWidget;

namespace vizkit { namespace fluent {

class FluentPopupSurface;

// Owned by the target. Automatic mode opens on hover or keyboard focus.
class FluentToolTip : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)

public:
    explicit FluentToolTip(QWidget* target, const QString& text = QString(), bool automatic = true);
    ~FluentToolTip() override;
    QString text() const { return text_; }
    void setText(const QString& text);
    bool isVisible() const;
    void showNear(const QRect& anchorRect);

public slots:
    void showNow();
    void hide();

signals:
    void textChanged(const QString& text);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QWidget* target_;
    QPointer<FluentPopupSurface> popup_;
    QLabel* label_;
    QString text_;
    QRect anchorRect_;
    QTimer delay_;
};

}} // namespace vizkit::fluent
