#pragma once

#include <vizkit/topology/NetworkSource.h>
#include <QWidget>
#include <functional>

namespace vizkit { namespace topology {

namespace detail { struct DemoAccess; }

class TopologyWidget final : public QWidget {
public:
    // The source must outlive the widget. The time callback may run on the source thread.
    explicit TopologyWidget(INetworkSource& source, std::function<double()> networkTime,
                            int renderMs = 33, int publisherMs = 500, int stalePeriods = 5,
                            std::function<void(int)> setPublisherPeriod = {}, QWidget* parent = nullptr);
    ~TopologyWidget() override;

    // Starts the source and the render timer. Destruction stops the source.
    void start();

private:
    friend struct detail::DemoAccess;
    class View;
    View* const view_;
};

}} // namespace vizkit::topology
