#include <vizkit/topology/TopologyWidget.h>
#include "DemoAccess.h"
#include "../OffscreenPlatform.h"

#include <QApplication>

using namespace vizkit::topology;

int main(int argc,char** argv) {
    const bool capture=argc>1&&QString::fromLocal8Bit(argv[1])=="--capture-frames";
    const bool smoke=argc>1&&QString::fromLocal8Bit(argv[1])=="--smoke";
    if(smoke||capture) {
        vizkit::examples::useOffscreenPlatform();
        qSetGlobalQHashSeed(0);
    }
    if(capture) {
        QCoreApplication::setAttribute(Qt::AA_DisableHighDpiScaling);
    } else {
        QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    }
    QApplication app(argc,argv);
    QCoreApplication::setApplicationName("VizKit");
    const auto args=app.arguments();
    const auto option=[&](const QString& name,int fallback,int minimum,int maximum) {
        const int index=args.indexOf(name);
        bool ok=false;
        const int value=index>=0?args.value(index+1).toInt(&ok):fallback;
        return ok?qBound(minimum,value,maximum):fallback;
    };
    if(smoke&&args.size()>3) return 2;
    bool countOk=false,fpsOk=false;
    const int count=capture?args.value(3).toInt(&countOk):0;
    const int fps=capture?args.value(4).toInt(&fpsOk):0;
    if(capture&&(args.size()!=5||args[2].isEmpty()||!countOk||!fpsOk||count<=0||fps<=0)) {
        qCritical("Usage: VizKitTopologyDemo --capture-frames <dir> <count> <fps>");
        return 2;
    }
    const int publisherMs=option("--publisher-ms",500,20,2000);
    SimulatedNetworkSource publisher(publisherMs);
    double captureTime=0;
    TopologyWidget window(publisher,[&]{return capture?captureTime:publisher.simulatedTime();},
                  option("--render-ms",33,10,1000),publisherMs,
                  smoke||capture?1000:option("--stale-periods",5,1,1000),
                  [&publisher](int ms){publisher.setPeriod(ms);});
    if(smoke||capture) window.setAttribute(Qt::WA_DontShowOnScreen);
    window.setWindowTitle("VizKit - Network topology");
    window.resize(capture?QSize(1200,740):QSize(1180,730));
    window.show();
    if(smoke||capture) QApplication::processEvents();
    if(capture) return detail::DemoAccess::captureFrames(window,args[2],count,fps,captureTime)?0:1;
    if(smoke) {
        const auto dir=args.size()==3?args[2]:qEnvironmentVariable("TOPOLOGY_PREVIEW_DIR","build/previews");
        return detail::DemoAccess::smoke(window,dir)?0:1;
    }
    window.start();
    return app.exec();
}
