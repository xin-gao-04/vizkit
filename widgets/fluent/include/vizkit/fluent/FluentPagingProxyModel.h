#pragma once

#include <QSortFilterProxyModel>

namespace vizkit { namespace fluent {

// Applies a contiguous window to the root rows of a flat model.
class FluentPagingProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(int page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(int pageSize READ pageSize WRITE setPageSize NOTIFY pageSizeChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY pageCountChanged)
    Q_PROPERTY(int totalRows READ totalRows NOTIFY totalRowsChanged)

public:
    explicit FluentPagingProxyModel(QObject* parent = nullptr);
    int page() const { return page_; }
    int pageSize() const { return pageSize_; }
    int pageCount() const;
    int totalRows() const;
    void setPage(int value);
    void setPageSize(int value);
    void setSourceModel(QAbstractItemModel* model) override;
    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;

signals:
    void pageChanged(int value);
    void pageSizeChanged(int value);
    void pageCountChanged(int value);
    void totalRowsChanged(int value);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    void syncCounts();
    int page_ = 1;
    int pageSize_ = 25;
    int lastCount_ = 0;
    int lastTotal_ = 0;
};

}} // namespace vizkit::fluent
