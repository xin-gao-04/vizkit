#pragma once

#include <vizkit/fluent/FluentTextInput.h>
#include <QDate>

namespace vizkit { namespace fluent {

class FluentCalendar;
class FluentPopupSurface;

class FluentDatePicker : public FluentTextInput
{
    Q_OBJECT
    Q_PROPERTY(QDate date READ date WRITE setDate NOTIFY dateChanged)
public:
    explicit FluentDatePicker(QWidget* parent = nullptr);
    QDate date() const { return date_; }
    void setDate(const QDate& date);
    void setDateRange(const QDate& first, const QDate& last);
    FluentCalendar* calendar() const { return calendar_; }

public slots:
    void showPopup();

signals:
    void dateChanged(const QDate& date);
    void dateActivated(const QDate& date);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void commit();
    void refreshText();
    QString format() const;
    FluentPopupSurface* popup_;
    FluentCalendar* calendar_;
    QDate date_;
};

}} // namespace vizkit::fluent
