#include <vizkit/topology/DisplayGraph.h>
#include <cstdio>
#include <limits>

using namespace vizkit::topology;
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"FAIL: %s\n",#x); return 1; } } while(false)

struct OfficeDevice { QString code, label; int percent; };
int main() {
    const QVector<OfficeDevice> input={{"printer-a","Lobby printer",12},{"desk-b","Reception PC",-1}};
    const auto snapshot=adapt(input,[](const QVector<OfficeDevice>& office){
        DisplayGraph graph;
        for(const auto& record : office) {
            Node node;
            node.id=record.code;
            node.title=record.label;
            node.loadPercent=record.percent;
            node.ports.push_back({"ethernet","Ethernet",Status::Online,{}});
            node.labels.insert("room","Reception");
            graph.nodes.push_back(node);
        }
        Edge edge;
        edge.id="office-cable";
        edge.first={"printer-a","ethernet"};
        edge.second={"desk-b","ethernet"};
        graph.edges.push_back(edge);
        return graph;
    });
    CHECK(snapshot.ok() && snapshot.nodeIndex.value("desk-b",-1)==1);
    CHECK(snapshot.graph.nodes.at(0).labels.value("room")=="Reception");
    CHECK(snapshot.graph.edges.at(0).second.portId=="ethernet");
    CHECK(accept({}).ok());
    auto bad=snapshot.graph;
    bad.nodes[0].loadPercent=101;
    bad.nodes[0].hasPosition=true;
    bad.nodes[0].position.setX(std::numeric_limits<double>::infinity());
    bad.nodes[0].ports.push_back(bad.nodes[0].ports.first());
    bad.nodes.push_back(bad.nodes.at(1));
    bad.edges[0].first.portId="missing";
    bad.edges[0].second.nodeId="missing";
    bad.edges.push_back(bad.edges.first());
    const auto rejected=accept(bad);
    CHECK(!rejected.ok() && rejected.issues.size()==9);
    CHECK(rejected.graph.nodes.isEmpty() && rejected.nodeIndex.isEmpty());
    std::puts("PASS: mapping, metadata preservation, all-or-nothing validation, duplicate IDs and invalid endpoints");
}
