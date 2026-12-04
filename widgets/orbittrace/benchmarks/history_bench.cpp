#include <vizkit/orbittrace/TrajectoryCanvas.h>
#include "OffscreenPlatform.h"
#include <QApplication>
#include <QElapsedTimer>
#include <algorithm>
#include <array>
#include <cstdio>

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication app(argc, argv);
    constexpr int samples = 500000;
    constexpr int retained = 128;
    std::array<double, 9> times{};
    for (double& ms : times) {
        vizkit::orbittrace::TrajectoryCanvas canvas;
        canvas.setRangeLocked(true);
        for (int i = 0; i < samples; ++i) {
            if (!canvas.appendLabSample({double(i), QVector3D(float(i), 0, 0)}))
                return 1;
        }
        QElapsedTimer timer;
        timer.start();
        const bool accepted = canvas.setHistoryDuration(retained - 1);
        ms = timer.nsecsElapsed() / 1e6;
        if (!accepted || canvas.labSampleCount() != retained)
            return 1;
    }
    std::sort(times.begin(), times.end());
    std::printf("Trim %d samples to %d: %.3f ms (median of %zu runs)\n",
                samples, retained, times[times.size() / 2], times.size());
}
