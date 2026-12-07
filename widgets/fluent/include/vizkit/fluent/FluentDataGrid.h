#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QTableView>

namespace vizkit { namespace fluent {
class FluentAnimation;
class FluentCheckBox;
class FluentControl;
class FluentEmptyState;
namespace detail { class CollectionDelegate; class GridSortProxy; }

class FluentDataGrid : public QTableView
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(bool selectionColumnVisible READ selectionColumnVisible WRITE setSelectionColumnVisible
               NOTIFY selectionColumnVisibleChanged)
    Q_PROPERTY(bool loading READ isLoading WRITE setLoading NOTIFY loadingChanged)

public:
    explicit FluentDataGrid(QWidget* parent = nullptr);
    void setModel(QAbstractItemModel* model) override;
    void setSelectionModel(QItemSelectionModel* selectionModel) override;
    void setRootIndex(const QModelIndex& index) override;
    QAbstractItemModel* sourceModel() const;
    QModelIndex toSourceIndex(const QModelIndex& viewIndex) const;
    QModelIndex fromSourceIndex(const QModelIndex& sourceIndex) const;
    FluentSize controlSize() const { return size_; }
    bool selectionColumnVisible() const { return selectionColumn_; }
    bool isLoading() const { return loading_; }
    Qt::CheckState selectionCheckState() const;
    FluentEmptyState* emptyState() const { return empty_; }
    void setControlSize(FluentSize value);
    void setSelectionColumnVisible(bool value);
    void setLoading(bool value);

public slots:
    void setAllRowsSelected(bool selected);

signals:
    void controlSizeChanged(FluentSize value);
    void selectionColumnVisibleChanged(bool value);
    void loadingChanged(bool value);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void updateGeometries() override;
    void selectionChanged(const QItemSelection& selected, const QItemSelection& deselected) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void invalidateSelectableRows();
    const QItemSelection& selectableRows() const;
    Qt::CheckState computeSelectionCheckState() const;
    void syncSelectAll();
    void syncAnimation();
    void paintLoading();
    FluentControl* control_;
    detail::CollectionDelegate* delegate_;
    detail::GridSortProxy* sort_;
    FluentEmptyState* empty_;
    FluentCheckBox* selectAll_;
    FluentAnimation* animation_;
    QVector<QMetaObject::Connection> modelConnections_;
    mutable QItemSelection selectableRows_;
    mutable Qt::CheckState cachedCheckState_ = Qt::Unchecked;
    mutable bool selectableRowsDirty_ = true;
    mutable bool checkStateDirty_ = true;
    FluentSize size_ = FluentSize::Medium;
    bool selectionColumn_ = false;
    bool loading_ = false;
};

}} // namespace vizkit::fluent
