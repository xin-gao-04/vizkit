#pragma once

#include <vizkit/topology/NetworkSnapshot.h>

namespace vizkit { namespace topology { namespace detail {

struct NetworkPacketView {
    QByteArray name;
    QByteArray type;
    const RawNode* nodes;
    const RawLink* links;
    int nodeCount;
    int linkCount;
    int hubIndex;
};

using DeviceLookup=const DeviceInfo& (*)(std::int32_t);
Network parseNetworkView(const NetworkPacketView&,quint64 version,double time,DeviceLookup,NetworkLinkLoads={});

template<size_t N>
QByteArray packetBytes(const char (&field)[N]) {
    const auto* end=static_cast<const char*>(std::memchr(field,0,N));
    return QByteArray(field,end?int(end-field):int(N));
}

inline QString nodeId(const RawNode& node) {
    if(node.id) return QStringLiteral("id:%1").arg(node.id);
    const auto name=packetBytes(node.deviceName);
    return name.isEmpty()?QString():QStringLiteral("name:")+QString::fromLatin1(name.toHex());
}

inline QString portId(const RawInterface& iface) {
    return QString::fromLatin1(packetBytes(iface.label).toHex()+':'+packetBytes(iface.address).toHex());
}

// Length prefix keeps each node and interface pair unambiguous.
inline QString endpointKey(const QString& node,const QString& port) {
    return QString::number(node.size())+':'+node+port;
}

}}} // namespace vizkit::topology::detail
