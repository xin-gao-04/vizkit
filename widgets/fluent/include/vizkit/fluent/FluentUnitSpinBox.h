#pragma once

#include <vizkit/fluent/FluentTextInput.h>
#include <vizkit/fluent/FluentUnitTable.h>
#include <limits>

class QLabel;

namespace vizkit { namespace fluent {

class FluentUnitSpinBox : public FluentTextInput
{
    Q_OBJECT
    Q_PROPERTY(double value READ value WRITE setValue NOTIFY valueChanged)
    Q_PROPERTY(QString unitCategory READ unitCategory WRITE setUnitCategory NOTIFY unitCategoryChanged)
    Q_PROPERTY(QString displayUnit READ displayUnit WRITE setDisplayUnit NOTIFY displayUnitChanged)

public:
    explicit FluentUnitSpinBox(QWidget* parent = nullptr);

    // Value, range and step use the category's base unit.
    double value() const { return value_; }
    double minimum() const { return minimum_; }
    double maximum() const { return maximum_; }
    void setRange(double minimum, double maximum);
    double singleStep() const { return step_; }
    void setSingleStep(double step);
    int decimals() const { return decimals_; }
    void setDecimals(int decimals);

    QString unitCategory() const { return category_.name; }
    void setUnitCategory(const QString& category);
    QString displayUnit() const { return unit_; }
    void setDisplayUnit(const QString& unit);

public slots:
    void setValue(double value);

signals:
    void valueChanged(double baseValue);
    void unitCategoryChanged(const QString& category);
    void displayUnitChanged(const QString& unit);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    void updateDisplay();
    void applyValue(double value, FluentValidation validation);
    void finishInput(double step = 0.0);
    double stepFor(Qt::KeyboardModifiers modifiers) const;

    FluentUnitCategory category_;
    QString unit_;
    QString displayedUnit_;
    QString displayedText_;
    QPointer<QLabel> unitLabel_;
    double value_ = 0.0;
    double minimum_ = std::numeric_limits<double>::lowest();
    double maximum_ = std::numeric_limits<double>::max();
    double step_ = 1.0;
    int decimals_ = 2;
    int wheelDelta_ = 0;
    int scrubX_ = 0;
    int scrubRemainder_ = 0;
    bool scrubbing_ = false;
};

}} // namespace vizkit::fluent
