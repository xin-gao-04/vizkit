#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QMainWindow>
#include <QStringList>

class QDockWidget;

namespace vizkit { namespace fluent {

class FluentTabView;

// An embeddable dock host. Use its panel API to move, show and close managed docks.
class FluentDockManager : public QMainWindow
{
    Q_OBJECT

public:
    enum class Area { None, Left, Right, Top, Bottom, Center };
    Q_ENUM(Area)

    explicit FluentDockManager(QWidget* parent = nullptr);
    ~FluentDockManager() override;

    // Takes ownership of content on success. IDs must be unique and stable across sessions.
    // Returned docks are owned by the host. Deleting a dock unregisters its ID.
    QDockWidget* addPanel(const QString& id, const QString& title, QWidget* content, Area area);
    QDockWidget* panel(const QString& id) const;
    bool removePanel(const QString& id);
    bool closePanel(const QString& id);
    bool reopenPanel(const QString& id);
    bool setPanelVisible(const QString& id, bool visible);
    // Moving a side panel to an edge also removes it from any tab group.
    bool movePanel(const QString& id, Area area);
    bool tabify(const QString& idA, const QString& idB);
    bool floatPanel(const QString& id, bool floating);
    Area panelArea(const QString& id) const;
    QStringList panelIds() const;
    QStringList closedPanelIds() const;
    QStringList centerPanelIds() const;

    // Returns None for points outside the host.
    Area dropAreaAt(const QPoint& position) const;

    QByteArray saveLayout() const;
    bool restoreLayout(const QByteArray& layout);
    QJsonObject layoutToJson() const;
    bool restoreFromJson(const QJsonObject& layout);

signals:
    void panelClosed(const QString& id);
    void panelReopened(const QString& id);
    void layoutChanged();

protected:
    void childEvent(QChildEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    class Panel;
    class Overlay;

    void placePanel(Panel* panel, Area area, bool detachTab = false);
    void updatePanelFloating(Panel* panel, bool floating);
    void updatePanelVisibility(Panel* panel);
    void removeCenterTab(Panel* panel);
    QString centerPanelId(const QWidget* page) const;
    void reorderCenterTabs();
    bool unregisterPanel(const QString& id, Panel* panel);
    void notifyLayoutChanged();
    Panel* tabTargetAt(const QPoint& position, Panel* dragged) const;
    void moveFloatingPanel(Panel* panel, const QPoint& globalPosition, const QPoint& titleOffset);
    void cancelDrag();
    bool applyLayout(const QJsonObject& layout);

    FluentTabView* center_ = nullptr;
    Overlay* overlay_ = nullptr;
    QHash<QString, Panel*> panels_;
    QStringList ids_;
    QStringList centerOrder_;
    Panel* dragPanel_ = nullptr;
    QPoint pressPosition_;
    QPoint dragOffset_;
    QRect floatingPressGeometry_;
    bool dragging_ = false;
    bool updating_ = false;
    bool geometryChanged_ = false;
};

}} // namespace vizkit::fluent
