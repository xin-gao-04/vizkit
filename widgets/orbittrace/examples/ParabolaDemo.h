#pragma once

#include <vizkit/orbittrace/TrajectoryCanvas.h>

#include <algorithm>

namespace vizkit { namespace orbittrace { namespace demo {

// Synthetic coordinates for the standalone example. The host widget supplies no data of its own.
class ParabolaDemo
{
public:
    // Both traces use elapsed time since the window started. Return true when both have ended.
    bool submit(TrajectoryCanvas& canvas, double elapsed)
    {
        constexpr double delay = 2.0;
        constexpr double duration = 8.0;
        for (int track = 0; track < 2; ++track) {
            const double start = track * delay;
            const double end = start + duration;
            if (elapsed < start || m_previous >= end)
                continue;
            if (m_previous < start)
                canvas.appendTrackSample(track, {start, position(track, 0.0)});
            const double now = std::min(elapsed, end);
            if (now > start && now > m_previous)
                canvas.appendTrackSample(track, {now, position(track, (now - start) / duration)});
        }
        m_previous = elapsed;
        return elapsed >= delay + duration;
    }

private:
    static QVector3D position(int track, double u)
    {
        const double height = track == 0 ? 19.0 : 14.0;
        return QVector3D(float(-22.0 + 44.0 * u), float(-8.0 + 15.0 * track + 5.0 * u),
                         float(4.0 * height * u * (1.0 - u)));
    }

    double m_previous = -1.0;
};

}}} // namespace vizkit::orbittrace::demo
