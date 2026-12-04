#include <vizkit/topology/DisplayGraph.h>
#include <QSet>
#include <cmath>
#include <utility>

namespace vizkit { namespace topology {
namespace {
QString field(const char* kind, int i, const char* suffix) {
    return QStringLiteral("%1[%2].%3").arg(QString::fromLatin1(kind)).arg(i).arg(QString::fromLatin1(suffix));
}
bool valid(Status s) {
    switch(s) {
        case Status::Unknown: case Status::Online: case Status::Offline: case Status::Warning: return true;
        default: return false;
    }
}
}

AdaptResult accept(DisplayGraph graph) {
    AdaptResult result;
    result.nodeIndex.reserve(graph.nodes.size());
    QHash<QString, QSet<QString>> portsByNode;
    QSet<QString> edgeIds;
    edgeIds.reserve(graph.edges.size());
    auto add=[&](IssueCode code, const QString& key, const QString& value) {
        result.issues.push_back({code,key,value});
    };
    for(int i=0;i<graph.nodes.size();++i) {
        const auto& node=graph.nodes.at(i);
        if(node.id.trimmed().isEmpty()) add(IssueCode::EmptyId,field("nodes",i,"id"),node.id);
        else if(result.nodeIndex.contains(node.id)) add(IssueCode::DuplicateId,field("nodes",i,"id"),node.id);
        else result.nodeIndex.insert(node.id,i);
        if(node.loadPercent<-1||node.loadPercent>100)
            add(IssueCode::InvalidLoad,field("nodes",i,"loadPercent"),QString::number(node.loadPercent));
        if(!valid(node.status)) add(IssueCode::InvalidStatus,field("nodes",i,"status"),QString::number(int(node.status)));
        if(node.hasPosition&&(!std::isfinite(node.position.x())||!std::isfinite(node.position.y())))
            add(IssueCode::InvalidPosition,field("nodes",i,"position"),QString());
        if(!node.ports.isEmpty()) {
            QSet<QString> portIds;
            portIds.reserve(node.ports.size());
            for(int j=0;j<node.ports.size();++j) {
                const auto& port=node.ports.at(j);
                const auto key=QStringLiteral("nodes[%1].ports[%2]").arg(i).arg(j);
                if(port.id.trimmed().isEmpty()) add(IssueCode::EmptyId,key+".id",port.id);
                else if(portIds.contains(port.id)) add(IssueCode::DuplicateId,key+".id",port.id);
                else portIds.insert(port.id);
                if(!valid(port.status)) add(IssueCode::InvalidStatus,key+".status",QString::number(int(port.status)));
            }
            if(!portsByNode.contains(node.id)) portsByNode.insert(node.id,std::move(portIds));
        }
    }
    for(int i=0;i<graph.edges.size();++i) {
        const auto& edge=graph.edges.at(i);
        if(edge.id.trimmed().isEmpty()) add(IssueCode::EmptyId,field("edges",i,"id"),edge.id);
        else if(edgeIds.contains(edge.id)) add(IssueCode::DuplicateId,field("edges",i,"id"),edge.id);
        else edgeIds.insert(edge.id);
        if(!valid(edge.status)) add(IssueCode::InvalidStatus,field("edges",i,"status"),QString::number(int(edge.status)));
        auto check=[&](const Endpoint& endpoint,const QString& name){
            const auto key=QStringLiteral("edges[%1].%2").arg(i).arg(name);
            if(!result.nodeIndex.contains(endpoint.nodeId)) {
                add(IssueCode::InvalidEndpoint,key+".nodeId",endpoint.nodeId);
            } else if(!endpoint.portId.isEmpty()) {
                const auto ids=portsByNode.constFind(endpoint.nodeId);
                if(ids==portsByNode.cend()||!ids->contains(endpoint.portId))
                    add(IssueCode::InvalidEndpoint,key+".portId",endpoint.portId);
            }
        };
        check(edge.first,"first"); check(edge.second,"second");
    }
    if(result.ok()) result.graph=std::move(graph);
    else result.nodeIndex.clear();
    return result;
}
}} // namespace vizkit::topology
