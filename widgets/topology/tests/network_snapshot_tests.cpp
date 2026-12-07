#ifdef NDEBUG
#undef NDEBUG
#endif
#include <vizkit/topology/NetworkSnapshot.h>
#include "SmokeFixtures.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <type_traits>
#include <utility>

using namespace vizkit::topology;

using Kind=DeviceKind;

static RawNode node(unsigned id,Kind kind,const char* name,const char* port,const char* ip,
                    float joined=0,float left=0) {
    RawNode value;
    value.id=id;
    value.kindCode=static_cast<std::int32_t>(kind);
    std::strcpy(value.deviceName,name);
    value.interfaceCount=1;
    std::strcpy(value.interfaces[0].label,port);
    std::strcpy(value.interfaces[0].address,ip);
    value.joinTime=joined;
    value.leaveTime=left;
    return value;
}

static void parseTest() {
    static_assert(std::is_standard_layout<RawNetworkPacket>::value,"Packet layout");
    static_assert(std::is_trivially_copyable<RawNetworkPacket>::value,"Packet copy");
    auto data=std::make_unique<RawNetworkPacket>();
    std::strcpy(data->type,"STAR");
    data->hubIndex=0;
    data->nodes[0]=node(1,Kind::Router,"Core","NIC","1");
    data->nodes[1]=node(2,Kind::AccessPoint,"Lobby","LAN","2",1,4);
    data->nodes[1].interfaceCount=2;
    std::strcpy(data->nodes[1].interfaces[1].label,"Wi-Fi");
    std::strcpy(data->nodes[1].interfaces[1].address,"3");
    data->nodes[2]=node(0,Kind::Server,"Admin","LAN","4",3,0);
    data->nodeCount=3;
    data->links[0]={{1,0},{0,0}};
    data->links[1]={{1,1},{0,0}};
    data->links[2]={{0,0},{1,1}};
    data->links[3]={{0,0},{2,0}};
    data->links[4]=data->links[0];
    data->linkCount=5;
    const auto snapshot=parseNetwork(*data,12,2);
    assert(accept(snapshot.graph).ok());
    assert(snapshot.version==12&&snapshot.simulatedTime==2&&snapshot.hubId=="id:1");
    assert(snapshot.graph.nodes.size()==3&&snapshot.graph.edges.size()==3);
    const auto& nodes=snapshot.graph.nodes;
    assert(nodes[0].id=="id:1"&&nodes[1].id=="id:2"&&nodes[2].id=="name:41646d696e");
    assert(nodes[1].ports.size()==2&&nodes[1].ports[1].label=="Wi-Fi"&&nodes[1].ports[1].labels["address"]=="3");
    assert(nodes[1].status==Status::Online&&nodes[2].status==Status::Offline);
    assert(snapshot.graph.edges[0].id=="id:2>id:1"&&snapshot.linkActivity[0].multiplicity==2);
    assert(snapshot.linkActivity[0].pairs[0].sourcePortId==nodes[1].ports[0].id);
    assert(snapshot.linkActivity[0].pairs[1].sourcePortId==nodes[1].ports[1].id);
    assert(snapshot.graph.edges[1].id=="id:1>id:2"&&snapshot.graph.edges[2].second.nodeId==nodes[2].id);
    for(const auto& item:nodes) assert(item.loadPercent==-1);
    for(const auto& activity:snapshot.linkActivity) assert(activity.loadPercent==-1);

    const int loads[]={24,67,0,101,82};
    NetworkReceiver receiver([]{return 2.;});
    receiver.onReceiveWithLinkLoads(*data,{loads,5});
    const auto measuredSnapshot=receiver.buffer().acquire();
    assert(measuredSnapshot&&measuredSnapshot->networks.size()==1);
    const auto observed=measuredSnapshot->networks.constBegin().value();
    assert(observed->linkActivity[0].multiplicity==2&&observed->linkActivity[0].loadPercent==82);
    assert(observed->linkActivity[1].loadPercent==0&&observed->linkActivity[2].loadPercent==-1);
    assert(observed->graph.nodes[0].loadPercent==82&&observed->graph.nodes[1].loadPercent==82&&
           observed->graph.nodes[2].loadPercent==-1);
    std::strcpy(data->type,u8"\u661f\u578b");
    const auto later=parseNetwork(*data,13,4);
    assert(later.hubId=="id:1"&&later.graph.nodes[1].status==Status::Offline&&later.graph.nodes[2].status==Status::Online);
    std::strcpy(data->type,"mesh");
    assert(parseNetwork(*data,14,4).hubId.isEmpty());

    const char* labels[]={"Router","Switch","Server","Workstation","Printer","Access Point",
        "Gateway","Sensor","Firewall","Storage","Unknown"};
    const char* localized[]={
        u8"\u8def\u7531\u5668",u8"\u4ea4\u6362\u673a",u8"\u670d\u52a1\u5668",
        u8"\u5de5\u4f5c\u7ad9",u8"\u6253\u5370\u673a",u8"\u65e0\u7ebf\u63a5\u5165\u70b9",
        u8"\u7f51\u5173",u8"\u4f20\u611f\u5668",u8"\u9632\u706b\u5899",
        u8"\u5b58\u50a8",u8"\u672a\u77e5\u7c7b\u578b"
    };
    data->nodeCount=int(sizeof labels/sizeof *labels); data->linkCount=0;
    for(int i=0;i<data->nodeCount;++i) data->nodes[i]=node(i+1,Kind(i),"Office","LAN","1");
    const auto devices=parseNetwork(*data,15,0);
    for(int i=0;i<data->nodeCount;++i) {
        assert(devices.graph.nodes[i].labels["kind"]==QString::fromLatin1(labels[i]));
        assert(devices.graph.nodes[i].labels["kindChinese"]==QString::fromUtf8(localized[i]));
        assert((devices.graph.nodes[i].kind=="unknown")== (Kind(i)==Kind::Unknown));
    }

    const RawInterface firstInterface={"LAN","1"};
    auto secondInterface=firstInterface;
    assert(&firstInterface.address[0]!=&secondInterface.address[0]);
    assert(firstInterface==secondInterface&&!(firstInterface<secondInterface)&&!(secondInterface<firstInterface));
    std::strcpy(secondInterface.label,"Wi-Fi");
    assert(!(firstInterface==secondInterface)&&!(firstInterface<secondInterface));
    std::strcpy(secondInterface.address,"3");
    assert(firstInterface<secondInterface);
    const RawLink first={{0,0},{1,0}}, second={{0,0},{1,0}};
    const RawLink different={{0,0},{1,1}}, reversed={first.destination,first.source};
    assert(first==second&&!(first<second)&&!(second<first));
    assert(!(first==different)&&first<different);
    assert(!(first==reversed)&&first<reversed);
    std::printf("Packet parse, directed/star mapping and comparators: PASS | %zu packet bytes | %d device kinds | 3 nodes | 3 routes\n",
        sizeof(RawNetworkPacket),data->nodeCount);
}

static void garbageTest() {
    auto data=std::make_unique<RawNetworkPacket>();
    std::memset(static_cast<void*>(data.get()),0,sizeof(RawNetworkPacket));
    assert(parseNetwork(*data,0,0).graph.nodes.isEmpty());
    data->nodeCount=-5; data->linkCount=-1;
    assert(parseNetwork(*data,1,0).graph.edges.isEmpty());
    data->nodeCount=99999; data->linkCount=99999;
    auto& first=data->nodes[MaxNodes-1];
    first.id=1;
    first.interfaceCount=99999;
    for(auto& iface:first.interfaces) {
        std::memset(iface.address,0xff,sizeof iface.address);
        std::memset(iface.label,0xff,sizeof iface.label);
    }
    std::memset(first.deviceName,0xff,sizeof first.deviceName);
    std::memset(data->name,0xff,sizeof data->name);
    std::memset(data->type,'Z',sizeof data->type);
    first.kindCode=999;
    first.joinTime=std::numeric_limits<float>::quiet_NaN();
    data->nodes[0]=first;
    data->nodes[1]=first;
    data->nodes[1].joinTime=0;
    data->nodes[1].leaveTime=2;
    data->nodes[2]=node(2,Kind::Printer,"Print","LAN","2",3,2);
    data->nodes[3]=node(3,Kind::Server,"Admin","LAN","3",-1,0);
    data->nodes[4]=node(4,Kind::Switch,"Spare","LAN","4",0,std::numeric_limits<float>::infinity());
    data->nodes[5]=node(5,Kind::Workstation,"Meeting","LAN","5",0,0);
    data->nodes[5].interfaceCount=-100;
    data->links[0]={{0,0},{MaxNodes,0}};
    data->links[1]={{0,0},{0,0}};
    data->links[2]={{0,0},{5,0}};
    data->links[3]={{0,InterfaceCapacity},{5,-1}};
    data->links[MaxLinks-1]={{MaxNodes-1,InterfaceCapacity-1},{5,-1}};
    const auto result=parseNetwork(*data,2,std::numeric_limits<double>::infinity());
    const auto repeated=parseNetwork(*data,2,0);
    assert(result.simulatedTime==0&&accept(result.graph).ok());
    assert(result.graph.nodes.size()==5&&result.graph.edges.size()==1);
    const auto& firstNode=result.graph.nodes[0];
    assert(firstNode.kind=="unknown"&&firstNode.labels["kind"]=="Unknown");
    assert(firstNode.labels["kindChinese"]==QString::fromUtf8(u8"\u672a\u77e5\u7c7b\u578b"));
    assert(firstNode.ports.size()==1&&firstNode.status==Status::Online);
    assert(firstNode.title.size()==128&&firstNode.ports[0].label.size()==128&&firstNode.ports[0].labels["address"].size()==32);
    assert(result.networkName.size()==32&&result.declaredName.size()==32&&result.graph.edges[0].id=="id:1>id:5");
    assert(result.graph.edges[0].id==repeated.graph.edges[0].id&&
        result.linkActivity[0].loadPercent==repeated.linkActivity[0].loadPercent);
    for(int i=1;i<4;++i) assert(result.graph.nodes[i].status==Status::Offline);
    assert(parseNetwork(*data,3,2).graph.nodes[0].status==Status::Offline);
    std::puts("Packet bounds and malformed input: PASS | caps 128 nodes / 8 interfaces / 3072 links | 5 nodes | 1 valid route");
}

static void stressPacketsTest() {
    const int count=2048;
    const auto section=stressTree(count);
    const auto& nodes=section.graph.nodes;
    const auto& edges=section.graph.edges;
    assert(accept(section.graph).ok());
    assert(nodes.size()==count&&edges.size()==count-1&&section.linkActivity.size()==edges.size());
    assert(section.inferredType==NetworkTopologyType::Tree&&!section.typeMismatch&&section.hubId=="id:1");
    for(int i=0;i<count;++i) {
        assert(nodes[i].id==QStringLiteral("id:%1").arg(i+1));
        assert(nodes[i].labels.value("kind")=="Workstation");
        if(i==0) continue;
        const auto& activity=section.linkActivity.at(i-1);
        assert(edges[i-1].first.nodeId==nodes[(i-1)/3].id&&edges[i-1].second.nodeId==nodes[i].id);
        assert(activity.multiplicity==1&&activity.pairs.size()==1&&activity.loadPercent>=20);
        const bool online=i%4!=1&&((i-1)/3)%4!=1;
        assert(activity.online==online);
    }
    std::puts("Stress packet assembly: PASS | 2048 parsed nodes | 2047 parsed routes");
}

static void bufferTest() {
    SnapshotBuffer buffer;
    const auto publish=[&](quint64 version) {
        Network snap;
        snap.version=version;
        snap.simulatedTime=double(version)*2;
        snap.graph.nodes.resize(8);
        for(int i=0;i<8;++i) snap.graph.nodes[i].loadPercent=int((version+i)%101);
        NetworkSnapshot combined;
        combined.version=snap.version;
        combined.simulatedTime=snap.simulatedTime;
        combined.networks.insert("test",std::make_shared<const Network>(std::move(snap)));
        buffer.publish(std::move(combined));
    };
    publish(1);
    const auto held=buffer.acquire();
    // Two publications with no reader give a deterministic overwrite.
    publish(2); publish(3);
    assert(buffer.counters().overwritten==1);
    std::atomic<bool> done{false};
    std::atomic<unsigned> reads{0},errors{0};
    const auto read=[&] {
        quint64 last=0;
        while(!done.load(std::memory_order_relaxed)) {
            auto snap=buffer.acquire();
            if(!snap||snap->version<last||snap->simulatedTime!=double(snap->version)*2||snap->networks.size()!=1||snap->networks.value("test")->graph.nodes.size()!=8||
                snap->networks.value("test")->version!=snap->version) {
                ++errors;
                continue;
            }
            last=snap->version;
            for(int i=0;i<8;++i)
                if(snap->networks.value("test")->graph.nodes[i].loadPercent!=int((last+i)%101)) ++errors;
            ++reads;
        }
    };
    const auto start=std::chrono::steady_clock::now();
    std::thread a(read),b(read);
    std::thread writer([&] {
        const auto end=start+std::chrono::milliseconds(1100);
        for(quint64 version=4;std::chrono::steady_clock::now()<end;++version) publish(version);
        done.store(true,std::memory_order_relaxed);
    });
    writer.join(); a.join(); b.join();
    const auto totals=buffer.counters();
    const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    assert(totals.received==totals.swaps&&totals.version==totals.swaps);
    assert(totals.swaps/seconds>=3000&&reads.load()>0&&errors.load()==0&&totals.overwritten>0);
    assert(held->version==1&&held->simulatedTime==2&&held->networks.value("test")->graph.nodes[7].loadPercent==8);
    std::printf("Double buffer concurrency and held snapshot: PASS | received=%llu swaps=%llu overwritten=%llu version=%llu reads=%u inconsistencies=%u | %.0f swaps/s\n",
        totals.received,totals.swaps,totals.overwritten,totals.version,reads.load(),errors.load(),totals.swaps/seconds);
}

int main() {
    parseTest();
    garbageTest();
    stressPacketsTest();
    bufferTest();
    std::puts("Network snapshot tests passed (4 groups).");
}
