#pragma once

#include <QDate>
#include <QWidget>

class QTableWidget;

namespace vizkit { namespace fluent {

class FluentLabel;
class FluentButton;

class FluentCalendar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QDate selectedDate READ selectedDate WRITE setSelectedDate NOTIFY selectedDateChanged)
    Q_PROPERTY(QDate displayedMonth READ displayedMonth WRITE setDisplayedMonth NOTIFY displayedMonthChanged)
public:
    explicit FluentCalendar(QWidget* parent = nullptr);
    QDate selectedDate() const { return selected_; }
    void setSelectedDate(const QDate& date);
    QDate displayedMonth() const { return month_; }
    void setDisplayedMonth(const QDate& date);
    QDate minimumDate() const { return minimum_; }
    QDate maximumDate() const { return maximum_; }
    void setDateRange(const QDate& first, const QDate& last);

signals:
    void selectedDateChanged(const QDate& date);
    void displayedMonthChanged(const QDate& month);
    void dateActivated(const QDate& date);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    void updateGrid();
    void moveCursor(const QDate& date);
    void choose(const QDate& date);
    QDate dateAt(int row, int column) const;

    FluentLabel* heading_;
    FluentButton* previous_;
    FluentButton* next_;
    FluentLabel* weekdays_[7];
    QTableWidget* grid_;
    QDate minimum_{1, 1, 1};
    QDate maximum_{9999, 12, 31};
    QDate selected_;
    QDate month_;
    QDate cursor_;
};

}} // namespace vizkit::fluent
