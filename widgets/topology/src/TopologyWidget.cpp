#include <vizkit/topology/TopologyWidget.h>
#include "DemoAccess.h"
#include <vizkit/topology/DisplayGraph.h>
#include <vizkit/topology/NetworkSnapshot.h>
#include <vizkit/topology/EffectLayer.h>
#include <vizkit/topology/Layout.h>
#include <vizkit/topology/LinkGeometry.h>
#include <cstdio>
#include "SmokeFixtures.h"
#include <QtWidgets>
#include <cmath>
#include <functional>
#include <utility>
#include <algorithm>

namespace vizkit { namespace topology {
namespace {

static QColor mint("#2361c5"), muted("#586779"), ink("#14243a");

class Canvas : public QGraphicsView {
public:
    explicit Canvas(QGraphicsScene* scene): QGraphicsView(scene) {
        setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
        setDragMode(ScrollHandDrag); setFrameShape(QFrame::NoFrame);
        setTransformationAnchor(AnchorUnderMouse);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    }
    std::function<void(QPainter*,const QRectF&)> overlay;
    std::function<void(QPainter*,const QRectF&)> backdrop;
    QVector<QRectF> zones;
    void fit() { resetTransform(); fitInView(scene()->sceneRect(), Qt::KeepAspectRatio); }
    quint64 paintCount() const { return paintCount_; }
protected:
    void paintEvent(QPaintEvent* event) override {
        QGraphicsView::paintEvent(event);
        ++paintCount_;
    }
    void wheelEvent(QWheelEvent* e) override {
        const qreal z = std::pow(1.0014, e->angleDelta().y());
        const qreal s = transform().m11();
        const auto target=qBound(.015,s*z,4.5);
        scale(target/s,target/s);
        e->accept();
    }
    void drawForeground(QPainter* p,const QRectF& r) override { if(overlay) overlay(p,r); }
    void drawBackground(QPainter* p,const QRectF& r) override {
        p->fillRect(r,QColor("#fafcfe"));
        p->setPen(Qt::NoPen); p->setBrush(QColor("#e1e8f1"));
        const qreal z=transform().m11();
        const int step=24*qMax(1,int(std::ceil(18/(24*z))));
        for(int y=int(std::floor(r.top()/step))*step; y<r.bottom();y+=step)
            for(int x=int(std::floor(r.left()/step))*step;x<r.right();x+=step) p->drawEllipse(QPointF(x,y),.73/z,.73/z);
        p->setPen(QColor("#dbe4ef")); p->setBrush(QColor("#f5f8fc"));
        for(const auto& zone:zones) if(r.intersects(zone)) p->drawRect(zone);
        if(backdrop) backdrop(p,r);
    }
private:
    quint64 paintCount_=0;
};


enum class Device { Router, Switch, AccessPoint, Workstation, Server, Printer, Generic };
enum class Health { Online, Offline, Degraded, Unknown };
static QString deviceName(Device d) {
    return QStringList{"Router","Switch","Wi-Fi AP","Workstation","Server","Printer","Unknown"}[int(d)];
}
static QString healthName(Health h) {
    return QStringList{"Online","Offline","Degraded","Unknown"}[int(h)];
}
static QColor healthColor(Health h) {
    static const QColor colors[]={QColor("#357a61"),QColor("#b62338"),QColor("#a66109"),QColor("#667584")};
    return colors[int(h)];
}
static void deviceIcon(QPainter* p,Device d) {
    p->setPen(QPen(QColor("#2e5075"),1.65,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p->setBrush(Qt::NoBrush);
    switch(d) {
    case Device::Router:
        p->drawRoundedRect(QRectF(-10,-1,20,8),2,2);
        p->drawLine(-6,-1,-9,-8); p->drawLine(6,-1,9,-8); p->drawPoint(5,3); break;
    case Device::Switch:
        p->drawRoundedRect(QRectF(-11,-6,22,12),2,2);
        for(int i=-6;i<=6;i+=4) p->drawRect(QRectF(i-1,-1,2,3)); break;
    case Device::AccessPoint:
        for(int i=4;i<=12;i+=4) p->drawArc(QRectF(-i,-i+5,i*2,i*2),42*16,96*16);
        p->drawEllipse(QPointF(0,5),.8,.8); break;
    case Device::Workstation:
        p->drawRoundedRect(QRectF(-10,-8,20,13),2,2);
        p->drawLine(0,5,0,9); p->drawLine(-5,9,5,9); break;
    case Device::Server:
        p->drawRoundedRect(QRectF(-10,-9,20,7),2,2);
        p->drawRoundedRect(QRectF(-10,1,20,7),2,2);
        p->drawPoint(-6,-5); p->drawPoint(-6,5); p->drawLine(1,-5,6,-5); p->drawLine(1,5,6,5); break;
    case Device::Printer:
        p->drawRoundedRect(QRectF(-10,-4,20,10),2,2); p->drawRect(QRectF(-6,-9,12,5));
        p->fillRect(QRectF(-6,2,12,7),QColor("#ffffff")); p->drawRect(QRectF(-6,2,12,7)); p->drawPoint(6,-1); break;
    case Device::Generic:
        p->drawPolygon(QPolygonF({QPointF(0,-9),QPointF(9,0),QPointF(0,9),QPointF(-9,0)})); break;
    }
}
static void healthMark(QPainter* p,Health h,QPointF at) {
    const auto color=healthColor(h); p->save(); p->translate(at);
    p->setBrush(color); p->setPen(Qt::NoPen); p->drawEllipse(QPointF(),6,6);
    p->setPen(QPen(QColor("#ffffff"),1.4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    switch(h) {
    case Health::Online: p->drawLine(-2,0,-.5,2); p->drawLine(QPointF(-.5,2),QPointF(2.7,-2)); break;
    case Health::Offline: p->drawLine(-2,-2,2,2); p->drawLine(-2,2,2,-2); break;
    case Health::Degraded: p->drawLine(0,-3,0,0); p->drawPoint(0,2); break;
    case Health::Unknown: p->drawLine(-2,0,2,0); break;
    }
    p->restore();
}
class NodeItem : public QGraphicsItem {
public:
    quint64 id;
    QString title, category;
    Device device;
    Health health;
    QString kindLabel;
    int liveLoad=-1;
    QPointF dragOrigin;
    std::function<void(NodeItem*)> onMove, onDrop;
    NodeItem(quint64 i,QString t,Device d,Health h)
        :id(i),title(std::move(t)),category(deviceName(d)),device(d),health(h) {
        setFlags(ItemIsSelectable | ItemIsMovable | ItemSendsGeometryChanges);
        setCursor(Qt::OpenHandCursor); setZValue(2);
        setToolTip(title+"  /  "+category+"  /  "+healthName(health));
    }
    void prepareKind(const QString& label) {
        if(label==kindLabel) return;
        prepareGeometryChange();
        kindLabel=label;
    }
    QRectF boundingRect() const override {return kindLabel.isEmpty()?QRectF(-40,-27,80,67):QRectF(-61,-27,122,87);}
    QPainterPath shape() const override {
        QPainterPath path;
        path.addEllipse(QPointF(),21,21);
        path.addRect(kindLabel.isEmpty()?QRectF(-28,22,56,17):QRectF(-61,22,122,38));
        return path;
    }
    QVariant itemChange(GraphicsItemChange change,const QVariant& value) override {
        if(change==ItemPositionHasChanged&&onMove) onMove(this);
        if(change==ItemSelectedHasChanged) setZValue(value.toBool()?3:2);
        return QGraphicsItem::itemChange(change,value);
    }
    void mousePressEvent(QGraphicsSceneMouseEvent* e) override {
        if(e->button()==Qt::LeftButton) {dragOrigin=pos(); setCursor(Qt::ClosedHandCursor);}
        QGraphicsItem::mousePressEvent(e);
    }
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* e) override {
        QGraphicsItem::mouseReleaseEvent(e);
        setCursor(Qt::OpenHandCursor);
        const auto dropped=onDrop;
        if(pos()!=dragOrigin&&dropped) dropped(this);
    }
    void paint(QPainter* p,const QStyleOptionGraphicsItem*,QWidget*) override {
        const qreal lod=QStyleOptionGraphicsItem::levelOfDetailFromTransform(p->worldTransform());
        const bool selected=isSelected();
        const auto color=healthColor(health);
        if(lod<.32) {
            p->setPen(Qt::NoPen); p->setBrush(selected?mint:health==Health::Online?QColor("#869bb3"):color);
            p->drawRoundedRect(QRectF(-24,-13,48,26),8,8);
            return;
        }
        const bool core=device==Device::Router||device==Device::Switch;
        const auto radius=core?19:15.5;
        p->setBrush(selected?QColor("#e9f1ff"):core?QColor("#eaf1fa"):QColor("#ffffff"));
        p->setPen(QPen(selected?mint:QColor("#b0c1d2"),selected?2:1));
        p->drawEllipse(QPointF(),radius,radius);
        p->save(); p->scale(core?1.1:1,core?1.1:1); deviceIcon(p,device); p->restore();
        if(health!=Health::Online) healthMark(p,health,QPointF(radius-1,-radius+2));
        if(lod<.61&&!selected) return;
        QFont f("Segoe UI",9,core||selected?QFont::DemiBold:QFont::Normal);
        p->setFont(f); p->setPen(selected?mint:ink);
        const QFontMetrics metrics(f);
        const int width=kindLabel.isEmpty()?78:120;
        const auto caption=metrics.elidedText(title,Qt::ElideRight,width);
        const int half=(metrics.horizontalAdvance(caption)+7)/2;
        if(core) p->fillRect(QRectF(-half,22,2*half,17),QColor("#f5f8fc"));
        p->drawText(QRectF(-width/2.,22,width,17),Qt::AlignCenter,caption);
        if(!kindLabel.isEmpty()) {
            p->setPen(muted);
            p->drawText(QRectF(-60,40,120,18),Qt::AlignCenter,kindLabel);
        }
    }
};


class DirectedPath : public QGraphicsPathItem {
public:
    bool forward=false,reverse=false,offline=false;

    QRectF boundingRect() const override {
        return QGraphicsPathItem::boundingRect().adjusted(-15,-15,15,15);
    }
    void paint(QPainter* painter,const QStyleOptionGraphicsItem* option,QWidget* widget) override {
        QGraphicsPathItem::paint(painter,option,widget);
        painter->setPen(Qt::NoPen);
        painter->setBrush(pen().color());
        for(const auto& head:vizkit::topology::arrowheads(path(),forward,reverse)) painter->drawPolygon(head);
        if(offline&&path().length()>30) healthMark(painter,Health::Offline,path().pointAtPercent(.5));
    }
};

} // namespace

class TopologyWidget::View final : public QWidget {
    struct Cable {
        DirectedPath* item=nullptr;
        NodeItem* a=nullptr;
        NodeItem* b=nullptr;
        quint64 effectId=0;
        int pairs=0,load=0;
        bool forward=false,reverse=false,forwardOnline=false,reverseOnline=false;
    };
    struct Panel {
        QHash<QString,NodeItem*> nodes;
        QHash<QPair<QString,QString>,Cable> cables;
        QHash<NodeItem*,QVector<QPair<QString,QString>>> incident;
        QGraphicsRectItem* frame=nullptr;
        QGraphicsSimpleTextItem* title=nullptr;
        QPointF origin;
        std::shared_ptr<const vizkit::topology::Network> displayed;
    };
    struct Placement {
        vizkit::topology::Positions positions;
        quint64 version=0;
    };

    QGraphicsScene scene;
    Canvas* canvas;
    QLabel *counts,*readout,*selection;
    QPushButton* play;
    QCheckBox *showGlow,*showHeat,*showFlow;
    QComboBox *networkPicker,*periodPicker;
    INetworkSource& source;
    NetworkReceiver receiver;
    QTimer renderTimer;
    QElapsedTimer clock;
    qint64 playheadMs=0,lastFrame=0,rateStart=0;
    quint64 ticks=0,ratePaints=0,rateReceived=0,nextId=1;
    double renderRate=0,receiveRate=0;
    bool paused=false;
    std::shared_ptr<const NetworkSnapshot> shown;
    QMap<QByteArray,Panel> panels;
    QMap<QByteArray,Placement> placements;
    vizkit::topology::EffectLayer effects;
    vizkit::topology::HeatField heatMap;

    static Health health(Status status) {
        switch(status) {
        case Status::Online: return Health::Online;
        case Status::Offline: return Health::Offline;
        case Status::Warning: return Health::Degraded;
        default: return Health::Unknown;
        }
    }

    void clearPanels() {
        QSignalBlocker block(&scene);
        panels.clear();
        scene.clear();
        effects.clear();
        heatMap.clear();
        updateSelection();
    }

    void syncNode(const NodeItem& node) {
        const bool core=node.device==Device::Switch||node.device==Device::Router;
        effects.setHalo(node.id,{node.pos(),core?19.:15.5,node.liveLoad});
        heatMap.setNode(node.id,node.pos(),qMax(0,node.liveLoad)/100.);
    }

    void updateCable(Cable& c) {
        const auto path=vizkit::topology::linkPath(c.a->pos(),c.b->pos());
        c.item->setPath(path);
        c.item->forward=c.forward;
        c.item->reverse=c.reverse;
        const bool endpoints=c.a->health==Health::Online&&c.b->health==Health::Online;
        const bool forward=endpoints&&c.forwardOnline;
        const bool reverse=endpoints&&c.reverseOnline;
        c.item->offline=(c.forward&&!forward)||(c.reverse&&!reverse);
        c.item->setPen(QPen(forward||reverse?QColor("#435a74"):QColor("#a97179"),
                            vizkit::topology::linkWidth(c.pairs),forward||reverse?Qt::SolidLine:Qt::DashLine));
        if(forward||reverse) heatMap.setLink(c.effectId,path,c.load/100.);
        else heatMap.removeLink(c.effectId);
        if(forward) effects.setFlow(c.effectId,{path,int(c.effectId%9)*113,false});
        else effects.removeFlow(c.effectId);
        if(reverse) effects.setFlow(c.effectId+1,{path,int(c.effectId%9)*113+353,true});
        else effects.removeFlow(c.effectId+1);
        QStringList directions;
        if(c.forward) directions<<QString("%1 -> %2 (%3)").arg(c.a->title,c.b->title,forward?"online":"offline");
        if(c.reverse) directions<<QString("%1 -> %2 (%3)").arg(c.b->title,c.a->title,reverse?"online":"offline");
        c.item->setToolTip(directions.join("\n")+QString("\n%1 interface pair(s)").arg(c.pairs));
        c.item->update();
    }

    void updateSelection() {
        const auto selected=scene.selectedItems();
        if(selected.isEmpty()) {
            selection->clear();
            return;
        }
        const auto* node=static_cast<NodeItem*>(selected.first());
        selection->setText(QString("%1  |  %2  |  %3").arg(node->title,healthName(node->health),
            node->liveLoad<0?"Load n/a":QString("Load %1%").arg(node->liveLoad)));
        selection->setToolTip(node->toolTip());
    }

    static QString warnings(const vizkit::topology::Network& section) {
        QStringList result;
        if(section.typeMismatch) result<<QString("Declared %1, inferred %2")
            .arg(topologyInfo(section.declaredType).english,topologyInfo(section.inferredType).english);
        if(section.missingStarHub) result<<"Missing star hub: using the highest-degree node";
        if(section.offHubLinks) result<<QString("%1 directed route(s) do not touch the star hub").arg(section.offHubLinks);
        return result.join("\n");
    }

    void showPanel(const QByteArray& key,const std::shared_ptr<const vizkit::topology::Network>& section,
                   const QRectF& rect,const QPointF& origin) {
        auto& panel=panels[key];
        if(panel.displayed==section&&panel.origin==origin&&panel.frame->rect()==rect) return;
        panel.displayed=section;
        panel.origin=origin;
        if(!panel.frame) {
            panel.frame=scene.addRect(rect,QPen(QColor("#d7e1ed")),Qt::NoBrush);
            panel.frame->setZValue(-1);
            panel.title=scene.addSimpleText(QString(),QFont("Segoe UI",17,QFont::DemiBold));
            panel.title->setBrush(ink);
        }
        panel.frame->setRect(rect);
        const auto type=topologyInfo(section->layoutType);
        const QString name=section->networkName.isEmpty()?"Unnamed network":section->networkName;
        const auto warning=warnings(*section);
        panel.title->setText(QString("%1   /   %2%3").arg(name,QString::fromUtf8(type.chinese),
                                                        warning.isEmpty()?"":"   [!]"));
        panel.title->setPos(rect.topLeft()+QPointF(17,10));
        const QString description=QString("Declared: %1\nInferred: %2\nSection v%3")
            .arg(section->declaredName.isEmpty()?"(empty)":section->declaredName,
                 topologyInfo(section->inferredType).english).arg(section->version);
        panel.title->setToolTip(warning.isEmpty()?description:description+"\n"+warning);

        const QStringList icons={"router","switch","access-point","workstation","server","printer","unknown"};
        const auto& points=placements[key].positions;
        QSet<QString> present;
        for(const auto& spec:section->graph.nodes) {
            present.insert(spec.id);
            const int icon=icons.indexOf(spec.kind);
            const auto device=icon<0?Device::Generic:Device(icon);
            auto*& item=panel.nodes[spec.id];
            if(!item) {
                item=new NodeItem(nextId++,spec.title,device,health(spec.status));
                scene.addItem(item);
            }
            item->onMove={};
            item->title=spec.title;
            item->device=device;
            item->category=spec.labels.value("kind",deviceName(device));
            item->health=health(spec.status);
            item->liveLoad=item->health==Health::Online?spec.loadPercent:-1;
            item->prepareKind(spec.labels.value("kindChinese"));
            item->setPos(points.value(spec.id)+origin);
            QStringList details{spec.title,item->category,item->kindLabel,healthName(item->health)};
            for(const auto& port:spec.ports)
                details<<QString("%1  %2  (%3)").arg(port.label,port.labels.value("address"),
                                                   healthName(health(port.status)));
            item->setToolTip(details.join("\n"));
            item->update();
            syncNode(*item);
            item->onMove=[this,key,id=spec.id](NodeItem* moved) {
                auto& p=panels[key];
                placements[key].positions[id]=moved->pos()-p.origin;
                p.displayed.reset();
                syncNode(*moved);
                for(const auto& route:p.incident.value(moved)) updateCable(p.cables[route]);
                canvas->viewport()->update();
            };
            item->onDrop=[this](NodeItem*) {
                if(shown) applyView(*shown,false);
            };
        }

        struct Directions {
            int pairs=0,load=0;
            bool forward=false,reverse=false,forwardOnline=false,reverseOnline=false;
        };
        QHash<QPair<QString,QString>,Directions> routes;
        for(int i=0;i<section->graph.edges.size();++i) {
            const auto& edge=section->graph.edges.at(i);
            const auto& activity=section->linkActivity.at(i);
            const bool forward=edge.first.nodeId<edge.second.nodeId;
            const auto keyPair=forward?qMakePair(edge.first.nodeId,edge.second.nodeId):
                                       qMakePair(edge.second.nodeId,edge.first.nodeId);
            auto& route=routes[keyPair];
            route.pairs+=activity.multiplicity;
            if(activity.online) route.load=qMax(route.load,activity.loadPercent);
            if(forward) { route.forward=true; route.forwardOnline=activity.online; }
            else { route.reverse=true; route.reverseOnline=activity.online; }
        }
        panel.incident.clear();
        auto routeKeys=routes.keys();
        std::sort(routeKeys.begin(),routeKeys.end());
        for(const auto& pair:routeKeys) {
            const auto& route=routes.value(pair);
            auto& cable=panel.cables[pair];
            if(!cable.item) {
                cable.item=new DirectedPath;
                cable.item->setAcceptedMouseButtons(Qt::NoButton);
                scene.addItem(cable.item);
                cable.effectId=nextId;
                nextId+=2;
            }
            cable.a=panel.nodes.value(pair.first);
            cable.b=panel.nodes.value(pair.second);
            panel.incident[cable.a].append(pair);
            panel.incident[cable.b].append(pair);
            cable.pairs=route.pairs;
            cable.load=route.load;
            cable.forward=route.forward;
            cable.reverse=route.reverse;
            cable.forwardOnline=route.forwardOnline;
            cable.reverseOnline=route.reverseOnline;
            updateCable(cable);
        }
        for(auto it=panel.cables.begin();it!=panel.cables.end();) {
            if(routes.contains(it.key())) { ++it; continue; }
            effects.removeFlow(it->effectId);
            effects.removeFlow(it->effectId+1);
            heatMap.removeLink(it->effectId);
            delete it->item;
            it=panel.cables.erase(it);
        }
        for(auto it=panel.nodes.begin();it!=panel.nodes.end();) {
            if(present.contains(it.key())) { ++it; continue; }
            effects.removeHalo(it.value()->id);
            heatMap.removeNode(it.value()->id);
            delete it.value();
            it=panel.nodes.erase(it);
        }
    }

    void applyView(const NetworkSnapshot& snapshot,bool fit) {
        const auto center=canvas->mapToScene(canvas->viewport()->rect().center());
        QList<QByteArray> keys;
        const int index=networkPicker->currentIndex();
        if(index<=0) keys=snapshot.networks.keys();
        else keys.append(networkPicker->currentData().toByteArray());
        const bool samePanels=keys.size()==panels.size()&&std::all_of(keys.cbegin(),keys.cend(),
            [this](const QByteArray& key){return panels.contains(key);});
        if(!samePanels) {
            clearPanels();
            fit=true;
        }
        QVector<QRectF> local,tiled;
        for(const auto& key:keys) local.append(vizkit::topology::panelBounds(placements[key].positions));
        if(index>0) {
            tiled=local;
        } else {
            bool keepOrigins=samePanels;
            for(int i=0;i<keys.size()&&keepOrigins;++i) {
                const auto rect=local[i].translated(panels[keys[i]].origin);
                for(const auto& prior:tiled)
                    if(rect.adjusted(-8,-8,8,8).intersects(prior)) { keepOrigins=false; break; }
                tiled.append(rect);
            }
            if(!keepOrigins) tiled=vizkit::topology::tilePanels(local);
        }
        QRectF bounds;
        int nodeCount=0,cableCount=0,warningCount=0;
        QStringList warningDetails;
        {
            QSignalBlocker block(&scene);
            for(int i=0;i<keys.size();++i) {
                const auto section=snapshot.networks.value(keys[i]);
                showPanel(keys[i],section,tiled[i],tiled[i].topLeft()-local[i].topLeft());
                const auto& panel=panels[keys[i]];
                nodeCount+=panel.nodes.size();
                cableCount+=panel.cables.size();
                const auto warning=warnings(*section);
                if(!warning.isEmpty()) {
                    ++warningCount;
                    warningDetails<<section->networkName+"\n"+warning;
                }
                bounds|=tiled[i];
            }
        }
        canvas->zones=tiled;
        const auto viewBounds=bounds.isEmpty()?QRectF(-365,-265,730,575):bounds.adjusted(-22,-22,22,22);
        const bool geometryChanged=viewBounds!=scene.sceneRect();
        if(geometryChanged) scene.setSceneRect(viewBounds);
        counts->setText(QString("%1 networks  /  %2 nodes  /  %3 links  /  %4 warnings")
                        .arg(keys.size()).arg(nodeCount).arg(cableCount).arg(warningCount));
        counts->setToolTip(warningDetails.join("\n\n"));
        updateSelection();
        if(fit) { layout()->activate(); canvas->fit(); }
        else if(geometryChanged) canvas->centerOn(center);
        canvas->viewport()->update();
    }

    void applySnapshot(std::shared_ptr<const NetworkSnapshot> snapshot) {
        const auto keys=snapshot->networks.keys();
        const bool membershipChanged=!shown||keys.size()!=shown->networks.size()||
            !std::all_of(keys.cbegin(),keys.cend(),[this](const QByteArray& key){return shown->networks.contains(key);});
        for(auto it=placements.begin();it!=placements.end();) {
            if(snapshot->networks.contains(it.key())) ++it;
            else it=placements.erase(it);
        }
        for(auto it=snapshot->networks.cbegin();it!=snapshot->networks.cend();++it) {
            auto& placement=placements[it.key()];
            const auto& section=*it.value();
            if(placement.version==section.version) continue;
            placement.positions=vizkit::topology::positions(section.graph,section.layoutType,section.hubId,placement.positions);
            placement.version=section.version;
        }
        if(membershipChanged) {
            const bool selected=networkPicker->currentIndex()>0;
            const auto key=networkPicker->currentData();
            QSignalBlocker block(networkPicker);
            networkPicker->clear();
            networkPicker->addItem("All");
            for(auto it=snapshot->networks.cbegin();it!=snapshot->networks.cend();++it)
                networkPicker->addItem(it.value()->networkName.isEmpty()?"Unnamed network":it.value()->networkName,it.key());
            networkPicker->setCurrentIndex(selected?qMax(0,networkPicker->findData(key)):0);
        }
        shown=std::move(snapshot);
        applyView(*shown,false);
    }

    void setPaused(bool value) {
        paused=value;
        lastFrame=clock.elapsed();
        play->setText(paused?"Play":"Pause");
    }

    void renderLatest() {
        ++ticks;
        auto snapshot=receiver.buffer().acquire(true);
        if(snapshot&&(!shown||snapshot->version!=shown->version||snapshot->networks.size()!=shown->networks.size()))
            applySnapshot(std::move(snapshot));
        const auto now=clock.elapsed();
        if(!paused) playheadMs+=now-lastFrame;
        lastFrame=now;
        vizkit::topology::SnapshotBuffer::Counters counters;
        if(now-rateStart>=300&&receiver.buffer().tryCounters(counters)) {
            const double seconds=(now-rateStart)*.001;
            const auto paintCount=canvas->paintCount();
            renderRate=(paintCount-ratePaints)/seconds;
            receiveRate=(counters.received-rateReceived)/seconds;
            rateStart=now;
            ratePaints=paintCount;
            rateReceived=counters.received;
        }
        readout->setText(QString("Render %1 fps     Receive %2 msg/s     Snapshot v%3     Sim time %4")
            .arg(renderRate,0,'f',1).arg(receiveRate,0,'f',1).arg(shown?shown->version:0)
            .arg(shown?shown->simulatedTime:0.,0,'f',0));
        if(!paused&&showFlow->isChecked()) {
            auto* viewport=canvas->viewport();
            const auto dirty=effects.flowUpdateRegion(canvas->viewportTransform(),viewport->rect());
            if(!dirty.isEmpty()) viewport->update(dirty);
        }
    }

    static QLabel* label(const QString& text,int size,int weight=400) {
        auto* result=new QLabel(text);
        result->setStyleSheet(QString("font-size:%1px;font-weight:%2;").arg(size).arg(weight));
        return result;
    }

public:
    View(INetworkSource& publisher,std::function<double()> networkTime,int renderMs,int publisherMs,
         int stalePeriods,std::function<void(int)> setPublisherPeriod,QWidget* parent)
        :QWidget(parent),source(publisher),receiver(std::move(networkTime),publisherMs,stalePeriods) {
        setStyleSheet(R"(
            QWidget {background:#eef2f6;color:#14243a;font-family:'Segoe UI';}
            QPushButton,QComboBox {background:#f8fafc;color:#41546b;border:1px solid #d4dee9;
                                border-radius:5px;padding:6px 12px;}
            QPushButton:hover {background:#e7eff9;}
        )");
        auto* outer=new QVBoxLayout(this);
        outer->setContentsMargins(19,14,19,11);
        auto* header=new QHBoxLayout;
        header->addWidget(label("Network topology",26,700));
        header->addStretch();
        showGlow=new QCheckBox("Node glow");
        showHeat=new QCheckBox("Heat map");
        showFlow=new QCheckBox("Flow animation");
        play=new QPushButton("Pause");
        auto* fit=new QPushButton("Fit view");
        auto* capture=new QPushButton("Export PNG");
        fit->setShortcut(QKeySequence(Qt::Key_F));
        capture->setShortcut(QKeySequence("Ctrl+Shift+S"));
        for(auto* toggle:{showGlow,showHeat,showFlow}) {
            toggle->setChecked(true);
            header->addWidget(toggle);
        }
        for(auto* button:{play,fit,capture}) header->addWidget(button);
        outer->addLayout(header);

        auto* bar=new QHBoxLayout;
        networkPicker=new QComboBox;
        networkPicker->addItem("All");
        networkPicker->setMinimumWidth(210);
        periodPicker=new QComboBox;
        QList<int> periods={20,200,500,1000,2000};
        if(!periods.contains(publisherMs)) { periods.append(publisherMs); std::sort(periods.begin(),periods.end()); }
        for(int ms:periods) periodPicker->addItem(QString("%1 ms").arg(ms),ms);
        periodPicker->setCurrentIndex(periodPicker->findData(publisherMs));
        counts=label("Waiting for data",12,600);
        bar->addWidget(label("Network",12,600));
        bar->addWidget(networkPicker);
        if(setPublisherPeriod) {
            bar->addWidget(label("Publisher period",12,600));
            bar->addWidget(periodPicker);
        } else periodPicker->hide();
        bar->addStretch();
        bar->addWidget(counts);
        outer->addLayout(bar);

        canvas=new Canvas(&scene);
        outer->addWidget(canvas,1);
        auto* status=new QHBoxLayout;
        readout=label("Render 0.0 fps     Receive 0.0 msg/s     Snapshot v0     Sim time 0",12);
        selection=label("",12);
        status->addWidget(readout);
        status->addStretch();
        status->addWidget(selection);
        outer->addLayout(status);
        connect(&scene,&QGraphicsScene::selectionChanged,this,[this]{updateSelection();});
        for(auto* toggle:{showGlow,showHeat,showFlow})
            connect(toggle,&QCheckBox::toggled,this,[this]{canvas->viewport()->update();});
        connect(play,&QPushButton::clicked,this,[this]{setPaused(!paused);});
        connect(fit,&QPushButton::clicked,canvas,&Canvas::fit);
        connect(capture,&QPushButton::clicked,this,[this]{
            const auto filename=QFileDialog::getSaveFileName(this,"Export topology",QString(),"PNG image (*.png)");
            if(!filename.isEmpty()&&!grab().save(filename,"PNG"))
                QMessageBox::warning(this,"Export topology","Could not save the PNG.");
        });
        connect(networkPicker,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this] {
            if(shown) applyView(*shown,true);
        });
        connect(periodPicker,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this,setPublisherPeriod]{
            const int ms=periodPicker->currentData().toInt();
            receiver.setPeriod(ms);
            if(setPublisherPeriod) setPublisherPeriod(ms);
        });
        canvas->backdrop=[this](QPainter* p,const QRectF& rect) {
            if(showHeat->isChecked()) heatMap.paint(*p,rect);
        };
        canvas->overlay=[this](QPainter* p,const QRectF& rect) {
            unsigned parts=0;
            if(showGlow->isChecked()) parts|=vizkit::topology::Halos;
            if(showFlow->isChecked()) parts|=vizkit::topology::Flows;
            effects.paint(*p,rect,playheadMs,parts);
        };
        renderTimer.setTimerType(Qt::PreciseTimer);
        renderTimer.setInterval(renderMs);
        connect(&renderTimer,&QTimer::timeout,this,[this]{renderLatest();});
        clock.start();
    }

    ~View() override {
        source.stop();
        clearPanels();
    }

    void start() {
        source.start(&receiver);
        renderTimer.start();
    }
    bool smoke(const QString& dir);
    bool captureFrames(const QString& dir,int count,int fps,double& simulatedTime);
};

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
}

bool TopologyWidget::View::smoke(const QString& dir) {
    if(!QDir().mkpath(dir)) return false;
    QFile proof(QDir(dir).filePath("motion-check.txt"));
    if(!proof.open(QIODevice::WriteOnly|QIODevice::Truncate|QIODevice::Text)) return false;
    QTextStream report(&proof);
#define CHECK(x) do { if(!(x)) { report<<"FAIL at line "<<__LINE__<<": "<<#x<<endl; return false; } } while(false)
    const auto image=[&]{return canvas->viewport()->grab().toImage();};
    const auto save=[&](const QImage& picture,const QString& file) {
        return !picture.isNull()&&picture.save(QDir(dir).filePath(file),"PNG");
    };
    const auto waitVersion=[&](quint64 version) {
        QElapsedTimer timeout;
        timeout.start();
        while((!shown||shown->version<version)&&timeout.elapsed()<3000) waitForFrames(5);
        return shown&&shown->version>=version;
    };

    periodPicker->setCurrentIndex(periodPicker->findData(500));
    start();
    CHECK(waitVersion(7)&&shown->version==7&&shown->networks.size()==7);
    const QByteArray star="Campus Core";
    networkPicker->setCurrentIndex(networkPicker->findData(star));
    CHECK(panels.size()==1&&panels.contains(star));
    auto& panel=panels[star];
    const auto first=image();
    const auto before=panel.nodes;
    QHash<QString,QPointF> original;
    for(auto it=before.cbegin();it!=before.cend();++it) original.insert(it.key(),it.value()->pos());
    const auto paired=qMakePair(QString("id:1"),QString("id:2"));
    const auto retained=panel.cables.value(paired).item;
    const int firstCables=panel.cables.size();
    QElapsedTimer receiveDeadline;
    receiveDeadline.start();
    while(receiver.buffer().counters().version<14&&receiveDeadline.elapsed()<2000) waitForFrames(5);
    const auto publishTick=ticks;
    CHECK(waitVersion(14)&&shown->version==14&&ticks-publishTick<=2);
    source.stop();
    CHECK(panel.nodes.size()==before.size()+1&&panel.cables.size()==firstCables+1);
    CHECK(panel.nodes.value("id:3")->health==Health::Offline&&panel.nodes.value("id:8")->health==Health::Online);
    CHECK(panel.cables.value(paired).item==retained&&panel.cables.value(paired).pairs==4);
    CHECK(retained->forward&&retained->reverse&&vizkit::topology::arrowheads(retained->path(),true,true).size()==2);
    CHECK(!panel.cables.value(qMakePair(QString("id:1"),QString("id:5"))).forward);
    CHECK(panel.cables.value(qMakePair(QString("id:1"),QString("id:3"))).item->offline);
    for(auto it=before.cbegin();it!=before.cend();++it)
        CHECK(panel.nodes.value(it.key())==it.value()&&it.value()->pos()==original.value(it.key()));
    const int changed=differentPixels(first,image());
    CHECK(changed>100);
    report<<"Packet graph updates: PASS | versions 7 -> 14 | "<<before.size()<<" -> "<<panel.nodes.size()
          <<" nodes | "<<firstCables<<" -> "<<panel.cables.size()<<" cables | "<<changed
          <<" changed pixels | "<<before.size()<<" positions preserved | "<<ticks-publishTick<<" render ticks after receive\n";

    const auto firstT=playheadMs;
    const auto movingA=image();
    waitForFrames(234);
    const auto movingB=image();
    CHECK(playheadMs>firstT&&differentPixels(movingA,movingB)>20&&pulsePixels(movingA)>10&&pulsePixels(movingB)>10);
    CHECK(save(movingA,"motion-live-a.png")&&save(movingB,"motion-live-b.png"));
    // Use a fixed flow phase for exact pixel comparisons against different backgrounds.
    playheadMs=768;
    play->click();
    const auto frozen=playheadMs;
    const auto still=image();
    waitForFrames(110);
    CHECK(paused&&playheadMs==frozen&&image()==still);
    report<<"Motion and pause: PASS | "<<firstT<<" -> "<<frozen<<" ms | "
          <<pulsePixels(movingA)<<" / "<<pulsePixels(movingB)<<" blue pixels\n";

    showGlow->setChecked(false);
    const auto noGlow=image();
    showGlow->setChecked(true);
    const auto withGlow=image();
    CHECK(withGlow!=noGlow&&pulsePixels(withGlow)==pulsePixels(noGlow));
    panel.nodes.value("id:2")->setSelected(true);
    CHECK(selection->text().contains(QString("Load %1%").arg(panel.nodes.value("id:2")->liveLoad)));
    scene.clearSelection();
    panel.nodes.value("id:3")->setSelected(true);
    CHECK(selection->text().contains("Offline")&&selection->text().contains("Load n/a"));
    scene.clearSelection();
    CHECK(save(noGlow,"load-halo-off.png")&&save(withGlow,"load-halo-on.png"));
    report<<"Halo, load readout and offline suppression: PASS | "<<differentPixels(noGlow,withGlow)<<" glow pixels\n";

    showHeat->setChecked(false);
    const auto noHeat=image();
    showHeat->setChecked(true);
    const auto withHeat=image();
    const auto heatPixels=differentPixels(noHeat,withHeat);
    CHECK(heatPixels>100&&pulsePixels(noHeat)==pulsePixels(withHeat)&&playheadMs==frozen);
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

    const auto drag=[&](NodeItem* node,QPoint delta,bool shots) {
        canvas->resetTransform();
        canvas->centerOn(node);
        auto* target=canvas->viewport();
        const auto from=canvas->mapFromScene(node->pos());
        const auto to=from+delta;
        const auto origin=canvas->mapFromScene(QPointF());
        if(!target->rect().contains(from)||!target->rect().contains(to)||canvas->itemAt(from)!=node) return false;
        const auto key=networkPicker->currentData().toByteArray();
        const auto panel=panels.find(key);
        if(panel==panels.end()||panel->incident.value(node).isEmpty()) return false;
        const auto route=panel->incident.value(node).first();
        const auto oldPath=panel->cables.value(route).item->path();
        const auto old=node->pos();
        const auto before=shots?image():QImage();
        const auto mouse=[&](QEvent::Type type,QPoint at,Qt::MouseButton button,Qt::MouseButtons buttons) {
            QMouseEvent event(type,QPointF(at),QPointF(target->mapToGlobal(at)),button,buttons,Qt::NoModifier);
            QApplication::sendEvent(target,&event);
        };
        mouse(QEvent::MouseButtonPress,from,Qt::LeftButton,Qt::LeftButton);
        mouse(QEvent::MouseMove,to,Qt::NoButton,Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease,to,Qt::LeftButton,Qt::NoButton);
        if(QLineF(old,node->pos()).length()<10||panel->cables.value(route).item->path()==oldPath||
            !scene.selectedItems().contains(node)||!selection->text().contains(healthName(node->health))) return false;
        if(!shots) return true;
        const auto after=image();
        return canvas->mapFromScene(QPointF())==origin&&canvas->transform().m11()==1&&
            differentPixels(before,after)>100&&save(before,"heat-map-drag-before.png")&&save(after,"heat-map-drag-after.png");
    };

    // Capture before the drag so every topology shot uses the same untouched frame.
    const char* suffixes[]={"star","mesh","ring","bus","tree","p2p","custom"};
    const auto shotDir=qEnvironmentVariable("TOPOLOGY_TYPE_PREVIEW_DIR",dir);
    CHECK(QDir().mkpath(shotDir));
    QVector<QImage> decoded;
    for(int i=0;i<networkPicker->count();++i) {
        networkPicker->setCurrentIndex(i);
        canvas->fit();
        const auto key=networkPicker->currentData().toByteArray();
        const QString name=i==0?QString("all"):QString(suffixes[int(shown->networks.value(key)->layoutType)]);
        CHECK(i==0?panels.size()==7:panels.size()==1);
        if(i>0) {
            CHECK(scene.sceneRect().contains(panels.value(key).frame->rect()));
            const auto geometry=panels.value(key).frame->rect();
            CHECK(canvas->viewport()->rect().contains(canvas->mapFromScene(geometry).boundingRect()));
        }
        const auto path=QDir(shotDir).filePath("topo-"+name+".png");
        CHECK(grab().save(path,"PNG"));
        QImage png(path);
        CHECK(!png.isNull());
        for(const auto& prior:decoded) CHECK(png!=prior);
        decoded.append(png);
    }
    CHECK(decoded.size()==8);
    report<<"Topology PNGs: PASS | 8 decoded | 28 distinct pairs | seed 42 | combined version 14\n";

    networkPicker->setCurrentIndex(networkPicker->findData(star));
    CHECK(drag(panels[star].nodes.value("id:4"),QPoint(-8,-95),true));
    CHECK(drag(panels[star].nodes.value("id:3"),QPoint(28,19),false));
    CHECK(paused&&playheadMs==frozen);
    report<<"Paused drag and edge updates: PASS | 2 devices | fixed zoom and pan on heat capture\n";

    const auto live=shown;
    for(int count:{128,512,2048}) {
        QElapsedTimer timer;
        timer.start();
        auto snapshot=std::make_shared<NetworkSnapshot>();
        auto section=std::make_shared<vizkit::topology::Network>(vizkit::topology::stressTree(count));
        snapshot->version=section->version=quint64(count);
        const auto scaleKey=QByteArray::number(count);
        snapshot->networks.insert(scaleKey,section);
        applySnapshot(snapshot);
        networkPicker->setCurrentIndex(1);
        canvas->fit();
        const auto& current=panels[scaleKey];
        CHECK(current.nodes.size()==count&&current.cables.size()==count-1&&scene.items().size()==2*count+1);
        QSet<QPair<int,int>> centers;
        QSet<int> statuses;
        for(auto* node:current.nodes) {
            const auto point=qMakePair(qRound(node->pos().x()),qRound(node->pos().y()));
            CHECK(!centers.contains(point)&&scene.sceneRect().contains(node->sceneBoundingRect()));
            centers.insert(point);
            statuses.insert(int(node->health));
        }
        CHECK(statuses.size()==4);
        const auto fit=canvas->transform().m11();
        const auto mid=canvas->viewport()->rect().center();
        QWheelEvent wheel(QPointF(mid),QPointF(canvas->viewport()->mapToGlobal(mid)),QPoint(),QPoint(0,120),
                         Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QApplication::sendEvent(canvas->viewport(),&wheel);
        CHECK(canvas->transform().m11()>fit);
        canvas->fit();
        const auto prefix=QString("stress-%1").arg(count);
        CHECK(counts->width()>=QFontMetrics(counts->font()).horizontalAdvance(counts->text()));
        CHECK(save(grab().toImage(),prefix+".png"));
        const auto renderMs=timer.elapsed();
        CHECK(drag(current.nodes.value(QString("id:%1").arg(count/2+4)),QPoint(28,19),false));
        CHECK(save(grab().toImage(),prefix+"-detail.png"));
        report<<"Stress: PASS | "<<count<<" nodes / "<<count-1<<" links | "<<statuses.size()
              <<" states | fit scale "<<fit<<" | load + capture "<<renderMs<<" ms | wheel and drag\n";
    }
    applySnapshot(live);
    networkPicker->setCurrentIndex(networkPicker->findData(star));
    struct Rates { double render,receive; quint64 ticks,messages; };
    const auto measure=[&](int period) {
        periodPicker->setCurrentIndex(periodPicker->findData(period));
        source.start(&receiver);
        waitForFrames(120);
        const auto startTicks=ticks;
        const auto startMessages=receiver.buffer().counters().received;
        QElapsedTimer window;
        window.start();
        waitForFrames(1550);
        const double seconds=window.elapsed()*.001;
        const auto frames=ticks-startTicks;
        const auto messages=receiver.buffer().counters().received-startMessages;
        source.stop();
        return Rates{frames/seconds,messages/seconds,frames,messages};
    };
    setPaused(false);
    const auto fast=measure(20),slow=measure(1000);
    const double target=1000./renderTimer.interval();
    CHECK(std::abs(fast.render-target)<=target*.25&&std::abs(slow.render-target)<=target*.25&&
          std::abs(fast.render-slow.render)<=slow.render*.25&&fast.receive>=210&&slow.receive>=3&&slow.receive<=14);
    report<<"Render timer independence: PASS | 20 ms: "<<fast.render<<" ticks/s ("<<fast.ticks<<"), "
          <<fast.receive<<" msg/s ("<<fast.messages<<") | 1000 ms: "<<slow.render<<" ticks/s ("<<slow.ticks
          <<"), "<<slow.receive<<" msg/s ("<<slow.messages<<") | render "<<renderTimer.interval()<<" ms\n";
    showFlow->setChecked(false);
    waitForFrames(400);
    const auto idlePaints=canvas->paintCount(), idleTicks=ticks;
    waitForFrames(650);
    CHECK(ticks>idleTicks&&canvas->paintCount()==idlePaints&&renderRate==0.);
    report<<"Paint rate: PASS | idle viewport reported 0 fps while render ticks continued\n";
    report<<"UI smoke passed (7 network views and 3 stress layouts).\n";
#undef CHECK
    return true;
}

bool TopologyWidget::View::captureFrames(const QString& path,int count,int fps,double& simulatedTime) {
    const QDir dir(path);
    if(!QDir().mkpath(dir.absolutePath())) return false;
    const int simulationStepMs=500;
    showHeat->setChecked(true);
    showFlow->setChecked(true);
    showGlow->setChecked(true);
    networkPicker->setCurrentIndex(0);

    unsigned lastPublishedStep=0;
    for(int i=0;i<count;++i) {
        playheadMs=qint64(i)*1000/fps;
        const unsigned step=unsigned(playheadMs/simulationStepMs)+1;
        if(step!=lastPublishedStep) {
            simulatedTime=step;
            SimulatedNetworkSource::publishFrame(receiver,step,42);
            auto snapshot=receiver.buffer().acquire();
            if(!snapshot||snapshot->networks.size()!=7) return false;
            applySnapshot(std::move(snapshot));
            lastPublishedStep=step;
        }
        readout->setText(QString("Snapshot v%1     Sim time %2     Capture %3 ms")
            .arg(shown->version).arg(step).arg(playheadMs));
        layout()->invalidate();
        layout()->activate();
        const auto filename=QString("frame_%1.png").arg(qint64(i)+1,4,10,QChar('0'));
        if(!grab().save(dir.filePath(filename),"PNG")) return false;
    }
    return true;
}

TopologyWidget::TopologyWidget(INetworkSource& source, std::function<double()> networkTime,
                               int renderMs, int publisherMs, int stalePeriods,
                               std::function<void(int)> setPublisherPeriod, QWidget* parent)
    : QWidget(parent),
      view_(new View(source, std::move(networkTime), renderMs, publisherMs, stalePeriods,
                     std::move(setPublisherPeriod), this))
{
    auto* container = new QVBoxLayout(this);
    container->setContentsMargins(0, 0, 0, 0);
    container->addWidget(view_);
}

TopologyWidget::~TopologyWidget() = default;

void TopologyWidget::start()
{
    view_->start();
}

bool detail::DemoAccess::smoke(TopologyWidget& widget, const QString& dir)
{
    return widget.view_->smoke(dir);
}

bool detail::DemoAccess::captureFrames(TopologyWidget& widget, const QString& dir, int count,
                                       int fps, double& simulatedTime)
{
    return widget.view_->captureFrames(dir, count, fps, simulatedTime);
}

}} // namespace vizkit::topology
