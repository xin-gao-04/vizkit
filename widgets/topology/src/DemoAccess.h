#pragma once

#include <QHash>
#include <QRectF>
#include <QString>
#include <memory>

class QCheckBox;
class QComboBox;
class QGraphicsItem;
class QGraphicsPathItem;
class QGraphicsView;
class QLabel;
class QPushButton;
class QWidget;

namespace vizkit { namespace topology {

class TopologyWidget;
class NetworkReceiver;
struct NetworkSnapshot;

namespace detail {
struct DemoAccess {
    struct Controls {
        QWidget* surface;
        QGraphicsView* canvas;
        QComboBox* networkPicker;
        QComboBox* periodPicker;
        QCheckBox* showGlow;
        QCheckBox* showHeat;
        QCheckBox* showFlow;
        QPushButton* play;
        QLabel* counts;
        QLabel* readout;
        QLabel* selection;
    };

    struct FrameState {
        qint64 timeMs;
        quint64 ticks;
        quint64 paints;
        double renderRate;
        int intervalMs;
        int panelCount;
        bool paused;
    };

    struct NodeItemInfo {
        QGraphicsItem* item=nullptr;
        QString health;
        int loadPercent=-1;
    };

    struct CableItemInfo {
        QGraphicsPathItem* item=nullptr;
        int pairs=0;
        bool forward=false;
        bool reverse=false;
        bool offline=false;
    };

    struct PanelItems {
        QRectF bounds;
        QHash<QString,NodeItemInfo> nodes;
        QHash<QPair<QString,QString>,CableItemInfo> cables;
    };

    static std::shared_ptr<const NetworkSnapshot> renderedSnapshot(const TopologyWidget& widget);
    static Controls controls(TopologyWidget&);
    static FrameState frameState(const TopologyWidget&);
    static PanelItems panelItems(const TopologyWidget&,const QByteArray& key);
    static void fit(TopologyWidget&);
    static void setFrameTime(TopologyWidget&,qint64 timeMs);
    static NetworkReceiver& receiver(TopologyWidget&);
    static void showSnapshot(TopologyWidget&,std::shared_ptr<const NetworkSnapshot>);
};
}

}} // namespace vizkit::topology
