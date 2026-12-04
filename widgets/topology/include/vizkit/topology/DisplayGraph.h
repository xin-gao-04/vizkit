#pragma once
#include <QHash>
#include <QPointF>
#include <QString>
#include <QVector>

namespace vizkit { namespace topology {
enum class Status { Unknown, Online, Offline, Warning };
using Labels = QHash<QString, QString>; // optional human-readable display fields

struct Port {
    QString id;     // unique within the node
    QString label;
    Status status = Status::Unknown;
    Labels labels;
};
struct Node {
    QString id;     // stable; independent of position, display name and array index
    QString title;
    QString kind;   // display/icon key; unknown keys may use the default icon
    QString group;
    Status status = Status::Unknown;
    int loadPercent = -1; // -1 for unknown; otherwise 0-100
    bool hasPosition = false;
    QPointF position;
    QVector<Port> ports;
    Labels labels;
};
struct Endpoint {
    QString nodeId;
    QString portId; // empty means a node-level connection
};
struct Edge {
    QString id;
    Endpoint first;
    Endpoint second;
    QString title;
    Status status = Status::Unknown;
    Labels labels;
};
struct DisplayGraph {
    QVector<Node> nodes;
    QVector<Edge> edges;
};

enum class IssueCode {
    EmptyId, DuplicateId, InvalidEndpoint, InvalidLoad, InvalidPosition, InvalidStatus
};
struct Issue {
    IssueCode code;
    QString field; // e.g. edges[2].first.portId
    QString value;
};

struct AdaptResult {
    DisplayGraph graph;
    QHash<QString, int> nodeIndex;
    QVector<Issue> issues;
    bool ok() const { return issues.isEmpty(); }
};

// Validates the complete snapshot. Rejected results contain no usable graph.
AdaptResult accept(DisplayGraph graph);

// Mapper only converts types. It never receives a renderer or a live connection.
template<class Source, class Mapper>
AdaptResult adapt(const Source& source, Mapper mapper) {
    return accept(mapper(source));
}
}} // namespace vizkit::topology
