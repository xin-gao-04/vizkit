#pragma once

#include <QColor>
#include <QString>
#include <QVector3D>

namespace vizkit { namespace orbittrace {

enum class TrajectoryTheme { Light, Dark };

// Preserve the source series color; adjust only the drawn color for contrast.
inline QColor trajectoryDisplayColor(QColor color, TrajectoryTheme theme)
{
    const int brightness = qGray(color.rgb());
    if (theme == TrajectoryTheme::Light && brightness > 130)
        return color.darker((100 * brightness + 129) / 130);
    if (theme == TrajectoryTheme::Dark && brightness < 75) {
        const int lift = 75 - brightness;
        return QColor(qMin(255, color.red() + lift), qMin(255, color.green() + lift),
                      qMin(255, color.blue() + lift), color.alpha());
    }
    return color;
}

struct MotionSample {
    double time;
    QVector3D position;
};

// Equirectangular local display frame. Input angles are decimal degrees.
// Altitudes must all use the same datum, chosen by the data supplier.
struct GeographicFrame {
    double longitudeDeg = 0;
    double latitudeDeg = 0;
    double altitudeMeters = 0;
    double longitudeAt(double eastMeters) const;
    double latitudeAt(double northMeters) const;
    double altitudeAt(double upMeters) const;
    QString axisLabel(int axis, double localMeters, double stepMeters) const;
};

enum class ViewMode { Perspective, XY, XZ, YZ, Orthographic };

}} // namespace vizkit::orbittrace
