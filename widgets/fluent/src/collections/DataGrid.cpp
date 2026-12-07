#include <vizkit/fluent/FluentDataGrid.h>
#include <vizkit/fluent/FluentAnimation.h>
#include <vizkit/fluent/FluentCheckBox.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentEmptyState.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentItemRoles.h>
#include <vizkit/fluent/FluentPagingProxyModel.h>

#include "CollectionPainting.h"
#include <QDateTime>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QtMath>

namespace vizkit { namespace fluent { namespace detail {

class GridSortProxy final : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

protected:
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override
    {
        const auto first = sortValue(left);
        const auto second = sortValue(right);
        const int firstRank = rank(first);
        const int secondRank = rank(second);
        if (firstRank != secondRank)
            return firstRank < secondRank;
        if (firstRank == 1) {
            if (first.type() == QVariant::Double || second.type() == QVariant::Double) {
                const auto a = first.toDouble();
                const auto b = second.toDouble();
                if (qIsNaN(a) || qIsNaN(b))
                    return qIsNaN(a) && !qIsNaN(b);
                if (a != b)
                    return a < b;
                return first.type() == QVariant::Double && second.type() != QVariant::Double;
            }
            const bool aUnsigned = first.type() == QVariant::ULongLong || first.type() == QVariant::UInt;
            const bool bUnsigned = second.type() == QVariant::ULongLong || second.type() == QVariant::UInt;
            if (!aUnsigned && first.toLongLong() < 0)
                return bUnsigned || first.toLongLong() < second.toLongLong();
            if (!bUnsigned && second.toLongLong() < 0)
                return false;
            return first.toULongLong() < second.toULongLong();
        }
        if (firstRank == 2)
            return first.toDateTime() < second.toDateTime();
        return QString::localeAwareCompare(first.toString().toCaseFolded(), second.toString().toCaseFolded()) < 0;
    }

private:
    static int rank(const QVariant& value)
    {
        switch (value.type()) {
        case QVariant::Invalid: return 0;
        case QVariant::Int:
        case QVariant::UInt:
        case QVariant::LongLong:
        case QVariant::ULongLong:
        case QVariant::Double: return 1;
        case QVariant::DateTime: return 2;
        default: return 3;
        }
    }

    static QVariant sortValue(const QModelIndex& index)
    {
        const auto explicitValue = index.data(SortValueRole);
        if (explicitValue.isValid())
            return explicitValue;
        const auto cellValue = index.data(CellValueRole);
        return cellValue.isValid() ? cellValue : index.data();
    }
};

}}} // namespace vizkit::fluent::detail

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

using Id = FluentIcons::Id;

class SelectAllBox final : public FluentCheckBox
{
public:
    using FluentCheckBox::FluentCheckBox;

protected:
    void nextCheckState() override {}
    bool hitButton(const QPoint& point) const override { return rect().contains(point); }
};

bool selectable(const QModelIndex& index)
{
    const auto flags = index.flags();
    return (flags & Qt::ItemIsSelectable) && (flags & Qt::ItemIsEnabled);
}

class GridHeader final : public QHeaderView
{
public:
    GridHeader(Qt::Orientation orientation, FluentDataGrid* view)
        : QHeaderView(orientation, view), view_(view)
    {
        setMouseTracking(true);
        viewport()->setMouseTracking(true);
        setHighlightSections(false);
        if (orientation == Qt::Horizontal) {
            setSectionsClickable(true);
            setStretchLastSection(true);
            setSectionResizeMode(QHeaderView::Interactive);
            setDefaultSectionSize(T::minimumFieldWidth() + space(S::M));
        } else {
            setSectionResizeMode(QHeaderView::Fixed);
            setMinimumSectionSize(T::controlHeight(FluentSize::Small));
        }
    }

protected:
    QSize sectionSizeFromContents(int index) const override
    {
        auto size = QHeaderView::sectionSizeFromContents(index);
        if (orientation() == Qt::Horizontal)
            size.setHeight(T::controlHeight(view_->controlSize()));
        return size;
    }

    void paintSection(QPainter* painter, const QRect& bounds, int logical) const override
    {
        if (!bounds.isValid() || !model())
            return;
        auto& p = *painter;
        p.save();
        p.setClipRect(bounds, Qt::IntersectClip);
        const int hover = logicalIndexAt(viewport()->mapFromGlobal(QCursor::pos()));
        const bool active = underMouse() && hover == logical && isEnabled() && !view_->isLoading();
        const bool enabled = isEnabled() && !view_->isLoading();
        const auto ink = color(enabled ? C::NeutralForeground2 : C::NeutralForegroundDisabled);
        if (orientation() == Qt::Vertical) {
            const bool selected = view_->selectionModel() && view_->selectionModel()->isRowSelected(logical, view_->rootIndex());
            p.fillRect(bounds, color(selected ? C::NeutralBackground1Selected :
                                    active ? C::NeutralBackground1Hover : C::NeutralBackground1));
            const auto index = model()->index(logical, 0, view_->rootIndex());
            if (selectable(index) && !view_->isLoading())
                paintCheck(p, bounds, selected ? Qt::Checked : Qt::Unchecked, enabled, view_->controlSize());
        } else {
            p.fillRect(bounds, color(active ? C::NeutralBackground3Hover : C::NeutralBackground2));
            QRect content = bounds.adjusted(controlPadding(view_->controlSize()), 0, -space(S::M), 0);
            if (isSortIndicatorShown() && sortIndicatorSection() == logical) {
                const int side = T::iconSize(view_->controlSize());
                const auto visual = QStyle::visualRect(layoutDirection(), bounds, takeTrailing(content, side));
                FluentIcons::paint(p, Draw::centered(visual, QSizeF(qMin(side, visual.width()), side)),
                                   sortIndicatorOrder() == Qt::AscendingOrder ? Id::ArrowUp : Id::ArrowDown, ink);
                takeTrailing(content, space(S::Xs));
            }
            const auto font = controlFont(view_->controlSize(), true);
            const auto title = model()->headerData(logical, Qt::Horizontal).toString();
            p.setFont(font);
            p.setPen(ink);
            p.setLayoutDirection(layoutDirection());
            p.drawText(QStyle::visualRect(layoutDirection(), bounds, content), Qt::AlignLeading | Qt::AlignVCenter,
                       Draw::elide(QFontMetrics(font), title, content.width()));
            const int stroke = T::stroke(FluentStroke::Thin);
            const auto resize = QStyle::visualRect(layoutDirection(), bounds,
                QRect(bounds.right() + 1 - stroke, bounds.center().y() - space(S::S), stroke, 2 * space(S::S)));
            p.fillRect(resize, color(active ? C::NeutralStrokeAccessible : C::NeutralStroke1));
        }
        const int stroke = T::stroke(FluentStroke::Thin);
        p.fillRect(bounds.left(), bounds.bottom() + 1 - stroke, bounds.width(), stroke, color(C::NeutralStroke2));
        p.restore();
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (view_->isLoading())
            return;
        if (orientation() == Qt::Horizontal) {
            QHeaderView::mousePressEvent(event);
            return;
        }
        const int row = logicalIndexAt(event->pos());
        const auto index = model() ? model()->index(row, 0, view_->rootIndex()) : QModelIndex();
        const auto mode = view_->selectionMode();
        if (event->button() == Qt::LeftButton && mode != QAbstractItemView::NoSelection &&
            selectable(index) && view_->selectionModel()) {
            view_->setFocus(Qt::MouseFocusReason);
            auto* selection = view_->selectionModel();
            selection->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
            const auto command = mode == QAbstractItemView::SingleSelection && !selection->isSelected(index) ?
                QItemSelectionModel::ClearAndSelect : QItemSelectionModel::Toggle;
            selection->select(index, command | QItemSelectionModel::Rows);
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        QHeaderView::mouseMoveEvent(event);
        viewport()->update();
    }

    void leaveEvent(QEvent* event) override
    {
        QHeaderView::leaveEvent(event);
        viewport()->update();
    }

private:
    FluentDataGrid* view_;
};

} // namespace

FluentDataGrid::FluentDataGrid(QWidget* parent)
    : QTableView(parent), control_(new FluentControl(this, viewport())),
      delegate_(new CollectionDelegate(this, control_, CollectionDelegate::Kind::Grid)),
      sort_(new GridSortProxy(this)), empty_(new FluentEmptyState(viewport())),
      selectAll_(new SelectAllBox(this)), animation_(new FluentAnimation(this))
{
    prepareView(this);
    auto* horizontal = new GridHeader(Qt::Horizontal, this);
    auto* vertical = new GridHeader(Qt::Vertical, this);
    setHorizontalHeader(horizontal);
    setVerticalHeader(vertical);
    vertical->setDefaultSectionSize(T::controlHeight(size_));
    vertical->hide();
    setShowGrid(false);
    setCornerButtonEnabled(false);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    delegate_->dividers = true;
    setItemDelegate(delegate_);
    selectAll_->setObjectName(QStringLiteral("fluent-grid-select-all"));
    selectAll_->setAccessibleName(tr("Select all rows on this page"));
    selectAll_->setTristate(true);
    selectAll_->hide();
    empty_->setTitle(tr("No rows to show"));
    horizontal->setSortIndicator(-1, Qt::AscendingOrder);
    setSortingEnabled(true);
    connect(selectAll_, &FluentCheckBox::clicked, this, [this] {
        setAllRowsSelected(selectionCheckState() != Qt::Checked);
    });
    connect(animation_, &FluentAnimation::valueChanged, this, [this] { viewport()->update(); });
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, [this] {
        horizontalHeader()->viewport()->update();
        verticalHeader()->viewport()->update();
    });
    connect(&FluentTheme::instance(), &FluentTheme::reduceMotionChanged, this, &FluentDataGrid::syncAnimation);
}

void FluentDataGrid::setModel(QAbstractItemModel* model)
{
    if (model == sort_ || (QTableView::model() && model == sourceModel()))
        return;
    if (auto* paging = qobject_cast<FluentPagingProxyModel*>(model)) {
        sort_->setSourceModel(nullptr);
        QTableView::setModel(paging);
    } else {
        sort_->setSourceModel(model);
        QTableView::setModel(model ? sort_ : nullptr);
    }
    if (QTableView::model() && isSortingEnabled())
        QTableView::model()->sort(horizontalHeader()->sortIndicatorSection(), horizontalHeader()->sortIndicatorOrder());
    syncSelectAll();
    placeEmpty(this, empty_, loading_);
}

QAbstractItemModel* FluentDataGrid::sourceModel() const
{
    auto* current = QTableView::model();
    return current == sort_ ? sort_->sourceModel() : current;
}

QModelIndex FluentDataGrid::toSourceIndex(const QModelIndex& index) const
{
    if (!index.isValid() || index.model() != model())
        return {};
    return model() == sort_ ? sort_->mapToSource(index) : index;
}

QModelIndex FluentDataGrid::fromSourceIndex(const QModelIndex& index) const
{
    if (!index.isValid() || index.model() != sourceModel())
        return {};
    return model() == sort_ ? sort_->mapFromSource(index) : index;
}

void FluentDataGrid::setControlSize(FluentSize value)
{
    if (size_ == value)
        return;
    size_ = delegate_->size = value;
    verticalHeader()->setDefaultSectionSize(T::controlHeight(size_));
    selectAll_->setControlSize(size_);
    updateGeometries();
    viewport()->update();
    horizontalHeader()->viewport()->update();
    emit controlSizeChanged(value);
}

void FluentDataGrid::setSelectionColumnVisible(bool value)
{
    if (selectionColumn_ == value)
        return;
    selectionColumn_ = value;
    verticalHeader()->setVisible(value);
    selectAll_->setVisible(value);
    updateGeometries();
    syncSelectAll();
    emit selectionColumnVisibleChanged(value);
}

void FluentDataGrid::setLoading(bool value)
{
    if (loading_ == value)
        return;
    loading_ = value;
    viewport()->setAttribute(Qt::WA_TransparentForMouseEvents, value);
    syncAnimation();
    syncSelectAll();
    placeEmpty(this, empty_, loading_);
    viewport()->update();
    horizontalHeader()->viewport()->update();
    emit loadingChanged(value);
}

Qt::CheckState FluentDataGrid::selectionCheckState() const
{
    if (!model() || !selectionModel() || !selectionModel()->hasSelection())
        return Qt::Unchecked;
    bool selected = false;
    bool unselected = false;
    const int rows = model()->rowCount(rootIndex());
    for (int row = 0; row < rows; ++row) {
        if (!selectable(model()->index(row, 0, rootIndex())))
            continue;
        if (selectionModel()->isRowSelected(row, rootIndex()))
            selected = true;
        else
            unselected = true;
        if (selected && unselected)
            return Qt::PartiallyChecked;
    }
    return selected ? Qt::Checked : Qt::Unchecked;
}

void FluentDataGrid::setAllRowsSelected(bool selected)
{
    if (!model() || !selectionModel() || loading_ || selectionMode() == QAbstractItemView::NoSelection)
        return;
    if (!selected) {
        clearSelection();
        return;
    }
    const auto root = rootIndex();
    const int rows = model()->rowCount(root);
    const int lastColumn = model()->columnCount(root) - 1;
    QItemSelection selection;
    int start = -1;
    for (int row = 0; row <= rows; ++row) {
        const bool eligible = row < rows && selectable(model()->index(row, 0, root));
        if (eligible) {
            if (start < 0)
                start = row;
            if (selectionMode() == QAbstractItemView::SingleSelection) {
                selection.select(model()->index(row, 0, root), model()->index(row, lastColumn, root));
                break;
            }
        } else if (start >= 0) {
            selection.select(model()->index(start, 0, root), model()->index(row - 1, lastColumn, root));
            start = -1;
        }
    }
    selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect);
}

void FluentDataGrid::syncSelectAll()
{
    if (!selectionColumn_)
        return;
    const QSignalBlocker block(selectAll_);
    selectAll_->setEnabled(!loading_ && model() && model()->rowCount(rootIndex()) > 0 &&
                           selectionMode() != QAbstractItemView::NoSelection &&
                           selectionMode() != QAbstractItemView::SingleSelection);
    selectAll_->setCheckState(selectionCheckState());
    verticalHeader()->viewport()->update();
}

void FluentDataGrid::selectionChanged(const QItemSelection& selected, const QItemSelection& deselected)
{
    QTableView::selectionChanged(selected, deselected);
    syncSelectAll();
}

void FluentDataGrid::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Tab || event->key() == Qt::Key_Backtab || !loading_)
        QTableView::keyPressEvent(event);
}

void FluentDataGrid::paintEvent(QPaintEvent* event)
{
    placeEmpty(this, empty_, loading_);
    QTableView::paintEvent(event);
    if (loading_)
        paintLoading();
}

void FluentDataGrid::updateGeometries()
{
    if (selectionColumn_)
        verticalHeader()->setFixedWidth(T::controlHeight(size_));
    QTableView::updateGeometries();
    if (selectionColumn_) {
        const auto left = verticalHeader()->geometry();
        const auto top = horizontalHeader()->geometry();
        const auto hint = selectAll_->sizeHint();
        const auto center = QRect(left.x(), top.y(), left.width(), top.height()).center();
        selectAll_->setGeometry(QRect(center.x() - hint.width() / 2, center.y() - hint.height() / 2,
                                     hint.width(), hint.height()));
        selectAll_->raise();
        syncSelectAll();
    }
}

void FluentDataGrid::showEvent(QShowEvent* event)
{
    QTableView::showEvent(event);
    syncAnimation();
}

void FluentDataGrid::hideEvent(QHideEvent* event)
{
    animation_->stop();
    QTableView::hideEvent(event);
}

void FluentDataGrid::syncAnimation()
{
    if (isVisible() && loading_ && !FluentTheme::instance().reduceMotion()) {
        if (!animation_->isRunning())
            animation_->repeat(T::busyCycleDuration());
    } else {
        animation_->stop();
    }
    viewport()->update();
}

void FluentDataGrid::paintLoading()
{
    QPainter p(viewport());
    const auto bounds = viewport()->rect();
    p.fillRect(bounds, color(C::NeutralBackground1));
    const int rowHeight = T::controlHeight(size_);
    const int lineHeight = T::typography(FluentTextStyle::Caption2).pixels;
    const int pad = controlPadding(size_);
    const auto phase = animation_->isRunning() ? animation_->value() : 0;
    const int count = horizontalHeader()->count();
    for (int y = 0; y < bounds.height(); y += rowHeight) {
        for (int visual = 0; visual < qMax(1, count); ++visual) {
            const int column = horizontalHeader()->logicalIndex(visual);
            if (column >= 0 && isColumnHidden(column))
                continue;
            const int left = column < 0 ? 0 : columnViewportPosition(column);
            const int width = column < 0 ? bounds.width() : columnWidth(column);
            if (left + width <= 0 || left >= bounds.width())
                continue;
            const qreal fraction = (y / rowHeight + visual) % 3 == 1 ? 0.55 : 0.76;
            paintSkeleton(p, QRectF(left + pad, y + (rowHeight - lineHeight) / 2.0,
                                   qMax(0, width - 2 * pad) * fraction, lineHeight), controlRadius(), phase);
        }
        const int stroke = T::stroke(FluentStroke::Thin);
        p.fillRect(0, y + rowHeight - stroke, bounds.width(), stroke, color(C::NeutralStroke2));
    }
}

}} // namespace vizkit::fluent
