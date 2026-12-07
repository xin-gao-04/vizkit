#include <vizkit/fluent/FluentPagination.h>
#include <vizkit/fluent/FluentPagingProxyModel.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>

#include "../controls/ControlPainting.h"
#include <QApplication>
#include <QHBoxLayout>

namespace vizkit { namespace fluent {
using namespace detail;

FluentPagingProxyModel::FluentPagingProxyModel(QObject* parent) : QSortFilterProxyModel(parent) {}

int FluentPagingProxyModel::totalRows() const
{
    return sourceModel() ? sourceModel()->rowCount() : 0;
}

int FluentPagingProxyModel::pageCount() const
{
    const int rows = totalRows();
    return rows / pageSize_ + (rows % pageSize_ != 0);
}

void FluentPagingProxyModel::setPage(int value)
{
    value = qBound(1, value, qMax(1, pageCount()));
    if (value == page_)
        return;
    page_ = value;
    invalidateFilter();
    emit pageChanged(page_);
}

void FluentPagingProxyModel::setPageSize(int value)
{
    value = qMax(1, value);
    if (value == pageSize_)
        return;
    const auto first = static_cast<qint64>(page_ - 1) * pageSize_;
    pageSize_ = value;
    const int previous = page_;
    page_ = qMin(static_cast<int>(first / value + 1), qMax(1, pageCount()));
    syncCounts();
    if (page_ != previous)
        emit pageChanged(page_);
    emit pageSizeChanged(value);
}

void FluentPagingProxyModel::setSourceModel(QAbstractItemModel* value)
{
    if (sourceModel() == value)
        return;
    if (sourceModel())
        disconnect(sourceModel(), nullptr, this, nullptr);
    QSortFilterProxyModel::setSourceModel(value);
    if (value) {
        connect(value, &QAbstractItemModel::rowsInserted, this, &FluentPagingProxyModel::syncCounts);
        connect(value, &QAbstractItemModel::rowsRemoved, this, &FluentPagingProxyModel::syncCounts);
        connect(value, &QAbstractItemModel::rowsMoved, this, &FluentPagingProxyModel::syncCounts);
        connect(value, &QAbstractItemModel::modelReset, this, &FluentPagingProxyModel::syncCounts);
        connect(value, &QAbstractItemModel::layoutChanged, this, &FluentPagingProxyModel::syncCounts);
        connect(value, &QObject::destroyed, this, &FluentPagingProxyModel::syncCounts);
    }
    syncCounts();
}

void FluentPagingProxyModel::sort(int column, Qt::SortOrder order)
{
    if (sourceModel() && column >= 0)
        sourceModel()->sort(column, order);
}

bool FluentPagingProxyModel::filterAcceptsRow(int row, const QModelIndex& parent) const
{
    if (parent.isValid())
        return true;
    const auto offset = static_cast<qint64>(page_ - 1) * pageSize_;
    return row >= offset && row < offset + pageSize_;
}

void FluentPagingProxyModel::syncCounts()
{
    const int newTotal = totalRows();
    const int newCount = pageCount();
    const int previous = page_;
    const bool totalChanged = lastTotal_ != newTotal;
    const bool countChanged = lastCount_ != newCount;
    lastTotal_ = newTotal;
    lastCount_ = newCount;
    page_ = qMin(page_, qMax(1, newCount));
    invalidateFilter();
    if (totalChanged)
        emit totalRowsChanged(newTotal);
    if (countChanged)
        emit pageCountChanged(newCount);
    if (previous != page_)
        emit pageChanged(page_);
}

FluentPagination::FluentPagination(QWidget* parent)
    : QWidget(parent), pages_(new QHBoxLayout), previous_(new FluentButton(this)), next_(new FluentButton(this))
{
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    setAccessibleName(tr("Pages"));
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(space(S::Xs));
    pages_->setSpacing(space(S::Xs));
    row->addWidget(previous_);
    row->addLayout(pages_);
    row->addWidget(next_);
    row->addStretch();
    previous_->setAccessibleName(tr("Previous page"));
    next_->setAccessibleName(tr("Next page"));
    previous_->setAppearance(FluentButton::Appearance::Subtle);
    next_->setAppearance(FluentButton::Appearance::Subtle);
    previous_->setIconName(FluentIcons::name(FluentIcons::Id::ChevronLeft));
    next_->setIconName(FluentIcons::name(FluentIcons::Id::ChevronRight));
    connect(previous_, &FluentButton::clicked, this, [this] { setPage(page_ - 1); });
    connect(next_, &FluentButton::clicked, this, [this] { setPage(page_ + 1); });
    rebuild();
}

void FluentPagination::setPage(int page)
{
    page = qBound(1, page, qMax(1, count_));
    if (page_ == page)
        return;
    page_ = page;
    rebuild();
    emit pageChanged(page_);
}

void FluentPagination::setPageCount(int count)
{
    count = qMax(0, count);
    if (count_ == count)
        return;
    count_ = count;
    const int previous = page_;
    page_ = qMin(page_, qMax(1, count_));
    rebuild();
    emit pageCountChanged(count_);
    if (previous != page_)
        emit pageChanged(page_);
}

void FluentPagination::setControlSize(FluentSize value)
{
    if (size_ == value)
        return;
    size_ = value;
    rebuild();
    emit controlSizeChanged(value);
}

void FluentPagination::rebuild()
{
    bool restoreNumberFocus = false;
    while (auto* item = pages_->takeAt(0)) {
        auto* widget = item->widget();
        restoreNumberFocus |= widget->hasFocus();
        widget->hide();
        widget->deleteLater();
        delete item;
    }
    if ((page_ == 1 && previous_->hasFocus()) || (page_ == count_ && next_->hasFocus()))
        restoreNumberFocus = true;
    previous_->setControlSize(size_);
    next_->setControlSize(size_);
    previous_->setEnabled(page_ > 1);
    next_->setEnabled(page_ < count_);
    if (count_ == 0)
        return;
    const int first = qMin(qMax(1, page_ - 2), qMax(1, count_ - 4));
    const int last = first + qMin(4, count_ - first);
    QVector<int> visible;
    if (first > 1) {
        visible.append(1);
        if (first > 2)
            visible.append(0);
    }
    for (int page = first;; ++page) {
        visible.append(page);
        if (page == last)
            break;
    }
    if (last < count_) {
        if (last < count_ - 1)
            visible.append(0);
        visible.append(count_);
    }
    QWidget* predecessor = previous_;
    for (int page : visible) {
        if (page == 0) {
            auto* gap = new FluentLabel(QString(QChar(0x2026)), this);
            gap->setTone(FluentLabel::Tone::Muted);
            gap->setAlignment(Qt::AlignCenter);
            gap->setMinimumWidth(space(S::L));
            pages_->addWidget(gap);
            continue;
        }
        auto* button = new FluentButton(QString::number(page), this);
        button->setObjectName(QStringLiteral("fluent-page-%1").arg(page));
        button->setAccessibleName(page == page_ ? tr("Page %1, current").arg(page) : tr("Page %1").arg(page));
        button->setControlSize(size_);
        button->setAppearance(page == page_ ? FluentButton::Appearance::Primary : FluentButton::Appearance::Subtle);
        button->setMinimumWidth(T::controlHeight(size_));
        pages_->addWidget(button);
        setTabOrder(predecessor, button);
        predecessor = button;
        connect(button, &FluentButton::clicked, this, [this, page] { setPage(page); });
        if (restoreNumberFocus && page == page_)
            button->setFocus(Qt::TabFocusReason);
    }
    setTabOrder(predecessor, next_);
}

}} // namespace vizkit::fluent
