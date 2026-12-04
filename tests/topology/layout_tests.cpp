#ifdef NDEBUG
#undef NDEBUG
#endif
#include <vizkit/topology/Layout.h>
#include <vizkit/topology/LinkGeometry.h>
#include "SmokeFixtures.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace vizkit::topology;
using Type=NetworkTopologyType;

static QString id(int i) { return QString::number(i); }

static DisplayGraph graph(int count,std::initializer_list<QPair<int,int>> links) {
    DisplayGraph result;
    for(int i=0;i<count;++i) {
        Node node;
        node.id=id(i);
        result.nodes.append(node);
    }
    for(const auto& pair:links) {
        Edge edge;
        edge.first.nodeId=id(pair.first);
        edge.second.nodeId=id(pair.second);
        result.edges.append(edge);
    }
    return result;
}

static void classification() {
    const struct { Type type; QStringList aliases; } aliases[]={
        {Type::Star,{"star",QString::fromUtf8(u8"\u661f\u578b"),QString::fromUtf8(u8"\u661f\u5f62"),"hub"}},
        {Type::Mesh,{"mesh","full mesh","fullmesh",QString::fromUtf8(u8"\u7f51\u72b6"),QString::fromUtf8(u8"\u7f51\u683c"),QString::fromUtf8(u8"\u5168\u8fde\u63a5")}},
        {Type::Ring,{"ring",QString::fromUtf8(u8"\u73af\u5f62"),QString::fromUtf8(u8"\u73af\u578b")}},
        {Type::Bus,{"bus","line","chain",QString::fromUtf8(u8"\u603b\u7ebf"),QString::fromUtf8(u8"\u94fe\u5f0f")}},
        {Type::Tree,{"tree","hierarchical",QString::fromUtf8(u8"\u6811\u5f62"),QString::fromUtf8(u8"\u6811\u72b6"),QString::fromUtf8(u8"\u5c42\u6b21")}},
        {Type::PointToPoint,{"p2p","pointtopoint","point to point",QString::fromUtf8(u8"\u70b9\u5bf9\u70b9")}}
    };
    int count=0;
    for(const auto& row:aliases) {
        assert(*topologyInfo(row.type).english&&*topologyInfo(row.type).chinese);
        for(const auto& alias:row.aliases) {
            QString separated="  ";
            for(auto ch:alias.toUpper()) { separated+=ch; separated+="-_ "; }
            assert(classifyTopology(alias)==row.type&&classifyTopology(separated)==row.type);
            ++count;
        }
    }
    auto data=std::make_unique<RawNetworkPacket>();
    data->nodeCount=4;
    for(int i=0;i<4;++i) data->nodes[i].id=i+1;
    for(int i=1;i<4;++i) data->links[data->linkCount++]={{0,-1},{i,-1}};
    data->links[data->linkCount++]={{1,-1},{0,-1}};
    for(const auto* name:{"","future-code"}) {
        std::strcpy(data->type,name);
        const auto section=parseNetwork(*data,1,0);
        assert(section.declaredType==Type::Custom&&section.inferredType==Type::Star&&section.layoutType==Type::Star);
        assert(!section.typeMismatch&&section.missingStarHub&&section.hubId=="id:1"&&section.offHubLinks==0);
    }
    std::strcpy(data->type,"star");
    data->hubIndex=0;
    data->links[data->linkCount++]={{1,-1},{2,-1}};
    const auto different=parseNetwork(*data,2,0);
    assert(different.inferredType==Type::Mesh&&different.typeMismatch&&different.layoutType==Type::Star);
    assert(!different.missingStarHub&&different.offHubLinks==1&&different.graph.edges.size()==5);
    std::printf("Classification and warnings: PASS | %d aliases | %d variants | 1 mismatch | %d off-hub route | fallback hub\n",
                count,count,different.offHubLinks);
}

static void layouts() {
    const DisplayGraph fixtures[]={
        graph(5,{{3,0},{3,1},{3,2},{3,4}}),
        graph(4,{{0,1},{0,2},{0,3},{1,2},{1,3},{2,3}}),
        graph(5,{{0,3},{3,2},{2,4},{4,1},{1,0}}),
        graph(5,{{0,3},{3,2},{2,4},{4,1}}),
        graph(6,{{3,0},{3,2},{2,1},{2,4},{1,5}}),
        graph(2,{{0,1}}),
        graph(7,{{0,1},{1,2},{2,0},{2,3},{3,4},{4,5}})
    };
    const int anchors[]={3,0,3,1,2,1,0};
    for(int n=0;n<7;++n) {
        const auto type=Type(n);
        const auto& input=fixtures[n];
        const NetworkShape shape(input);
        assert(shape.infer()==type);
        assert(input.nodes.size()==shape.ids.size());
        const QString hub=type==Type::Star?id(3):QString();
        const auto positions=vizkit::topology::positions(input,type,hub);
        assert(positions==vizkit::topology::positions(input,type,hub));
        for(const auto& a:input.nodes) {
            assert(positions.contains(a.id)&&std::isfinite(positions.value(a.id).x())&&std::isfinite(positions.value(a.id).y()));
            for(const auto& b:input.nodes)
                if(a.id!=b.id) assert(QLineF(positions.value(a.id),positions.value(b.id)).length()>=132);
        }
        if(type==Type::Star||type==Type::Mesh) {
            QPointF centroid;
            for(const auto& p:positions) centroid+=p;
            assert(QLineF(QPointF(),centroid/positions.size()).length()<1e-6);
            const auto radius=QLineF(QPointF(),positions.value("0")).length();
            if(type==Type::Star) assert(positions.value(hub)==QPointF());
            for(auto it=positions.cbegin();it!=positions.cend();++it)
                if(it.key()!=hub) assert(std::abs(QLineF(QPointF(),it.value()).length()-radius)<1e-6);
        } else if(type==Type::Ring) {
            const auto order=shape.walk(true);
            for(int i=0;i<order.size();++i) {
                const auto a=positions.value(order.at(i)),b=positions.value(order.at((i+1)%order.size()));
                const double angle=std::atan2(a.x()*b.y()-a.y()*b.x(),QPointF::dotProduct(a,b));
                assert(std::abs(angle-2*3.14159265358979323846/order.size())<1e-6);
            }
        } else if(type==Type::Bus||type==Type::PointToPoint) {
            qreal last=-1e9;
            for(const auto& key:shape.walk(false)) {
                const auto p=positions.value(key);
                assert(p.y()==0&&p.x()>last);
                last=p.x();
            }
            if(type==Type::PointToPoint) assert(positions.size()==2);
        } else if(type==Type::Tree) {
            assert(shape.root(QString())=="3"&&shape.root("1")=="1");
            for(const auto& e:input.edges)
                assert(positions.value(e.first.nodeId).y()<positions.value(e.second.nodeId).y());
            assert(positions.value("1").y()==positions.value("4").y());
        }

        auto grown=input;
        Node newNode;
        newNode.id="new";
        grown.nodes.append(newNode);
        Edge extra;
        extra.first.nodeId=id(anchors[n]);
        extra.second.nodeId=newNode.id;
        if(type==Type::Ring) {
            grown.edges.removeAt(1);
            Edge next;
            next.first.nodeId=newNode.id;
            next.second.nodeId="2";
            grown.edges.append(next);
        }
        grown.edges.append(extra);
        const auto joined=vizkit::topology::positions(grown,type,hub,positions);
        assert(joined.size()==positions.size()+1);
        for(auto it=positions.cbegin();it!=positions.cend();++it) {
            assert(joined.value(it.key())==it.value());
            assert(QLineF(joined.value(it.key()),joined.value("new")).length()>=132);
        }
        if(type==Type::Bus) assert(joined.value("new").x()>joined.value("1").x());
        if(type==Type::Tree) assert(joined.value("new").y()>joined.value("2").y());
        const auto gone=grown.nodes.takeAt(n==0?0:grown.nodes.size()-2).id;
        const auto left=vizkit::topology::positions(grown,type,hub,joined);
        assert(!left.contains(gone)&&left.size()==positions.size());
        for(auto it=left.cbegin();it!=left.cend();++it) assert(it.value()==joined.value(it.key()));
    }
    for(int count:{128,512,2048,4096}) {
        const auto input=vizkit::topology::stressTree(count);
        const auto positions=vizkit::topology::positions(input.graph,Type::Tree,input.hubId);
        const auto region=vizkit::topology::panelBounds(positions);
        assert(positions.size()==count&&input.graph.edges.size()==count-1);
        for(const auto& edge:input.graph.edges)
            assert(positions.value(edge.first.nodeId).y()<positions.value(edge.second.nodeId).y());
        for(const auto& point:positions) assert(region.contains(point));
    }
    for(auto type:{Type::Star,Type::Ring}) {
        for(int count:{512,4096}) {
            auto input=graph(count,{});
            for(int i=1;i<count;++i) {
                Edge edge;
                edge.first.nodeId=id(type==Type::Star?0:i-1);
                edge.second.nodeId=id(i);
                input.edges.append(edge);
            }
            if(type==Type::Ring) {
                Edge closure;
                closure.first.nodeId=id(count-1);
                closure.second.nodeId=id(0);
                input.edges.append(closure);
            }
            assert(NetworkShape(input).infer()==type);
            const auto positions=vizkit::topology::positions(input,type,id(0));
            const auto region=vizkit::topology::panelBounds(positions);
            QSet<QPair<int,int>> centers;
            for(const auto& point:positions) {
                assert(std::isfinite(point.x())&&std::isfinite(point.y())&&region.contains(point));
                centers.insert(qMakePair(qRound(point.x()),qRound(point.y())));
            }
            assert(positions.size()==count&&centers.size()==count);
        }
    }
    std::puts("Inference and layout: PASS | 7 shapes | 7 stable joins | 7 stable leaves | 8 scale cases through 4096");
}

static void multipleNetworks() {
    double now=1;
    NetworkReceiver receiver([&]{return now;},200,2);
    SimulatedNetworkSource::publishFrame(receiver,1,42);
    const auto first=receiver.buffer().acquire();
    assert(first&&first->version==7&&first->networks.size()==7);
    QSet<int> types;
    QVector<QRectF> local;
    for(const auto& section:first->networks) {
        assert(section->layoutType==section->inferredType&&section->declaredType==section->layoutType);
        assert(!section->typeMismatch);
        types.insert(int(section->layoutType));
        const auto coordinates=vizkit::topology::positions(section->graph,section->layoutType,section->hubId);
        const auto solo=vizkit::topology::panelBounds(coordinates);
        for(const auto& point:coordinates) assert(solo.contains(point));
        local.append(solo);
    }
    int pairs=0;
    const auto tiled=vizkit::topology::tilePanels(local);
    assert(tiled.size()==7&&types.size()==7);
    for(int i=0;i<tiled.size();++i)
        for(int j=i+1;j<tiled.size();++j) {
            assert(!tiled.at(i).intersects(tiled.at(j)));
            ++pairs;
        }
    NetworkReceiver expiring([&]{return now;},10,2);
    SimulatedNetworkSource::publishFrame(expiring,1,42);
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
    const auto silent=expiring.buffer().acquire();
    assert(silent->version==7&&silent->networks.isEmpty());
    expiring.setPeriod(200);
    auto message=std::make_unique<RawNetworkPacket>();
    std::strcpy(message->name,"Campus Core");
    expiring.onReceive(*message);
    const auto next=expiring.buffer().acquire();
    assert(next->version==8&&next->networks.size()==1&&next->networks.contains("Campus Core"));
    assert(first->networks.size()==7&&first->networks.value("Campus Core")->version==1);
    std::printf("Multi-network: PASS | 7 sections and regions | %d clear region pairs | 7 expired during silence | 1 refreshed | 7 solo bounds\n",pairs);
}

static void renderGeometry() {
    const auto path=vizkit::topology::linkPath({0,0},{200,0});
    const auto forward=vizkit::topology::arrowheads(path,true,false);
    const auto reverse=vizkit::topology::arrowheads(path,false,true);
    const auto both=vizkit::topology::arrowheads(path,true,true);
    assert(path.elementCount()==2&&forward.size()==1&&reverse.size()==1&&both.size()==2);
    assert(forward[0][0].x()>forward[0][1].x()&&reverse[0][0].x()<reverse[0][1].x());
    assert(both[0]==forward[0]&&both[1]==reverse[0]&&vizkit::topology::linkWidth(3)>vizkit::topology::linkWidth(1));
    std::printf("Arrow and multiplicity geometry: PASS | 1 directed head | 2 heads on 1 cable | width %.2f vs %.2f\n",
                vizkit::topology::linkWidth(3),vizkit::topology::linkWidth(1));
}

int main() {
    classification();
    layouts();
    multipleNetworks();
    renderGeometry();
}
