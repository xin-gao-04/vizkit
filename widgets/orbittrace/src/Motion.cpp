#include <vizkit/orbittrace/Motion.h>

#include <algorithm>
#include <cmath>

namespace vizkit { namespace orbittrace {

namespace {
constexpr double radiansPerDegree = 0.01745329251994329577;
constexpr double metersPerDegree = 6371008.8 * radiansPerDegree;

double wrapLongitude(double degrees)
{
    double wrapped = std::fmod(degrees + 180.0, 360.0);
    if (wrapped < 0.0)
        wrapped += 360.0;
    return wrapped - 180.0;
}

double metersPerLongitudeDegree(const GeographicFrame& frame)
{
    return metersPerDegree * std::cos(frame.latitudeDeg * radiansPerDegree);
}

int decimalPlaces(double step, int limit)
{
    if (!std::isfinite(step) || step <= 0.0)
        return limit;
    return std::min(limit, std::max(0, int(std::ceil(-std::log10(step))) + 1));
}
}

double GeographicFrame::longitudeAt(double eastMeters) const
{
    return wrapLongitude(longitudeDeg + eastMeters / metersPerLongitudeDegree(*this));
}

double GeographicFrame::latitudeAt(double northMeters) const
{
    return latitudeDeg + northMeters / metersPerDegree;
}

double GeographicFrame::altitudeAt(double upMeters) const
{
    return altitudeMeters + upMeters;
}

QString GeographicFrame::axisLabel(int axis, double value, double step) const
{
    if (axis == 2)
        return QString::number(altitudeAt(value), 'f', decimalPlaces(std::abs(step), 3)) + QStringLiteral(" m");
    const bool longitude = axis == 0;
    const double degrees = longitude ? longitudeAt(value) : latitudeAt(value);
    const char hemisphere = longitude ? (degrees < 0 ? 'W' : 'E') : (degrees < 0 ? 'S' : 'N');
    return QString::number(std::abs(degrees), 'f', 6)
           + QChar(0x00B0) + QLatin1Char(hemisphere);
}

}} // namespace vizkit::orbittrace
