#pragma once

#include <vizkit/fluent/FluentTextInput.h>
#include <QTime>

namespace vizkit { namespace fluent {

class FluentPopupSurface;
class FluentSpinBox;

class FluentTimePicker : public FluentTextInput
{
    Q_OBJECT
    Q_PROPERTY(QTime time READ time WRITE setTime NOTIFY timeChanged)
public:
    explicit FluentTimePicker(QWidget* parent = nullptr);
    QTime time() const { return time_; }
    void setTime(const QTime& time);

public slots:
    void showPopup();

signals:
    void timeChanged(const QTime& time);
    void timeActivated(const QTime& time);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void commit();
    void refreshText();
    void acceptPopup();
    FluentPopupSurface* popup_;
    FluentSpinBox* hours_;
    FluentSpinBox* minutes_;
    QTime time_;
};

}} // namespace vizkit::fluent
