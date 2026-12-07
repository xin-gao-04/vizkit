#include <vizkit/fluent/FluentUnitTable.h>

#include <QHash>
#include <QRegularExpression>
#include <QReadWriteLock>
#include <cmath>

namespace vizkit { namespace fluent {
namespace {

QReadWriteLock& categoryLock()
{
    static QReadWriteLock lock;
    return lock;
}

QHash<QString, FluentUnitCategory>& categories()
{
    static QHash<QString, FluentUnitCategory> table = {
        {QStringLiteral("length"), {QStringLiteral("length"), QStringLiteral("m"), {
            {QStringLiteral("mm"), {QStringLiteral("millimeter"), QStringLiteral("millimeters")}, 0.001},
            {QStringLiteral("cm"), {QStringLiteral("centimeter"), QStringLiteral("centimeters")}, 0.01},
            {QStringLiteral("m"), {QStringLiteral("meter"), QStringLiteral("meters"), QStringLiteral("metre"), QStringLiteral("metres")}},
            {QStringLiteral("km"), {QStringLiteral("kilometer"), QStringLiteral("kilometers"), QStringLiteral("kilometre"), QStringLiteral("kilometres")}, 1000.0},
            {QStringLiteral("in"), {QStringLiteral("inch"), QStringLiteral("inches")}, 0.0254},
            {QStringLiteral("ft"), {QStringLiteral("foot"), QStringLiteral("feet")}, 0.3048},
            {QStringLiteral("mi"), {QStringLiteral("mile"), QStringLiteral("miles")}, 1609.344},
            {QStringLiteral("nmi"), {QStringLiteral("nautical mile"), QStringLiteral("nautical miles")}, 1852.0}
        }}},
        {QStringLiteral("time"), {QStringLiteral("time"), QStringLiteral("s"), {
            {QStringLiteral("ms"), {QStringLiteral("millisecond"), QStringLiteral("milliseconds")}, 0.001},
            {QStringLiteral("s"), {QStringLiteral("sec"), QStringLiteral("second"), QStringLiteral("seconds")}},
            {QStringLiteral("min"), {QStringLiteral("minute"), QStringLiteral("minutes")}, 60.0},
            {QStringLiteral("h"), {QStringLiteral("hr"), QStringLiteral("hour"), QStringLiteral("hours")}, 3600.0}
        }}},
        {QStringLiteral("angle"), {QStringLiteral("angle"), QStringLiteral("deg"), {
            {QStringLiteral("deg"), {QStringLiteral("\u00b0"), QStringLiteral("degree"), QStringLiteral("degrees")}},
            {QStringLiteral("rad"), {QStringLiteral("radian"), QStringLiteral("radians")}, 57.29577951308232}
        }}},
        {QStringLiteral("speed"), {QStringLiteral("speed"), QStringLiteral("m/s"), {
            {QStringLiteral("m/s"), {QStringLiteral("mps")}},
            {QStringLiteral("km/h"), {QStringLiteral("kph"), QStringLiteral("kmh")}, 1.0 / 3.6},
            {QStringLiteral("kn"), {QStringLiteral("kt"), QStringLiteral("knot"), QStringLiteral("knots")}, 1852.0 / 3600.0},
            {QStringLiteral("mph"), {QStringLiteral("mi/h")}, 0.44704}
        }}},
        {QStringLiteral("frequency"), {QStringLiteral("frequency"), QStringLiteral("Hz"), {
            {QStringLiteral("Hz"), {QStringLiteral("hertz")}},
            {QStringLiteral("kHz"), {QStringLiteral("kilohertz")}, 1000.0},
            {QStringLiteral("MHz"), {QStringLiteral("megahertz")}, 1000000.0},
            {QStringLiteral("GHz"), {QStringLiteral("gigahertz")}, 1000000000.0}
        }}}
    };
    return table;
}

bool storeFinite(double value, double* output)
{
    if (!output || !std::isfinite(value))
        return false;
    *output = value;
    return true;
}

} // namespace

const FluentUnit* FluentUnitCategory::findUnit(const QString& symbolOrAlias) const
{
    const auto key = symbolOrAlias.trimmed();
    for (const auto& unit : units) {
        if (unit.symbol == key)
            return &unit;
    }
    for (const auto& unit : units) {
        if (unit.aliases.contains(key, Qt::CaseInsensitive))
            return &unit;
    }
    return nullptr;
}

bool FluentUnitCategory::toBase(double input, const QString& unit, double* base) const
{
    const auto* found = findUnit(unit);
    return found && storeFinite(input * found->factor + found->offset, base);
}

bool FluentUnitCategory::fromBase(double base, const QString& unit, double* output) const
{
    const auto* found = findUnit(unit);
    return found && storeFinite((base - found->offset) / found->factor, output);
}

bool FluentUnitCategory::parse(const QString& text, const QString& defaultUnit, double* base) const
{
    static const QRegularExpression pattern(QStringLiteral(
        R"(\A([+-]?(?:(?:[0-9]{1,3}(?:,[0-9]{3})+|[0-9]+)(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)\s*(\S.*)?\z)"));
    const auto match = pattern.match(text.trimmed());
    if (!match.hasMatch())
        return false;
    auto number = match.captured(1);
    number.remove(QLatin1Char(','));
    bool valid = false;
    const double input = number.toDouble(&valid);
    const auto suffix = match.captured(2);
    return valid && toBase(input, suffix.isEmpty() ? defaultUnit : suffix, base);
}

bool FluentUnitTable::registerCategory(const FluentUnitCategory& category)
{
    if (category.name.isEmpty() || category.name.trimmed() != category.name)
        return false;
    QHash<QString, int> symbols;
    QHash<QString, int> aliases;
    bool hasBaseUnit = false;
    for (int i = 0; i < category.units.size(); ++i) {
        const auto& unit = category.units[i];
        if (unit.symbol.isEmpty() || unit.symbol.trimmed() != unit.symbol || symbols.contains(unit.symbol) ||
            unit.factor <= 0.0 || !std::isfinite(unit.factor) || !std::isfinite(unit.offset))
            return false;
        symbols.insert(unit.symbol, i);
        for (const auto& alias : unit.aliases) {
            const auto key = alias.toCaseFolded();
            if (alias.isEmpty() || alias.trimmed() != alias || aliases.value(key, i) != i)
                return false;
            aliases.insert(key, i);
        }
        if (unit.symbol == category.baseUnit)
            hasBaseUnit = unit.factor == 1.0 && unit.offset == 0.0;
    }
    if (!hasBaseUnit)
        return false;
    for (auto symbol = symbols.cbegin(); symbol != symbols.cend(); ++symbol) {
        if (aliases.value(symbol.key().toCaseFolded(), symbol.value()) != symbol.value())
            return false;
    }
    const QWriteLocker lock(&categoryLock());
    auto& table = categories();
    if (table.contains(category.name))
        return false;
    table.insert(category.name, category);
    return true;
}

FluentUnitCategory FluentUnitTable::category(const QString& name)
{
    const QReadLocker lock(&categoryLock());
    return categories().value(name);
}

}} // namespace vizkit::fluent
