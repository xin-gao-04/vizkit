#include "DemoCommands.h"
#include "DemoAccess.h"
#include "SmokeFixtures.h"
#include <vizkit/topology/LinkGeometry.h>
#include <vizkit/topology/TopologyWidget.h>
#include <QtWidgets>
#include <cmath>

namespace vizkit { namespace topology { namespace demo {
namespace {

void waitForFrames(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms,&loop,&QEventLoop::quit);
    loop.exec();
}

int pulsePixels(const QImage& source) {
    const auto image=source.convertToFormat(QImage::Format_RGB32);
    int total=0;
    for(int y=0;y<image.height();++y) {
        const auto* row=reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for(int x=0;x<image.width();++x) if(row[x]==qRgb(0,108,229)) ++total;
    }
    return total;
}

int differentPixels(const QImage& a,const QImage& b) {
    if(a.isNull()||a.size()!=b.size()) return 0;
    int count=0;
    for(int y=0;y<a.height();++y)
        for(int x=0;x<a.width();++x) if(a.pixel(x,y)!=b.pixel(x,y)) ++count;
    return count;
}

} // namespace

bool smoke(TopologyWidget& widget,INetworkSource& source,const QString& dir) {
    using Access=detail::DemoAccess;
    const auto controls=Access::controls(widget);
    auto* canvas=controls.canvas;
    auto& scene=*canvas->scene();
    auto* networkPicker=controls.networkPicker;
    auto* periodPicker=controls.periodPicker;
    auto* showGlow=controls.showGlow;
    auto* showHeat=controls.showHeat;
    auto* showFlow=controls.showFlow;
    auto& receiver=Access::receiver(widget);
    const auto shown=[&]{return Access::renderedSnapshot(widget);};
    const auto state=[&]{return Access::frameState(widget);};
    const auto panelItems=[&](const QByteArray& key){return Access::panelItems(widget,key);};
    const auto fitView=[&]{Access::fit(widget);};

    if(!QDir().mkpath(dir)) return false;
    QFile proof(QDir(dir).filePath("motion-check.txt"));
    if(!proof.open(QIODevice::WriteOnly|QIODevice::Truncate|QIODevice::Text)) return false;
    QTextStream report(&proof);
#define CHECK(x) do { if(!(x)) { report<<"FAIL at line "<<__LINE__<<": "<<#x<<'\n'; report.flush(); return false; } } while(false)
    const auto image=[&]{return canvas->viewport()->grab().toImage();};
    const auto save=[&](const QImage& picture,const QString& file) {
        return !picture.isNull()&&picture.save(QDir(dir).filePath(file),"PNG");
    };
    const auto waitVersion=[&](quint64 version) {
        QElapsedTimer timeout;
        timeout.start();
        auto snapshot=shown();
        while((!snapshot||snapshot->version<version)&&timeout.elapsed()<3000) {
            waitForFrames(5);
            snapshot=shown();
        }
        return snapshot&&snapshot->version>=version;
    };

    periodPicker->setCurrentIndex(periodPicker->findData(500));
    widget.start();
    CHECK(waitVersion(7)&&shown()->version==7&&shown()->networks.size()==7);
    const QByteArray star="Campus Core";
    networkPicker->setCurrentIndex(networkPicker->findData(star));
    const auto before=panelItems(star);
    CHECK(state().panelCount==1&&!before.nodes.isEmpty());
    const auto first=image();
    QHash<QString,QPointF> original;
    for(auto it=before.nodes.cbegin();it!=before.nodes.cend();++it) original.insert(it.key(),it->item->pos());
    const auto paired=qMakePair(QString("id:1"),QString("id:2"));
    const auto retained=before.cables.value(paired).item;
    QElapsedTimer receiveDeadline;
    receiveDeadline.start();
    while(receiver.buffer().counters().version<14&&receiveDeadline.elapsed()<2000) waitForFrames(5);
    const auto publishTick=state().ticks;
    CHECK(waitVersion(14)&&shown()->version==14&&state().ticks-publishTick<=2);
    source.stop();
    const auto panel=panelItems(star);
    CHECK(panel.nodes.size()==before.nodes.size()+1&&panel.cables.size()==before.cables.size()+1);
    CHECK(panel.nodes.value("id:3").health=="Offline"&&panel.nodes.value("id:8").health=="Online");
    const auto primaryCable=panel.cables.value(paired);
    CHECK(retained&&primaryCable.item==retained&&primaryCable.pairs==4);
    CHECK(primaryCable.forward&&primaryCable.reverse&&arrowheads(retained->path(),true,true).size()==2);
    CHECK(!panel.cables.value(qMakePair(QString("id:1"),QString("id:5"))).forward);
    CHECK(panel.cables.value(qMakePair(QString("id:1"),QString("id:3"))).offline);
    for(auto it=before.nodes.cbegin();it!=before.nodes.cend();++it)
        CHECK(panel.nodes.value(it.key()).item==it->item&&it->item->pos()==original.value(it.key()));
    const int changed=differentPixels(first,image());
    CHECK(changed>100);
    report<<"Packet graph updates: PASS | versions 7 -> 14 | "<<before.nodes.size()<<" -> "<<panel.nodes.size()
          <<" nodes | "<<before.cables.size()<<" -> "<<panel.cables.size()<<" cables | "<<changed
          <<" changed pixels | "<<before.nodes.size()<<" positions preserved | "<<state().ticks-publishTick
          <<" render ticks after receive\n";

    const auto firstT=state().timeMs;
    const auto movingA=image();
    waitForFrames(234);
    const auto movingB=image();
    CHECK(state().timeMs>firstT&&differentPixels(movingA,movingB)>20&&pulsePixels(movingA)>10&&pulsePixels(movingB)>10);
    CHECK(save(movingA,"motion-live-a.png")&&save(movingB,"motion-live-b.png"));
    // Use a fixed flow phase for exact pixel comparisons against different backgrounds.
    Access::setFrameTime(widget,768);
    controls.play->click();
    const auto frozen=state().timeMs;
    const auto still=image();
    waitForFrames(110);
    CHECK(state().paused&&state().timeMs==frozen&&image()==still);
    report<<"Motion and pause: PASS | "<<firstT<<" -> "<<frozen<<" ms | "
          <<pulsePixels(movingA)<<" / "<<pulsePixels(movingB)<<" blue pixels\n";

    showGlow->setChecked(false);
    const auto noGlow=image();
    showGlow->setChecked(true);
    const auto withGlow=image();
    CHECK(withGlow!=noGlow&&pulsePixels(withGlow)==pulsePixels(noGlow));
    const auto online=panel.nodes.value("id:2");
    CHECK(online.item&&online.loadPercent>=0);
    online.item->setSelected(true);
    CHECK(controls.selection->text().contains(QString("Load %1%").arg(online.loadPercent)));
    scene.clearSelection();
    const auto offline=panel.nodes.value("id:3");
    CHECK(offline.item);
    offline.item->setSelected(true);
    CHECK(controls.selection->text().contains("Offline")&&controls.selection->text().contains("Load n/a"));
    scene.clearSelection();
    CHECK(save(noGlow,"load-halo-off.png")&&save(withGlow,"load-halo-on.png"));
    report<<"Halo, load readout and offline suppression: PASS | "<<differentPixels(noGlow,withGlow)<<" glow pixels\n";

    showHeat->setChecked(false);
    const auto noHeat=image();
    showHeat->setChecked(true);
    const auto withHeat=image();
    const auto heatPixels=differentPixels(noHeat,withHeat);
    CHECK(heatPixels>100&&pulsePixels(noHeat)==pulsePixels(withHeat)&&state().timeMs==frozen);
    showFlow->setChecked(false);
    const auto noFlow=image();
    CHECK(pulsePixels(noFlow)==0&&differentPixels(noFlow,withHeat)>0);
    showHeat->setChecked(false);
    CHECK(differentPixels(noFlow,image())>100);
    showFlow->setChecked(true);
    CHECK(image()==noHeat);
    showHeat->setChecked(true);
    CHECK(image()==withHeat&&showGlow->isChecked());
    CHECK(save(withHeat,"heat-map-on.png")&&save(noHeat,"heat-map-off.png")&&save(still,"heat-map-paused.png"));
    report<<"Paused heat, glow and flow toggles: PASS | "<<heatPixels<<" heat pixels at "<<frozen<<" ms\n";

    const auto drag=[&](const Access::PanelItems& items,const QString& id,QPoint delta,bool shots) {
        const auto entry=items.nodes.value(id);
        auto* node=entry.item;
        if(!node) return false;
        canvas->resetTransform();
        canvas->centerOn(node);
        auto* target=canvas->viewport();
        const auto from=canvas->mapFromScene(node->pos());
        const auto to=from+delta;
        const auto origin=canvas->mapFromScene(QPointF());
        if(!target->rect().contains(from)||!target->rect().contains(to)||canvas->itemAt(from)!=node) return false;
        QGraphicsPathItem* edge=nullptr;
        for(auto it=items.cables.cbegin();it!=items.cables.cend();++it) {
            if(it.key().first==id||it.key().second==id) {
                edge=it->item;
                break;
            }
        }
        if(!edge) return false;
        const auto oldPath=edge->path();
        const auto old=node->pos();
        const auto beforeDrag=shots?image():QImage();
        const auto mouse=[&](QEvent::Type type,QPoint at,Qt::MouseButton button,Qt::MouseButtons buttons) {
            QMouseEvent event(type,QPointF(at),QPointF(target->mapToGlobal(at)),button,buttons,Qt::NoModifier);
            QApplication::sendEvent(target,&event);
        };
        mouse(QEvent::MouseButtonPress,from,Qt::LeftButton,Qt::LeftButton);
        mouse(QEvent::MouseMove,to,Qt::NoButton,Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease,to,Qt::LeftButton,Qt::NoButton);
        if(QLineF(old,node->pos()).length()<10||edge->path()==oldPath||
            !scene.selectedItems().contains(node)||!controls.selection->text().contains(entry.health)) return false;
        if(!shots) return true;
        const auto after=image();
        return canvas->mapFromScene(QPointF())==origin&&canvas->transform().m11()==1&&
            differentPixels(beforeDrag,after)>100&&save(beforeDrag,"heat-map-drag-before.png")&&save(after,"heat-map-drag-after.png");
    };

    // Capture before the drag so every topology shot uses the same untouched frame.
    const char* suffixes[]={"star","mesh","ring","bus","tree","p2p","custom"};
    const auto shotDir=qEnvironmentVariable("TOPOLOGY_TYPE_PREVIEW_DIR",dir);
    CHECK(QDir().mkpath(shotDir));
    QVector<QImage> decoded;
    for(int i=0;i<networkPicker->count();++i) {
        networkPicker->setCurrentIndex(i);
        fitView();
        const auto key=networkPicker->currentData().toByteArray();
        const QString name=i==0?QString("all"):QString(suffixes[int(shown()->networks.value(key)->layoutType)]);
        CHECK(i==0?state().panelCount==7:state().panelCount==1);
        if(i>0) {
            const auto geometry=panelItems(key).bounds;
            CHECK(scene.sceneRect().contains(geometry));
            CHECK(canvas->viewport()->rect().contains(canvas->mapFromScene(geometry).boundingRect()));
        }
        const auto path=QDir(shotDir).filePath("topo-"+name+".png");
        CHECK(controls.surface->grab().save(path,"PNG"));
        QImage png(path);
        CHECK(!png.isNull());
        for(const auto& prior:decoded) CHECK(png!=prior);
        decoded.append(png);
    }
    CHECK(decoded.size()==8);
    report<<"Topology PNGs: PASS | 8 decoded | 28 distinct pairs | seed 42 | combined version 14\n";

    networkPicker->setCurrentIndex(networkPicker->findData(star));
    CHECK(drag(panelItems(star),"id:4",QPoint(-8,-95),true));
    CHECK(drag(panelItems(star),"id:3",QPoint(28,19),false));
    CHECK(state().paused&&state().timeMs==frozen);
    report<<"Paused drag and edge updates: PASS | 2 devices | fixed zoom and pan on heat capture\n";

    const auto live=shown();
    for(int count:{128,512,2048}) {
        QElapsedTimer timer;
        timer.start();
        auto snapshot=std::make_shared<NetworkSnapshot>();
        auto section=std::make_shared<Network>(stressTree(count));
        snapshot->version=section->version=quint64(count);
        const auto scaleKey=QByteArray::number(count);
        snapshot->networks.insert(scaleKey,section);
        Access::showSnapshot(widget,snapshot);
        networkPicker->setCurrentIndex(1);
        fitView();
        const auto current=panelItems(scaleKey);
        CHECK(current.nodes.size()==count&&current.cables.size()==count-1&&scene.items().size()==2*count+1);
        QSet<QPair<int,int>> centers;
        QSet<QString> statuses;
        for(const auto& node:current.nodes) {
            const auto point=qMakePair(qRound(node.item->pos().x()),qRound(node.item->pos().y()));
            CHECK(!centers.contains(point)&&scene.sceneRect().contains(node.item->sceneBoundingRect()));
            centers.insert(point);
            statuses.insert(node.health);
        }
        CHECK(statuses.size()==4);
        const auto fit=canvas->transform().m11();
        const auto mid=canvas->viewport()->rect().center();
        QWheelEvent wheel(QPointF(mid),QPointF(canvas->viewport()->mapToGlobal(mid)),QPoint(),QPoint(0,120),
                         Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QApplication::sendEvent(canvas->viewport(),&wheel);
        CHECK(canvas->transform().m11()>fit);
        fitView();
        const auto prefix=QString("stress-%1").arg(count);
        CHECK(controls.counts->width()>=QFontMetrics(controls.counts->font()).horizontalAdvance(controls.counts->text()));
        CHECK(save(controls.surface->grab().toImage(),prefix+".png"));
        const auto renderMs=timer.elapsed();
        CHECK(drag(current,QString("id:%1").arg(count/2+4),QPoint(28,19),false));
        CHECK(save(controls.surface->grab().toImage(),prefix+"-detail.png"));
        report<<"Stress: PASS | "<<count<<" nodes / "<<count-1<<" links | "<<statuses.size()
              <<" states | fit scale "<<fit<<" | load + capture "<<renderMs<<" ms | wheel and drag\n";
    }
    Access::showSnapshot(widget,live);
    networkPicker->setCurrentIndex(networkPicker->findData(star));
    struct Rates { double render,receive; quint64 ticks,messages; };
    const auto measure=[&](int period) {
        periodPicker->setCurrentIndex(periodPicker->findData(period));
        source.start(&receiver);
        waitForFrames(120);
        const auto startTicks=state().ticks;
        const auto startMessages=receiver.buffer().counters().received;
        QElapsedTimer window;
        window.start();
        waitForFrames(1550);
        const double seconds=window.elapsed()*.001;
        const auto frames=state().ticks-startTicks;
        const auto messages=receiver.buffer().counters().received-startMessages;
        source.stop();
        return Rates{frames/seconds,messages/seconds,frames,messages};
    };
    controls.play->click();
    const auto fast=measure(20),slow=measure(1000);
    const int interval=state().intervalMs;
    const double target=1000./interval;
    CHECK(std::abs(fast.render-target)<=target*.25&&std::abs(slow.render-target)<=target*.25&&
          std::abs(fast.render-slow.render)<=slow.render*.25&&fast.receive>=210&&slow.receive>=3&&slow.receive<=14);
    report<<"Render timer independence: PASS | 20 ms: "<<fast.render<<" ticks/s ("<<fast.ticks<<"), "
          <<fast.receive<<" msg/s ("<<fast.messages<<") | 1000 ms: "<<slow.render<<" ticks/s ("<<slow.ticks
          <<"), "<<slow.receive<<" msg/s ("<<slow.messages<<") | render "<<interval<<" ms\n";
    showFlow->setChecked(false);
    waitForFrames(400);
    const auto idle=state();
    waitForFrames(650);
    const auto later=state();
    CHECK(later.ticks>idle.ticks&&later.paints==idle.paints&&later.renderRate==0.);
    report<<"Paint rate: PASS | idle viewport reported 0 fps while render ticks continued\n";
    report<<"UI smoke passed (7 network views and 3 stress layouts).\n";
#undef CHECK
    return true;
}

}}} // namespace vizkit::topology::demo
