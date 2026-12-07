#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QAbstractListModel>
#include <QPointer>
#include <QStandardItemModel>
#include <functional>
#include <vector>

class QListView;

namespace vizkit { namespace fluent {
class FluentPopupSurface;
class FluentAnimation;

namespace detail {

class PickerPopup final : public QAbstractListModel
{
public:
    enum class RowKind { Option, Group, Empty, Loading };
    struct Row {
        QPersistentModelIndex index;
        QString label;
        RowKind kind = RowKind::Option;
    };

    explicit PickerPopup(QWidget* owner);
    ~PickerPopup() override;
    QAbstractItemModel* source() const { return source_; }
    void setSource(QAbstractItemModel* value);
    void setItems(const QStringList& items);
    const Row& row(int offset) const { return rows_.at(offset); }
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

    QModelIndexList selected() const;
    void setSelected(const QModelIndexList& values);
    int currentRow() const;
    QString currentText() const;
    bool selected(const QModelIndex& index) const;
    bool multi() const { return multi_; }
    void setMulti(bool value);
    bool loading() const { return loading_; }
    void setLoading(bool value);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize value);
    const QString& query() const { return query_; }
    qreal busyPhase() const;
    void present(const QString& query, bool preferSelection);
    void dismiss();
    bool visible() const;
    bool moveActive(int step, bool boundary = false);
    bool activateCurrent();
    bool prefixSearch(const QString& prefix, bool advance);

    std::function<void()> selectionUpdated;
    std::function<void(QAbstractItemModel*)> sourceUpdated;
    std::function<void(bool)> visibilityUpdated;
    std::function<void(const QModelIndex&)> activated;

private:
    void refreshSource();
    void rebuild(bool preferSelection, bool retainHighlight);
    void layoutPopup();
    void activate(const QModelIndex& displayIndex);
    void syncBusy();
    bool isOption(const QModelIndex& index) const;
    QWidget* owner_;
    QPointer<FluentPopupSurface> surface_;
    QListView* list_;
    FluentAnimation* animation_;
    QStandardItemModel items_;
    QPointer<QAbstractItemModel> source_;
    QVector<Row> rows_;
    std::vector<QPersistentModelIndex> selected_;
    QString query_;
    FluentSize size_ = FluentSize::Medium;
    bool multi_ = false;
    bool loading_ = false;
};

}}} // namespace vizkit::fluent::detail
