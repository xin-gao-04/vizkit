#pragma once

#include <QString>

namespace vizkit { namespace topology {

class INetworkSource;
class TopologyWidget;

namespace demo {
bool smoke(TopologyWidget& widget,INetworkSource& source,const QString& dir);
bool captureFrames(TopologyWidget& widget,const QString& dir,int count,int fps,double& simulatedTime);
}

}} // namespace vizkit::topology
