#pragma once

#include <QString>
#include <QVector>

namespace vizkit { namespace fluent {

struct FluentChartRange
{
    double minimum = 0;
    double maximum = 1;

    bool operator==(FluentChartRange other) const
    { return minimum == other.minimum && maximum == other.maximum; }
    bool operator!=(FluentChartRange other) const { return !(*this == other); }
};

struct FluentAxisTick
{
    double value;
    QString label;
};

struct FluentAxis
{
    enum class Scale { Numeric, Time };
    Scale scale = Scale::Numeric;
    QString unit;
    int precision = -1; // Automatic precision follows the tick interval.

    QVector<FluentAxisTick> ticks(FluentChartRange range, int targetCount) const;
    QString format(double value, double interval = 0) const;
    static int targetTickCount(qreal length, qreal labelSpacing);
    static FluentChartRange normalized(FluentChartRange range);
    static FluentChartRange padded(FluentChartRange range, double fraction);
    static double fraction(FluentChartRange range, double value);
    static double valueAt(FluentChartRange range, double fraction);
};

}} // namespace vizkit::fluent
