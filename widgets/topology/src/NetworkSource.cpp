#include <vizkit/topology/NetworkSource.h>
#include "NetworkPacketView.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>

namespace vizkit { namespace topology {
namespace {
using Kind=DeviceKind;
struct DemoDevice { const char* name; Kind kind; };
constexpr DemoDevice devices[]={
    {"core-rt-01",Kind::Router}, {"floor2-sw-03",Kind::Switch},
    {"ap-lobby",Kind::AccessPoint}, {"lab-ws-04",Kind::Workstation},
    {"nas-01",Kind::Storage}, {"print-02",Kind::Printer},
    {"edge-fw-01",Kind::Firewall}, {"cam-07",Kind::Sensor},
    {"branch-gw-01",Kind::Gateway}, {"apps-srv-02",Kind::Server}
};

constexpr struct DemoNetwork {
    const char* name;
    const char* type;
    int members;
    int deviceOffset;
} networks[]={
    {"Campus Core","star",6,0},
    {"Lab Floor","mesh",5,3},
    {"Data Center Ring","ring",6,4},
    {"Warehouse Sensors","bus",5,5},
    {"Guest Wi-Fi","tree",7,2},
    {"Branch Office P2P","point to point",2,8},
    {"Legacy Segment","legacy-v1",6,1}
};

void addInterface(RawNode& node,int port,unsigned subnet,int index) {
    auto& iface=node.interfaces[node.interfaceCount++];
    std::snprintf(iface.label,sizeof iface.label,"eth%d",port);
    std::snprintf(iface.address,sizeof iface.address,"10.42.%u.%d",subnet,10+index*3+port);
}

void fill(RawNode& node,const DemoDevice& device,int index,unsigned subnet,unsigned step,bool timed) {
    node=RawNode{};
    node.id=index+1;
    node.kindCode=static_cast<std::int32_t>(device.kind);
    std::snprintf(node.deviceName,sizeof node.deviceName,"%s",device.name);
    addInterface(node,0,subnet,index);
    if(timed&&index==2) {
        const auto cycle=((step-1)/8)*8;
        node.joinTime=float(cycle);
        node.leaveTime=float(cycle+2);
    }
    if(index==7) node.joinTime=float(((step-1)/8)*8+2);
}

int simulatedLinkLoad(const RawNetworkPacket& packet,const RawLink& link,quint64 frameVersion) {
    const auto key=[&packet](const RawEndpoint& endpoint) {
        const auto& node=packet.nodes[endpoint.nodeIndex];
        const auto port=endpoint.interfaceIndex<0?QString():detail::portId(node.interfaces[endpoint.interfaceIndex]);
        return detail::endpointKey(detail::nodeId(node),port);
    };
    quint32 hash=2166136261u;
    const auto endpoints=key(link.source)+'>'+key(link.destination);
    for(const auto c:endpoints) hash=(hash^c.unicode())*16777619u;
    return 20+int((hash+frameVersion*17)%76);
}
}

SimulatedNetworkSource::SimulatedNetworkSource(int periodMs,unsigned seed)
    :periodMs_(std::max(20,std::min(2000,periodMs))),seed_(seed) {}

SimulatedNetworkSource::~SimulatedNetworkSource() { stop(); }

void SimulatedNetworkSource::start(INetworkSink* sink) {
    if(worker_.joinable()||!sink) return;
    stopping_=false;
    step_.store(0,std::memory_order_relaxed);
    worker_=std::thread([this,sink]{run(*sink);});
}

void SimulatedNetworkSource::stop() {
    if(!worker_.joinable()) return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_=true;
    }
    changed_.notify_one();
    worker_.join();
}

void SimulatedNetworkSource::setPeriod(int periodMs) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        periodMs_=std::max(20,std::min(2000,periodMs));
    }
    changed_.notify_one();
}

void SimulatedNetworkSource::publishFrame(INetworkSink& sink,unsigned step,unsigned seed) {
    auto data=std::make_unique<RawNetworkPacket>();
    std::array<int,MaxLinks> loads;
    std::mt19937 random(seed);
    const unsigned phase=(step?step-1:0)%8;
    step=step?step:1;
    const int deviceCount=int(sizeof devices/sizeof *devices);
    constexpr int networkCount=int(sizeof networks/sizeof *networks);
    for(int network=0;network<networkCount;++network) {
        const auto& spec=networks[network];
        const unsigned subnet=1+random()%253;
        const int members=spec.members;
        std::snprintf(data->name,sizeof data->name,"%s",spec.name);
        std::snprintf(data->type,sizeof data->type,"%s",spec.type);
        data->hubIndex=-1;
        data->nodeCount=members;
        data->linkCount=0;
        for(int i=0;i<members;++i)
            fill(data->nodes[i],devices[(i+spec.deviceOffset)%deviceCount],i,subnet,step,network!=5);
        const auto link=[&](int src,int dest,int srcPort=0,int destPort=0) {
            data->links[data->linkCount++]={{src,srcPort},{dest,destPort}};
        };
        if(network==0) {
            data->hubIndex=0;
            for(int i=1;i<members;++i) {
                if(i==4&&phase>=1) link(i,0);
                else link(0,i);
            }
            link(1,0);
            for(int port=1;port<=2;++port) {
                addInterface(data->nodes[1],port,subnet,1);
                link(0,1,0,port);
            }
            if(phase>=1&&phase<=5) {
                const int entry=data->nodeCount++;
                fill(data->nodes[entry],devices[7],7,subnet,step,false);
                link(0,entry);
            }
        } else if(network==1) {
            for(int i=0;i<members;++i)
                for(int j=i+1;j<members;++j)
                    if((i+j+phase)%2) link(i,j);
                    else link(j,i);
        } else if(network==2) {
            const int order[]={0,4,2,3,1,5};
            for(int i=0;i<members;++i) link(order[i],order[(i+1)%members]);
        } else if(network==3) {
            const int order[]={0,2,4,1,3};
            for(int i=1;i<members;++i) link(order[i-1],order[i]);
        } else if(network==4) {
            data->hubIndex=0;
            for(int i=1;i<members;++i) link((i-1)/2,i);
        } else if(network==5) {
            if(phase%2) link(1,0);
            else link(0,1);
        } else {
            link(0,1); link(1,3); link(3,0); link(3,4); link(1,2);
            if(phase%2) link(4,2);
        }
        const auto frameVersion=(quint64(step)-1)*networkCount+network+1;
        for(int i=0;i<data->linkCount;++i) loads[i]=simulatedLinkLoad(*data,data->links[i],frameVersion);
        sink.onReceiveWithLinkLoads(*data,{loads.data(),data->linkCount});
    }
}

void SimulatedNetworkSource::run(INetworkSink& sink) {
    for(unsigned step=1;;++step) {
        step_.store(step,std::memory_order_relaxed);
        publishFrame(sink,step,seed_);
        std::unique_lock<std::mutex> lock(mutex_);
        while(!stopping_) {
            const int period=periodMs_;
            if(!changed_.wait_for(lock,std::chrono::milliseconds(period),
                    [&]{return stopping_||periodMs_!=period;})) break;
        }
        if(stopping_) return;
    }
}
}} // namespace vizkit::topology
