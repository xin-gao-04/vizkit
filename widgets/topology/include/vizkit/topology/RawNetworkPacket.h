#pragma once
#include <cstdint>
#include <cstring>

namespace vizkit { namespace topology {

enum class DeviceKind : std::int32_t {
    Router, Switch, Server, Workstation, Printer, AccessPoint,
    Gateway, Sensor, Firewall, Storage, Unknown
};

struct DeviceInfo {
    const char* english;
    const char* chinese;
    const char* icon;
};
const DeviceInfo& deviceInfo(std::int32_t kindCode);

constexpr int MaxNodes=128;
constexpr int InterfaceCapacity=8;
constexpr int MaxLinks=3072;

struct RawInterface {
    char label[128]{};
    char address[32]{};

    // For terminated strings, use strcmp to compare contents. Array == checks
    // pointer identity after decay. The packet parser performs bounded reads.
    bool operator==(const RawInterface& other) const {
        return std::strcmp(label,other.label)==0&&std::strcmp(address,other.address)==0;
    }
    bool operator<(const RawInterface& other) const {
        return std::strcmp(address,other.address)<0;
    }
};

struct RawNode {
    std::uint32_t id=0;
    char deviceName[128]{};
    std::int32_t kindCode=static_cast<std::int32_t>(DeviceKind::Unknown);
    float joinTime=0;
    float leaveTime=0;
    int interfaceCount=0;
    RawInterface interfaces[InterfaceCapacity];
};

struct RawEndpoint {
    int nodeIndex=-1;
    int interfaceIndex=-1; // -1 indicates a node-level link

    bool operator==(const RawEndpoint& other) const {
        return nodeIndex==other.nodeIndex&&interfaceIndex==other.interfaceIndex;
    }
    bool operator<(const RawEndpoint& other) const {
        return nodeIndex<other.nodeIndex||
            (nodeIndex==other.nodeIndex&&interfaceIndex<other.interfaceIndex);
    }
};

struct RawLink {
    RawEndpoint source;
    RawEndpoint destination;

    bool operator==(const RawLink& other) const {
        return source==other.source&&destination==other.destination;
    }
    bool operator<(const RawLink& other) const {
        return source<other.source||(source==other.source&&destination<other.destination);
    }
};

// Allocate packets on the heap. Indices refer to entries in this packet.
struct RawNetworkPacket {
    char name[32]{};
    char type[32]{};
    int nodeCount=0;
    int linkCount=0;
    int hubIndex=-1;
    RawNode nodes[MaxNodes];
    RawLink links[MaxLinks];
};
}} // namespace vizkit::topology
