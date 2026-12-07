#pragma once
#include <vizkit/topology/Effects.h>
#include <QRegion>
#include <memory>

namespace vizkit { namespace topology {
struct Halo {
    QPointF center;
    qreal iconRadius = 16.;
    int percent = -1;
};
struct Flow {
    QPainterPath path;
    qint64 phaseMs = 0;
    bool reverse = false;
};
enum LayerPart { Halos = 1, Flows = 2, All = Halos | Flows };

// One background field per view. Scores are supplied in [0, 1].
class HeatField final {
public:
    HeatField();
    ~HeatField();
    HeatField(const HeatField&) = delete;
    HeatField& operator=(const HeatField&) = delete;

    void setNode(quint64 id, const QPointF& center, qreal heat);
    void setLink(quint64 id, const QPainterPath& path, qreal heat);
    void removeNode(quint64 id);
    void removeLink(quint64 id);
    void clear();
    void paint(QPainter& painter, const QRectF& visible) const;

private:
    struct State;
    std::unique_ptr<State> data_;
};

// One instance per view. Mutate only on the thread that paints this view.
// IDs are chosen by the host; no business data or item ownership.
class EffectLayer final {
public:
    explicit EffectLayer(const EffectStyle& style = {});
    ~EffectLayer();
    EffectLayer(const EffectLayer&) = delete;
    EffectLayer& operator=(const EffectLayer&) = delete;

    void setHalo(quint64 id, const Halo& halo);
    void setFlow(quint64 id, const Flow& flow);
    void removeHalo(quint64 id);
    void removeFlow(quint64 id);
    void clear();
    void paint(QPainter& painter, const QRectF& visible, qint64 playheadMs,
               unsigned parts = All) const;
    // Logical viewport pixels that can be touched by animated flows.
    QRegion flowUpdateRegion(const QTransform& sceneToViewport, const QRect& viewport) const;

private:
    struct State;
    std::unique_ptr<State> data_;
};
}} // namespace vizkit::topology
