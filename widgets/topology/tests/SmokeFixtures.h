#pragma once
#include <vizkit/topology/NetworkSnapshot.h>
#include <array>
#include <cstdio>
#include <utility>

namespace vizkit { namespace topology {

// Build one fictional tree through the wire parser. Include the parent in
// each packet that refers to it, then join the parsed sections by stable ID.
inline Network stressTree(int count) {
    auto packet=std::make_unique<RawNetworkPacket>();
    std::array<int,MaxLinks> loads;
    std::strcpy(packet->name,"Office Scale Test");
    std::strcpy(packet->type,"tree");
    Network section;
    QHash<QString,int> mergedNodes;
    mergedNodes.reserve(qMax(0,count));
    int child=1;
    do {
        packet->nodeCount=packet->linkCount=0;
        QHash<int,int> localNodes;
        const auto addNode=[&](int row) {
            const auto existing=localNodes.constFind(row);
            if(existing!=localNodes.cend()) return *existing;
            const int index=packet->nodeCount++;
            auto& node=packet->nodes[index];
            node=RawNode{};
            node.id=row+1;
            node.kindCode=static_cast<int>(DeviceKind::Workstation);
            std::snprintf(node.deviceName,sizeof node.deviceName,"Desk %d",row+1);
            node.leaveTime=row%4==1?1.f:0.f;
            localNodes.insert(row,index);
            return index;
        };
        if(child==1&&count>0) addNode(0);
        for(;child<count;++child) {
            const int parent=(child-1)/3;
            const int required=localNodes.contains(parent)?1:2;
            if(packet->nodeCount+required>MaxNodes) break;
            const int from=addNode(parent);
            const int to=addNode(child);
            loads[packet->linkCount]=20+child%76;
            packet->links[packet->linkCount++]={{from,-1},{to,-1}};
        }

        auto parsed=parseNetwork(*packet,1,1,{loads.data(),packet->linkCount});
        if(section.graph.nodes.isEmpty()) {
            section=std::move(parsed);
            section.graph.nodes.reserve(qMax(0,count));
            section.graph.edges.reserve(qMax(1,count)-1);
            section.linkActivity.reserve(qMax(1,count)-1);
            for(int row=0;row<section.graph.nodes.size();++row)
                mergedNodes.insert(section.graph.nodes.at(row).id,row);
        } else {
            for(auto& node:parsed.graph.nodes) {
                const auto existing=mergedNodes.constFind(node.id);
                if(existing==mergedNodes.cend()) {
                    mergedNodes.insert(node.id,section.graph.nodes.size());
                    section.graph.nodes.append(std::move(node));
                } else {
                    auto& merged=section.graph.nodes[*existing];
                    merged.loadPercent=qMax(merged.loadPercent,node.loadPercent);
                }
            }
            section.graph.edges+=parsed.graph.edges;
            section.linkActivity+=parsed.linkActivity;
        }
    } while(child<count);

    const NetworkShape shape(section.graph);
    section.inferredType=shape.infer();
    section.typeMismatch=section.declaredType!=section.inferredType;
    section.hubId=shape.root({});
    // Exercise the renderer's four status marks at every scale.
    const Status states[]={Status::Online,Status::Offline,Status::Warning,Status::Unknown};
    for(int i=0;i<section.graph.nodes.size();++i) section.graph.nodes[i].status=states[i%4];
    return section;
}
}} // namespace vizkit::topology
