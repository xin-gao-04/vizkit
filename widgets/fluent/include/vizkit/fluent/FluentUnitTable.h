#pragma once

#include <QStringList>
#include <QVector>

namespace vizkit { namespace fluent {

struct FluentUnit
{
    QString symbol;
    QStringList aliases;
    double factor = 1.0;
    double offset = 0.0;
};

struct FluentUnitCategory
{
    QString name;
    QString baseUnit;
    QVector<FluentUnit> units;

    const FluentUnit* findUnit(const QString& symbolOrAlias) const;
    // base = input * factor + offset
    bool toBase(double input, const QString& unit, double* base) const;
    bool fromBase(double base, const QString& unit, double* output) const;
    // A bare number uses defaultUnit. Numbers use a decimal point and optional comma grouping.
    bool parse(const QString& text, const QString& defaultUnit, double* base) const;
};

class FluentUnitTable
{
public:
    // Register on the GUI thread before assigning a category to a control.
    // Category names are unique and registrations are kept for the life of the application.
    static bool registerCategory(const FluentUnitCategory& category);
    static FluentUnitCategory category(const QString& name);
};

}} // namespace vizkit::fluent
