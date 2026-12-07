#include <vizkit/topology/EffectLayer.h>
#include <vizkit/topology/NetworkSnapshot.h>
#include <vizkit/topology/TopologyWidget.h>
#include "../tests/SmokeFixtures.h"
#include "../../../tests/BenchmarkSamples.h"
#include "../../../tools/OffscreenPlatform.h"
#include <QApplication>
#include <QCheckBox>
#include <QEventLoop>
#include <QGraphicsView>
#include <QImage>
#include <QPaintEvent>
#include <QPainter>
#include <QTimer>
#include <memory>
#include <vector>

using namespace vizkit::topology;
using namespace vizkit::benchmarks;

namespace {

constexpr int totalNodes = 2048;
constexpr int width = 960;
constexpr int height = 600;

class OfficeSource final : public INetworkSource {
public:
    explicit OfficeSource(int nodeCount)
    {
        for (int first = 0; first < nodeCount; first += MaxNodes) {
            auto packet = std::make_unique<RawNetworkPacket>();
            std::snprintf(packet->name, sizeof packet->name, "Studio %d", first / MaxNodes + 1);
            std::strcpy(packet->type, "tree");
            packet->nodeCount = qMin(MaxNodes, nodeCount - first);
            for (int i = 0; i < packet->nodeCount; ++i) {
                auto& node = packet->nodes[i];
                node.id = first + i + 1;
                node.kindCode = static_cast<int>(DeviceKind::Workstation);
                std::snprintf(node.deviceName, sizeof node.deviceName, "Desk %d", first + i + 1);
                if (i > 0)
                    packet->links[packet->linkCount++] = {{(i - 1) / 3, -1}, {i, -1}};
            }
            packets_.push_back(std::move(packet));
        }
    }

    void start(INetworkSink* sink) override
    {
        for (const auto& packet : packets_)
            sink->onReceive(*packet);
    }

    void stop() override {}

private:
    std::vector<std::unique_ptr<RawNetworkPacket>> packets_;
};

class PaintProbe final : public QObject {
public:
    int frames = 0;
    Samples area;

protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Paint) {
            const auto& region = static_cast<QPaintEvent*>(event)->region();
            double pixels = 0;
            for (const auto& rect : region)
                pixels += rect.width() * rect.height();
            if (++frames > 5)
                area.add(pixels);
        }
        return false;
    }
};

bool parsing()
{
    OfficeSource source(totalNodes);
    bool complete = true;
    measure("topology_2048_parse_publish_acquire", [&](int) {
        NetworkReceiver receiver([] { return 1.0; });
        source.start(&receiver);
        const auto snapshot = receiver.buffer().acquire();
        int nodes = 0;
        int links = 0;
        for (const auto& network : snapshot->networks) {
            nodes += network->graph.nodes.size();
            links += network->graph.edges.size();
        }
        complete = complete && nodes == totalNodes && links == totalNodes - snapshot->networks.size();
    });
    return complete;
}

bool stressFixture()
{
    bool complete = true;
    measure("topology_2048_stress_fixture", [&](int) {
        const auto section = stressTree(totalNodes);
        const int links = section.graph.edges.size();
        complete = complete && section.graph.nodes.size() == totalNodes &&
                   links == totalNodes - 1 && section.linkActivity.size() == links;
    });
    return complete;
}

void heat()
{
    HeatField field;
    const auto center = [](int i) { return QPointF(10 + i % 64 * 38, 10 + i / 64 * 36); };
    const auto path = [](QPointF origin) {
        QPainterPath result(origin + QPointF(12, 0));
        result.lineTo(origin + QPointF(18, 0));
        result.lineTo(origin + QPointF(18, 10));
        result.lineTo(origin + QPointF(33, 10));
        return result;
    };
    for (int i = 0; i < totalNodes; ++i) {
        const double load = (20 + i % 81) / 100.0;
        field.setNode(i, center(i), load);
        if (i > 0)
            field.setLink(i, path(center(i)), load);
    }
    QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    QPainter painter(&image);
    const QRectF visible(0, 0, width, height);
    field.paint(painter, visible);
    const int moved = 8 * 64 + 10;
    measure("topology_2048_heat_move_rebuild_paint", [&](int i) {
        const auto position = center(moved) + QPointF(i % 2 ? 4 : 0, 0);
        field.setNode(moved, position, .6);
        field.setLink(moved, path(position), .6);
        field.paint(painter, visible);
    });
    measure("topology_2048_heat_extent_move_paint", [&](int i) {
        const auto offset = i % 2 ? QPointF(-12, -3) : QPointF();
        field.setNode(0, center(0) + offset, .6);
        field.paint(painter, visible);
    });
}

bool flow()
{
    OfficeSource source(48);
    TopologyWidget topology(source, [] { return 1.0; }, 33, 1000);
    topology.resize(width, height);
    topology.show();
    topology.start();
    auto* view = topology.findChild<QGraphicsView*>();
    for (auto* toggle : topology.findChildren<QCheckBox*>()) {
        if (toggle->text() != QStringLiteral("Flow animation"))
            toggle->setChecked(false);
    }
    QApplication::processEvents();
    // Allow the first timer tick to install the receiver's initial snapshot.
    QEventLoop warmup;
    QTimer::singleShot(100, &warmup, &QEventLoop::quit);
    warmup.exec();
    const double fitScale = view->transform().m11();
    if (fitScale < .45)
        view->scale(.45 / fitScale, .45 / fitScale);
    QApplication::processEvents();
    PaintProbe probe;
    view->viewport()->installEventFilter(&probe);
    QEventLoop loop;
    QTimer::singleShot(1200, &loop, &QEventLoop::quit);
    loop.exec();
    if (probe.frames <= 5)
        return false;
    std::printf("Flow viewport %dx%d logical pixels, scale %.3f\n",
                view->viewport()->width(), view->viewport()->height(), view->transform().m11());
    probe.area.report("topology_flow_viewport_paint_area", "px2");
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication app(argc, argv);
    std::printf("Topology Qt %s, %dx%d logical pixels, DPR %.2f\n",
                qVersion(), width, height, app.devicePixelRatio());
    const auto filter = app.arguments().value(1);
    if (filter.isEmpty() || filter == QStringLiteral("heat"))
        heat();
    if ((filter.isEmpty() || filter == QStringLiteral("flow")) && !flow())
        return 1;
    if ((filter.isEmpty() || filter == QStringLiteral("parse")) && (!parsing() || !stressFixture()))
        return 1;
    return 0;
}
