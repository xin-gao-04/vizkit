#pragma once
#include <vizkit/topology/NetworkSnapshot.h>
#include <cstdio>

namespace vizkit { namespace topology {
// One generated tree for UI stress. Above 128 nodes build the generic
// graph directly so the wire caps remain unchanged.
inline vizkit::topology::Network stressTree(int count) {
    using namespace vizkit::topology;
    const auto fixtureNode=[](int i) {
        RawNode a;
        a.id=i+1;
        std::snprintf(a.deviceName,sizeof a.deviceName,"Desk %d",i+1);
        a.leaveTime=i%4==1?1.f:0.f;
        return a;
    };
    Network section;
    if(count<=MaxNodes) {
        auto data=std::make_unique<RawNetworkPacket>();
        std::strcpy(data->name,"Office Scale Test");
        std::strcpy(data->type,"tree");
        data->nodeCount=count;
        for(int i=0;i<count;++i) data->nodes[i]=fixtureNode(i);
        for(int i=1;i<count;++i)
            data->links[data->linkCount++]={{(i-1)/3,-1},{i,-1}};
        section=parseNetwork(*data,1,1);
    } else {
        section.networkName="Office Scale Test";
        section.layoutType=section.declaredType=section.inferredType=NetworkTopologyType::Tree;
        for(int i=0;i<count;++i) {
            Node node;
            node.id=QStringLiteral("id:%1").arg(i+1);
            node.title=QString::fromLatin1(fixtureNode(i).deviceName);
            node.kind="workstation";
            node.loadPercent=70;
            section.graph.nodes.append(node);
            if(i==0) continue;
            Edge edge;
            edge.first.nodeId=section.graph.nodes.at((i-1)/3).id;
            edge.second.nodeId=node.id;
            edge.id=edge.first.nodeId+'>'+node.id;
            section.graph.edges.append(edge);
            LinkActivity activity;
            activity.multiplicity=1;
            activity.loadPercent=70;
            activity.online=true;
            section.linkActivity.append(activity);
        }
    }
    // Exercise the reusable renderer's four status marks at every scale.
    const Status states[]={Status::Online,Status::Offline,Status::Warning,Status::Unknown};
    for(int i=0;i<count;++i) section.graph.nodes[i].status=states[i%4];
    return section;
}
}} // namespace vizkit::topology
