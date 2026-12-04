#pragma once
#include <vizkit/topology/RawNetworkPacket.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace vizkit { namespace topology {

class INetworkSink {
public:
    virtual ~INetworkSink() = default;
    // The publisher owns the message and keeps it valid for this call.
    virtual void onReceive(const RawNetworkPacket&) = 0;
};

class INetworkSource {
public:
    virtual ~INetworkSource() = default;
    // Serialize lifecycle calls. A source serializes callbacks to its sink.
    virtual void start(INetworkSink*) = 0;
    // On return all callbacks have finished and no more can start.
    virtual void stop() = 0;
};

class SimulatedNetworkSource final : public INetworkSource {
public:
    explicit SimulatedNetworkSource(int periodMs=500, unsigned seed=42);
    ~SimulatedNetworkSource() override;
    void start(INetworkSink* sink) override;
    void stop() override;
    void setPeriod(int periodMs);
    static void publishFrame(INetworkSink&,unsigned step,unsigned seed);
    double simulatedTime() const { return double(step_.load(std::memory_order_relaxed)); }

private:
    void run(INetworkSink& sink);
    std::mutex mutex_;
    std::condition_variable changed_;
    int periodMs_;
    unsigned seed_;
    bool stopping_=false;
    std::atomic<unsigned> step_{0};
    std::thread worker_;
};
}} // namespace vizkit::topology
