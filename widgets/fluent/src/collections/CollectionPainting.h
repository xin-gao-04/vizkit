#pragma once

#include "../controls/ControlPainting.h"
#include <QPersistentModelIndex>
#include <QStyledItemDelegate>

class QAbstractItemView;

namespace vizkit { namespace fluent {
class FluentControl;
class FluentEmptyState;
class FluentSparklineDelegate;
class FluentToolTip;

namespace detail {

void prepareView(QAbstractItemView* view);
void placeEmpty(QAbstractItemView* view, FluentEmptyState* empty, bool suppressed = false);
QRect takeLeading(QRect& area, int width);
QRect takeTrailing(QRect& area, int width);
void paintCheck(QPainter& painter, const QRect& bounds, Qt::CheckState state, bool enabled, FluentSize size);
void paintSkeleton(QPainter& painter, const QRectF& bounds, qreal radius, qreal phase);
void paintLeading(QPainter& painter, const QRect& bounds, const QModelIndex& index,
                  const QColor& ink, bool enabled, const QString& fallback = QString());

class CollectionDelegate final : public QStyledItemDelegate
{
public:
    enum class Kind { List, Tree, Grid };
    CollectionDelegate(QAbstractItemView* view, FluentControl* state, Kind kind);
    void paint(QPainter* painter, const QStyleOptionViewItem& options, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& options, const QModelIndex& index) const override;
    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& options,
                     const QModelIndex& index) override;
    bool helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& options,
                   const QModelIndex& index) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

    QColor rowFill(const QStyleOptionViewItem& options, const QModelIndex& index) const;
    FluentSize size = FluentSize::Medium;
    bool dividers = false;
    bool checkBoxes = true;
    bool* paintedLoading = nullptr;
    qreal busyPhase = 0;

private:
    friend class ::vizkit::fluent::FluentSparklineDelegate;
    void updateInteractionRows(const QModelIndex& previous, const QModelIndex& current);
    void paintBackground(QPainter& painter, const QStyleOptionViewItem& options, const QModelIndex& index) const;
    void paintFocus(QPainter& painter, const QStyleOptionViewItem& options) const;
    bool hasCheck(const QModelIndex& index) const;
    QRect contentRect(const QStyleOptionViewItem& options, const QModelIndex& index,
                      QPainter* painter = nullptr) const;
    QAbstractItemView* view_;
    FluentControl* state_;
    Kind kind_;
    FluentToolTip* tip_;
    QPersistentModelIndex hover_;
    QPersistentModelIndex pressed_;
};

}}} // namespace vizkit::fluent::detail
