#pragma once

#include <QString>

namespace vizkit { namespace topology {

class TopologyWidget;

namespace detail {
struct DemoAccess {
    static bool smoke(TopologyWidget& widget, const QString& dir);
    static bool captureFrames(TopologyWidget& widget, const QString& dir, int count,
                              int fps, double& simulatedTime);
};
}

}} // namespace vizkit::topology
