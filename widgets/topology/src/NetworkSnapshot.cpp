#include <vizkit/topology/NetworkSnapshot.h>
#include <QSet>
#include <cmath>
#include <utility>

namespace vizkit { namespace topology {
const DeviceInfo& deviceInfo(std::int32_t kindCode) {
    static const DeviceInfo kinds[]={
        {"Router",u8"\u8def\u7531\u5668","router"},
        {"Switch",u8"\u4ea4\u6362\u673a","switch"},
        {"Server",u8"\u670d\u52a1\u5668","server"},
        {"Workstation",u8"\u5de5\u4f5c\u7ad9","workstation"},
        {"Printer",u8"\u6253\u5370\u673a","printer"},
        {"Access Point",u8"\u65e0\u7ebf\u63a5\u5165\u70b9","access-point"},
        {"Gateway",u8"\u7f51\u5173","router"},
        {"Sensor",u8"\u4f20\u611f\u5668","access-point"},
        {"Firewall",u8"\u9632\u706b\u5899","router"},
        {"Storage",u8"\u5b58\u50a8","server"},
        {"Unknown",u8"\u672a\u77e5\u7c7b\u578b","unknown"}
    };
    const int unknown=static_cast<int>(DeviceKind::Unknown);
    static_assert(sizeof kinds/sizeof *kinds==unknown+1,"One row per device kind");
    return kinds[kindCode>=0&&kindCode<unknown?kindCode:unknown];
}

namespace {
template<size_t N>
QByteArray bytes(const char (&field)[N]) {
    const auto* end=static_cast<const char*>(std::memchr(field,0,N));
    return QByteArray(field,end?int(end-field):int(N));
}

QString nodeId(const RawNode& node) {
    if(node.id) return QStringLiteral("id:%1").arg(node.id);
    const auto name=bytes(node.deviceName);
    return name.isEmpty()?QString():QStringLiteral("name:")+QString::fromLatin1(name.toHex());
}

QString portId(const RawInterface& iface) {
    return QString::fromLatin1(bytes(iface.label).toHex()+':'+bytes(iface.address).toHex());
}

bool online(const RawNode& node,double time) {
    const auto joined=node.joinTime, left=node.leaveTime;
    return std::isfinite(joined)&&std::isfinite(left)&&joined>=0&&left>=0&&
        joined<=time&&(left==0||time<left);
}

quint32 activityHash(const QString& key) {
    quint32 hash=2166136261u;
    for(const auto c:key) hash=(hash^c.unicode())*16777619u;
    return hash;
}
}

Network parseNetwork(const RawNetworkPacket& data,quint64 version,double time) {
    Network result;
    result.receivedAt=std::chrono::steady_clock::now();
    result.version=version;
    result.simulatedTime=std::isfinite(time)&&time>=0?time:0;
    result.networkName=QString::fromUtf8(bytes(data.name));
    result.declaredName=QString::fromUtf8(bytes(data.type)).trimmed();
    result.declaredType=classifyTopology(result.declaredName);
    QHash<QString,int> nodeIndex;
    QVector<QHash<QString,int>> portIndexes;
    auto& graph=result.graph;
    const int nodeCount=qBound(0,data.nodeCount,MaxNodes);
    QVector<QString> nodeIds(nodeCount);
    QVector<QVector<QString>> interfaceIds(nodeCount);
    for(int i=0;i<nodeCount;++i) {
        const auto& raw=data.nodes[i];
        const auto key=nodeId(raw);
        if(key.isEmpty()) continue;
        nodeIds[i]=key;
        int index=nodeIndex.value(key,-1);
        if(index<0) {
            Node node;
            node.id=key;
            node.title=QString::fromUtf8(bytes(raw.deviceName));
            if(node.title.isEmpty()) node.title=key;
            const auto& kind=deviceInfo(raw.kindCode);
            node.kind=QString::fromLatin1(kind.icon);
            node.labels.insert(QStringLiteral("kind"),QString::fromLatin1(kind.english));
            node.labels.insert(QStringLiteral("kindChinese"),QString::fromUtf8(kind.chinese));
            node.status=Status::Offline;
            index=graph.nodes.size();
            nodeIndex.insert(key,index);
            graph.nodes.append(node);
            portIndexes.append(QHash<QString,int>());
        }
        auto& node=graph.nodes[index];
        const auto status=online(raw,result.simulatedTime)?Status::Online:Status::Offline;
        if(status==Status::Online) node.status=status;
        auto& ports=portIndexes[index];
        const int count=qBound(0,raw.interfaceCount,InterfaceCapacity);
        for(int j=0;j<count;++j) {
            const auto& iface=raw.interfaces[j];
            const auto id=portId(iface);
            interfaceIds[i].append(id);
            const auto existing=ports.constFind(id);
            if(existing!=ports.cend()) {
                if(status==Status::Online) node.ports[*existing].status=status;
                continue;
            }
            Port port;
            port.id=id;
            port.label=QString::fromUtf8(bytes(iface.label));
            port.labels.insert(QStringLiteral("address"),QString::fromUtf8(bytes(iface.address)));
            port.status=status;
            ports.insert(id,node.ports.size());
            node.ports.append(port);
        }
    }
    using Type=NetworkTopologyType;
    const auto hub=nodeIds.value(data.hubIndex);
    const int linkCount=qBound(0,data.linkCount,MaxLinks);

    QHash<QPair<QString,QString>,int> edgeIndexes;
    QSet<QPair<QString,QString>> pairKeys;
    const auto addLink=[&](const QString& from,const QString& to,const QString& sourcePort,const QString& destPort) {
        const auto route=qMakePair(from,to);
        // Length prefix keeps every node and interface pair unambiguous.
        const auto endpointKey=[](const QString& node,const QString& port) {
            return QString::number(node.size())+':'+node+port;
        };
        const auto pair=qMakePair(endpointKey(from,sourcePort),endpointKey(to,destPort));
        if(pairKeys.contains(pair)) return;
        pairKeys.insert(pair);
        int index=edgeIndexes.value(route,-1);
        if(index<0) {
            Edge edge;
            edge.id=from+'>'+to;
            edge.first.nodeId=from;
            edge.second.nodeId=to;
            index=graph.edges.size();
            edgeIndexes.insert(route,index);
            graph.edges.append(edge);
            result.linkActivity.append(LinkActivity());
        }
        auto& activity=result.linkActivity[index];
        activity.pairs.append({sourcePort,destPort});
        ++activity.multiplicity;
        const int load=20+int((activityHash(pair.first+'>'+pair.second)+version*17)%76);
        activity.loadPercent=qMax(activity.loadPercent,load);
    };
    const auto resolve=[&](const RawEndpoint& raw,Endpoint& endpoint,Status& status) {
        endpoint.nodeId=nodeIds.value(raw.nodeIndex);
        if(endpoint.nodeId.isEmpty()) return false;
        const int index=nodeIndex.value(endpoint.nodeId);
        const auto& node=graph.nodes.at(index);
        if(raw.interfaceIndex==-1) {
            status=node.status;
            return true;
        }
        endpoint.portId=interfaceIds.at(raw.nodeIndex).value(raw.interfaceIndex);
        if(endpoint.portId.isEmpty()) return false;
        status=node.ports.at(portIndexes.at(index).value(endpoint.portId)).status;
        return true;
    };
    for(int i=0;i<linkCount;++i) {
        const auto& link=data.links[i];
        Endpoint from,to;
        Status fromStatus,toStatus;
        if(!resolve(link.source,from,fromStatus)||!resolve(link.destination,to,toStatus)||from.nodeId==to.nodeId)
            continue;
        addLink(from.nodeId,to.nodeId,from.portId,to.portId);
        auto& activity=result.linkActivity[edgeIndexes.value(qMakePair(from.nodeId,to.nodeId))];
        activity.online|=fromStatus==Status::Online&&toStatus==Status::Online;
    }
    const NetworkShape shape(graph);
    result.inferredType=shape.infer();
    result.layoutType=result.declaredType==Type::Custom?result.inferredType:result.declaredType;
    result.typeMismatch=result.declaredType!=Type::Custom&&result.declaredType!=result.inferredType;
    if(result.layoutType==Type::Star) {
        result.missingStarHub=!nodeIndex.contains(hub);
        result.hubId=result.missingStarHub?shape.highestDegree():hub;
    } else if(result.layoutType==Type::Tree) {
        result.hubId=shape.root(hub);
    }
    for(int i=0;i<graph.edges.size();++i) {
        auto& edge=graph.edges[i];
        const auto& activity=result.linkActivity.at(i);
        if(result.layoutType==Type::Star&&edge.first.nodeId!=result.hubId&&edge.second.nodeId!=result.hubId)
            ++result.offHubLinks;
        edge.status=activity.online?Status::Online:Status::Offline;
        if(!activity.online) continue;
        auto& src=graph.nodes[nodeIndex.value(edge.first.nodeId)];
        auto& dst=graph.nodes[nodeIndex.value(edge.second.nodeId)];
        src.loadPercent=qMax(src.loadPercent,activity.loadPercent);
        dst.loadPercent=qMax(dst.loadPercent,activity.loadPercent);
    }
    return result;
}

void SnapshotBuffer::publish(NetworkSnapshot snapshot) {
    // Only the writer changes slot pointers. Readers look at the front under
    // the mutex. Building and releasing the old back happen outside the lock.
    const auto back=1-front_;
    slots_[back]=std::make_shared<const NetworkSnapshot>(std::move(snapshot));
    std::lock_guard<std::mutex> lock(swapMutex_);
    if(!observed_) ++counters_.overwritten;
    front_=back;
    observed_=false;
    ++counters_.received;
    ++counters_.swaps;
    counters_.version=slots_[front_]->version;
}

std::shared_ptr<const NetworkSnapshot> SnapshotBuffer::acquire(bool skipBusy) {
    std::shared_ptr<const NetworkSnapshot> snapshot;
    {
        std::unique_lock<std::mutex> lock(swapMutex_,std::defer_lock);
        if(skipBusy) {
            if(!lock.try_lock()) return {};
        } else {
            lock.lock();
        }
        observed_=true;
        snapshot=slots_[front_];
    }
    if(!snapshot) return {};
    const auto now=std::chrono::steady_clock::now();
    // Filter outside the handoff lock so stale sections disappear even in silence.
    std::shared_ptr<NetworkSnapshot> active;
    for(auto it=snapshot->networks.cbegin();it!=snapshot->networks.cend();++it) {
        if(now<it.value()->expiresAt) continue;
        if(!active) active=std::make_shared<NetworkSnapshot>(*snapshot);
        active->networks.remove(it.key());
    }
    return active?std::shared_ptr<const NetworkSnapshot>(std::move(active)):snapshot;
}

SnapshotBuffer::Counters SnapshotBuffer::counters() const {
    std::lock_guard<std::mutex> lock(swapMutex_);
    return counters_;
}

bool SnapshotBuffer::tryCounters(Counters& result) const {
    std::unique_lock<std::mutex> lock(swapMutex_,std::try_to_lock);
    if(!lock.owns_lock()) return false;
    result=counters_;
    return true;
}

NetworkReceiver::NetworkReceiver(std::function<double()> time,int periodMs,int stalePeriods)
    :time_(std::move(time)),periodMs_(qMax(1,periodMs)),stalePeriods_(qMax(1,stalePeriods)) {}

void NetworkReceiver::setPeriod(int periodMs) {
    periodMs_.store(qMax(1,periodMs),std::memory_order_relaxed);
}

void NetworkReceiver::onReceive(const RawNetworkPacket& data) {
    auto section=parseNetwork(data,++latest_.version,time_());
    const auto timeout=std::chrono::milliseconds(qint64(periodMs_.load(std::memory_order_relaxed))*stalePeriods_);
    section.expiresAt=section.receivedAt+timeout;
    latest_.simulatedTime=section.simulatedTime;
    const auto now=section.receivedAt;
    latest_.networks.insert(bytes(data.name),std::make_shared<const Network>(std::move(section)));
    for(auto it=latest_.networks.begin();it!=latest_.networks.end();) {
        if(now>=it.value()->expiresAt) it=latest_.networks.erase(it);
        else ++it;
    }
    buffer_.publish(latest_);
}
}} // namespace vizkit::topology
