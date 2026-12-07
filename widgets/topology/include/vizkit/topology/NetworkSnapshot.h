#pragma once
#include <vizkit/topology/NetworkTopology.h>
#include <QMap>
#include <vizkit/topology/NetworkSource.h>
#include <chrono>
#include <functional>
#include <memory>

namespace vizkit { namespace topology {
struct InterfacePair {
    QString sourcePortId;
    QString destPortId;
};

struct LinkActivity {
    QVector<InterfacePair> pairs;
    int multiplicity=0;
    int loadPercent=-1; // -1 for unknown; otherwise 0-100
    bool online=false;
};

struct Network {
    DisplayGraph graph;
    QVector<LinkActivity> linkActivity; // indexed in graph.edges order
    QString networkName;
    QString hubId;
    QString declaredName;
    NetworkTopologyType declaredType=NetworkTopologyType::Custom;
    NetworkTopologyType inferredType=NetworkTopologyType::Custom;
    NetworkTopologyType layoutType=NetworkTopologyType::Custom;
    bool typeMismatch=false;
    bool missingStarHub=false;
    int offHubLinks=0;
    quint64 version=0;
    std::chrono::steady_clock::time_point receivedAt;
    std::chrono::steady_clock::time_point expiresAt=std::chrono::steady_clock::time_point::max();
    double simulatedTime=0;
};

Network parseNetwork(const RawNetworkPacket&, quint64 version, double time);
Network parseNetwork(const RawNetworkPacket&, quint64 version, double time, NetworkLinkLoads);

struct NetworkSnapshot {
    quint64 version=0;
    double simulatedTime=0;
    QMap<QByteArray,std::shared_ptr<const Network>> networks;
};

class SnapshotBuffer {
public:
    struct Counters {
        quint64 received=0, swaps=0, overwritten=0, version=0;
    };
    // Single producer. The GUI and other readers may acquire concurrently.
    void publish(NetworkSnapshot snapshot);
    std::shared_ptr<const NetworkSnapshot> acquire(bool skipBusy=false);
    Counters counters() const;
    bool tryCounters(Counters&) const;

private:
    mutable std::mutex swapMutex_;
    std::shared_ptr<const NetworkSnapshot> slots_[2];
    unsigned front_=0;
    bool observed_=true;
    Counters counters_;
};

class NetworkReceiver final : public INetworkSink {
public:
    // The wire format has no observation timestamp. Supply a thread-safe
    // clock in the same time domain as joinTime and leaveTime.
    explicit NetworkReceiver(std::function<double()> time,int periodMs=500,int stalePeriods=5);
    void setPeriod(int periodMs);
    void onReceive(const RawNetworkPacket&) override;
    void onReceiveWithLinkLoads(const RawNetworkPacket&,NetworkLinkLoads) override;
    SnapshotBuffer& buffer() { return buffer_; }

private:
    void publishSection(const QByteArray& name,Network section);
    std::function<double()> time_;
    SnapshotBuffer buffer_;
    NetworkSnapshot latest_;
    std::atomic<int> periodMs_;
    const int stalePeriods_;
};
}} // namespace vizkit::topology
