#include "DemoCommands.h"
#include "DemoAccess.h"
#include <vizkit/topology/NetworkSnapshot.h>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QLabel>
#include <QLayout>
#include <utility>

namespace vizkit { namespace topology { namespace demo {

bool captureFrames(TopologyWidget& widget,const QString& path,int count,int fps,double& simulatedTime) {
    const QDir dir(path);
    if(!QDir().mkpath(dir.absolutePath())) return false;
    const auto controls=detail::DemoAccess::controls(widget);
    auto& receiver=detail::DemoAccess::receiver(widget);
    const int simulationStepMs=500;
    controls.showHeat->setChecked(true);
    controls.showFlow->setChecked(true);
    controls.showGlow->setChecked(true);
    controls.networkPicker->setCurrentIndex(0);

    unsigned lastPublishedStep=0;
    for(int i=0;i<count;++i) {
        const auto timeMs=qint64(i)*1000/fps;
        detail::DemoAccess::setFrameTime(widget,timeMs);
        const unsigned step=unsigned(timeMs/simulationStepMs)+1;
        if(step!=lastPublishedStep) {
            simulatedTime=step;
            SimulatedNetworkSource::publishFrame(receiver,step,42);
            auto snapshot=receiver.buffer().acquire();
            if(!snapshot||snapshot->networks.size()!=7) return false;
            detail::DemoAccess::showSnapshot(widget,std::move(snapshot));
            lastPublishedStep=step;
        }
        controls.readout->setText(QString("Snapshot v%1     Sim time %2     Capture %3 ms")
            .arg(detail::DemoAccess::renderedSnapshot(widget)->version).arg(step).arg(timeMs));
        controls.surface->layout()->invalidate();
        controls.surface->layout()->activate();
        const auto filename=QString("frame_%1.png").arg(qint64(i)+1,4,10,QChar('0'));
        if(!controls.surface->grab().save(dir.filePath(filename),"PNG")) return false;
    }
    return true;
}

}}} // namespace vizkit::topology::demo
