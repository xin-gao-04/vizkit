#include <vizkit/fluent/FluentAxis.h>

#include <QDateTime>
#include <cmath>
#include <limits>

namespace vizkit { namespace fluent {
namespace {

constexpr qint64 second = 1000;
constexpr qint64 minute = 60 * second;
constexpr qint64 hour = 60 * minute;
constexpr qint64 day = 24 * hour;
constexpr double lowestDate = -62135596800000.0; // 0001-01-01 UTC
constexpr double highestDate = 253402300799999.0; // 9999-12-31 UTC

double finiteValue(double value)
{
    const double limit = (std::numeric_limits<double>::max)();
    return qBound(-limit, value, limit);
}

double niceStep(double rough)
{
    if (rough <= 0)
        return 0;
    const double power = std::pow(10.0, std::floor(std::log10(rough)));
    for (double multiple : {1.0, 2.0, 5.0, 10.0}) {
        const double step = multiple * power;
        if (step >= rough)
            return step;
    }
    return 0;
}

double timeStep(double rough)
{
    constexpr qint64 steps[] = {
        1, 2, 5, 10, 20, 50, 100, 200, 500,
        second, 2 * second, 5 * second, 10 * second, 15 * second, 30 * second,
        minute, 2 * minute, 5 * minute, 10 * minute, 15 * minute, 30 * minute,
        hour, 2 * hour, 3 * hour, 6 * hour, 12 * hour, day, 2 * day, 7 * day, 14 * day
    };
    for (qint64 step : steps) {
        if (static_cast<double>(step) >= rough)
            return static_cast<double>(step);
    }
    return niceStep(rough / day) * day;
}

} // namespace

FluentChartRange FluentAxis::normalized(FluentChartRange range)
{
    if (!std::isfinite(range.minimum) || !std::isfinite(range.maximum))
        return {};
    if (range.minimum > range.maximum)
        qSwap(range.minimum, range.maximum);
    if (range.minimum == range.maximum) {
        const double value = range.minimum;
        const double pad = value == 0 ? 1 : std::abs(value) * 0.05;
        range = {finiteValue(value - pad), finiteValue(value + pad)};
        if (range.minimum == range.maximum) {
            range.minimum = std::nextafter(value, -(std::numeric_limits<double>::max)());
            range.maximum = std::nextafter(value, (std::numeric_limits<double>::max)());
        }
    }
    return range;
}

FluentChartRange FluentAxis::padded(FluentChartRange range, double amount)
{
    if (range.minimum == range.maximum)
        return normalized(range);
    range = normalized(range);
    const double pad = range.maximum * amount - range.minimum * amount;
    return {finiteValue(range.minimum - pad), finiteValue(range.maximum + pad)};
}

double FluentAxis::fraction(FluentChartRange range, double value)
{
    const double width = range.maximum - range.minimum;
    if (std::isfinite(width))
        return width > 0 ? (value - range.minimum) / width : 0;
    return (value / 2 - range.minimum / 2) / (range.maximum / 2 - range.minimum / 2);
}

double FluentAxis::valueAt(FluentChartRange range, double position)
{
    const double width = range.maximum - range.minimum;
    if (!std::isfinite(width))
        return range.minimum * (1 - position) + range.maximum * position;
    if (position > 0.5)
        return range.maximum - width * (1 - position);
    return range.minimum + width * position;
}

int FluentAxis::targetTickCount(qreal length, qreal labelSpacing)
{
    return static_cast<int>(qBound(qreal(2), length / qMax(qreal(1), labelSpacing) + 1, qreal(12)));
}

QVector<FluentAxisTick> FluentAxis::ticks(FluentChartRange range, int targetCount) const
{
    if (scale == Scale::Time && range.minimum == range.maximum && std::isfinite(range.minimum))
        range = {range.minimum - second / 2, range.maximum + second / 2};
    range = normalized(range);
    if (scale == Scale::Time) {
        range.minimum = qMax(range.minimum, lowestDate);
        range.maximum = qMin(range.maximum, highestDate);
        if (range.minimum > range.maximum)
            return {};
    }
    const int target = qBound(2, targetCount, 12);
    const double width = range.maximum - range.minimum;
    const double rough = std::isfinite(width) ? width / (target - 1)
        : range.maximum / target - range.minimum / target;
    const double step = scale == Scale::Time ? timeStep(rough) : niceStep(rough);
    QVector<FluentAxisTick> result;
    const auto label = [this, width, step](double value) {
        if (scale == Scale::Time && width > day && step < day) {
            const auto time = QDateTime::fromMSecsSinceEpoch(qRound64(value), Qt::UTC);
            return time.toString(QStringLiteral("MM-dd HH:mm"));
        }
        return format(value, step);
    };
    if (step > 0 && std::isfinite(step)) {
        const double first = std::ceil(range.minimum / step);
        for (int i = 0; i <= target; ++i) {
            const double value = (first + i) * step;
            if (value > range.maximum || !std::isfinite(value))
                break;
            if (value >= range.minimum && (result.isEmpty() || value > result.last().value))
                result.append({value, label(value)});
        }
    }
    if (result.isEmpty()) {
        result.append({range.minimum, label(range.minimum)});
        if (range.maximum > range.minimum)
            result.append({range.maximum, label(range.maximum)});
    }
    return result;
}

QString FluentAxis::format(double value, double interval) const
{
    if (!std::isfinite(value))
        return {};
    if (scale == Scale::Time) {
        if (value < lowestDate || value > highestDate)
            return {};
        const auto time = QDateTime::fromMSecsSinceEpoch(qRound64(value), Qt::UTC);
        if (interval <= 0)
            return time.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz 'UTC'"));
        if (interval < second)
            return time.toString(QStringLiteral("HH:mm:ss.zzz"));
        if (interval < minute)
            return time.toString(QStringLiteral("HH:mm:ss"));
        if (interval < day)
            return time.toString(QStringLiteral("HH:mm"));
        return time.toString(QStringLiteral("yyyy-MM-dd"));
    }

    const double magnitude = std::abs(value);
    QString number;
    if (precision >= 0) {
        number = QString::number(value, 'f', qMin(precision, 15));
    } else if (interval <= 0 || !std::isfinite(interval)) {
        number = QString::number(value, 'g', 8);
    } else if (magnitude >= 1e8 || interval < 1e-6) {
        const double digits = magnitude > 0 ? std::log10(magnitude) - std::log10(interval) + 2 : 1;
        number = QString::number(value, 'g', static_cast<int>(qBound(1.0, std::ceil(digits), 17.0)));
    } else {
        const int decimals = qMax(0, static_cast<int>(-std::floor(std::log10(interval))));
        number = QString::number(value, 'f', decimals);
    }
    return unit.isEmpty() ? number : number + QLatin1Char(' ') + unit;
}

}} // namespace vizkit::fluent
