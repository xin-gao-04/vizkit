#include <vizkit/fluent/FluentChartModelAdapter.h>

#include <QDateTime>
#include <QVariant>
#include <algorithm>
#include <cmath>
#include <limits>

namespace vizkit { namespace fluent {
namespace {

bool readNumber(const QVariant& cell, double& value, bool allowDate = false)
{
    if (allowDate && (cell.type() == QVariant::DateTime || cell.type() == QVariant::Date)) {
        const auto date = cell.type() == QVariant::Date
            ? QDateTime(cell.toDate(), QTime(0, 0), Qt::UTC) : cell.toDateTime();
        if (!date.isValid())
            return false;
        value = static_cast<double>(date.toMSecsSinceEpoch());
        return true;
    }
    bool ok = false;
    value = cell.toDouble(&ok);
    return ok && std::isfinite(value);
}

double readX(const QAbstractItemModel& source, int row, int role)
{
    double value;
    return readNumber(source.data(source.index(row, 0), role), value, true)
        ? value : std::numeric_limits<double>::quiet_NaN();
}

struct SourcePoint {
    QPointF point;
    int row;
};

bool pointOrder(const SourcePoint& a, const SourcePoint& b)
{
    return a.point.x() < b.point.x() || (a.point.x() == b.point.x() && a.row < b.row);
}

int pointPosition(const QVector<QPointF>& points, const QVector<int>& rows, const SourcePoint& key)
{
    int left = 0;
    int right = points.size();
    while (left < right) {
        const int middle = left + (right - left) / 2;
        if (pointOrder({points.at(middle), rows.at(middle)}, key))
            left = middle + 1;
        else
            right = middle;
    }
    return left;
}

void updatePoint(QVector<QPointF>& points, QVector<int>& rows, double previousX, const SourcePoint& change)
{
    const bool valid = std::isfinite(change.point.x()) && std::isfinite(change.point.y());
    if (std::isfinite(previousX)) {
        const int old = pointPosition(points, rows, {{previousX, 0}, change.row});
        if (old < rows.size() && rows.at(old) == change.row) {
            if (valid && change.point.x() == previousX) {
                points[old] = change.point;
                return;
            }
            points.removeAt(old);
            rows.removeAt(old);
        }
    }
    if (valid) {
        const int position = pointPosition(points, rows, change);
        points.insert(position, change.point);
        rows.insert(position, change.row);
    }
}

void replaceRows(QVector<QPointF>& points, QVector<int>& rows, int first, int last,
                 QVector<SourcePoint>& changed)
{
    std::sort(changed.begin(), changed.end(), pointOrder);
    QVector<QPointF> nextPoints;
    QVector<int> nextRows;
    nextPoints.reserve(points.size() + changed.size());
    nextRows.reserve(nextPoints.capacity());
    const auto append = [&](const SourcePoint& value) {
        nextPoints.append(value.point);
        nextRows.append(value.row);
    };
    auto pending = changed.cbegin();
    for (int i = 0; i < rows.size(); ++i) {
        const int row = rows.at(i);
        if (row >= first && row <= last)
            continue;
        const SourcePoint unmodified{points.at(i), row};
        while (pending != changed.cend() && pointOrder(*pending, unmodified))
            append(*pending++);
        append(unmodified);
    }
    while (pending != changed.cend())
        append(*pending++);
    points.swap(nextPoints);
    rows.swap(nextRows);
}

} // namespace

FluentChartModelAdapter::FluentChartModelAdapter(QObject* parent) : FluentChartModel(parent) {}

void FluentChartModelAdapter::setSourceModel(QAbstractItemModel* source)
{
    if (source_ == source)
        return;
    if (source_)
        disconnect(source_, nullptr, this, nullptr);
    source_ = source;
    if (source_) {
        connect(source_, &QObject::destroyed, this, [this] { rebuild({}); });
        connect(source_, &QAbstractItemModel::modelReset, this, &FluentChartModelAdapter::refresh);
        connect(source_, &QAbstractItemModel::layoutChanged, this, &FluentChartModelAdapter::refresh);
        connect(source_, &QAbstractItemModel::dataChanged, this, &FluentChartModelAdapter::updateCells);
        connect(source_, &QAbstractItemModel::headerDataChanged, this, [this](Qt::Orientation orientation) {
            if (orientation == Qt::Horizontal)
                refresh();
        });
        const auto rowsChanged = [this](const QModelIndex& parent) {
            if (!parent.isValid())
                refresh();
        };
        connect(source_, &QAbstractItemModel::rowsInserted, this, rowsChanged);
        connect(source_, &QAbstractItemModel::rowsRemoved, this, rowsChanged);
        connect(source_, &QAbstractItemModel::rowsMoved, this,
                [this](const QModelIndex& from, int, int, const QModelIndex& to) {
            if (!from.isValid() || !to.isValid())
                refresh();
        });
        connect(source_, &QAbstractItemModel::columnsInserted, this, [this](const QModelIndex& parent, int first, int last) {
            if (parent.isValid())
                return;
            auto settings = series();
            settings.prepend(FluentChartSeries{});
            settings.insert(first, last - first + 1, FluentChartSeries{});
            rebuild(settings.mid(1));
        });
        connect(source_, &QAbstractItemModel::columnsRemoved, this, [this](const QModelIndex& parent, int first, int last) {
            if (parent.isValid())
                return;
            auto settings = series();
            settings.prepend(FluentChartSeries{});
            settings.remove(first, last - first + 1);
            rebuild(settings.mid(1));
        });
        connect(source_, &QAbstractItemModel::columnsMoved, this,
                [this](const QModelIndex& from, int first, int last, const QModelIndex& to, int destination) {
            if (from.isValid() && to.isValid())
                return;
            const int count = last - first + 1;
            auto settings = series();
            settings.prepend(FluentChartSeries{});
            QVector<FluentChartSeries> moved(count);
            if (!from.isValid()) {
                moved = settings.mid(first, count);
                settings.remove(first, count);
                if (!to.isValid() && destination > last)
                    destination -= count;
            }
            if (!to.isValid()) {
                for (const auto& settingsForColumn : moved)
                    settings.insert(destination++, settingsForColumn);
            }
            rebuild(settings.mid(1));
        });
    }
    rebuild({});
}

void FluentChartModelAdapter::setDataRole(int role)
{
    if (role_ == role)
        return;
    role_ = role;
    refresh();
}

void FluentChartModelAdapter::refresh()
{
    rebuild(series());
}

void FluentChartModelAdapter::updateCells(const QModelIndex& first, const QModelIndex& last,
                                          const QVector<int>& roles)
{
    if (!source_ || !first.isValid() || !last.isValid() || first.parent().isValid() ||
        (!roles.isEmpty() && !roles.contains(role_)))
        return;
    if (mappedRevision_ != pointsRevision()) {
        refresh();
        return;
    }
    const bool changesX = first.column() == 0;
    const int firstColumn = qMax(1, first.column());
    const int lastColumn = changesX ? series().size() : last.column();
    const int rowCount = last.row() - first.row() + 1;
    QVector<double> xValues;
    if (changesX) {
        xValues.reserve(rowCount);
        for (int row = first.row(); row <= last.row(); ++row)
            xValues.append(readX(*source_, row, role_));
    }
    const auto readPoint = [&](int row, int column) {
        const double x = changesX ? xValues.at(row - first.row()) : xByRow_.at(row);
        double y;
        const bool valid = std::isfinite(x) && readNumber(source_->data(source_->index(row, column), role_), y);
        return SourcePoint{{x, valid ? y : std::numeric_limits<double>::quiet_NaN()}, row};
    };

    for (int column = firstColumn; column <= lastColumn; ++column) {
        auto& points = editSeries()[column - 1].points;
        auto& rows = sourceRows_[column - 1];
        if (rowCount == 1) {
            updatePoint(points, rows, xByRow_.at(first.row()), readPoint(first.row(), column));
        } else {
            QVector<SourcePoint> changed;
            changed.reserve(rowCount);
            for (int row = first.row(); row <= last.row(); ++row) {
                const auto value = readPoint(row, column);
                if (std::isfinite(value.point.y()))
                    changed.append(value);
            }
            replaceRows(points, rows, first.row(), last.row(), changed);
        }
    }
    if (changesX)
        std::copy(xValues.cbegin(), xValues.cend(), xByRow_.begin() + first.row());
    if (firstColumn <= lastColumn) {
        mappedRevision_ = pointsRevision() + 1;
        notifyPointsChanged(firstColumn - 1, lastColumn - 1);
    }
}

void FluentChartModelAdapter::rebuild(const QVector<FluentChartSeries>& settings)
{
    QVector<FluentChartSeries> result;
    xByRow_.clear();
    sourceRows_.clear();
    if (source_) {
        const int columns = source_->columnCount();
        const int rows = source_->rowCount();
        sourceRows_.resize(qMax(0, columns - 1));
        for (int column = 1; column < columns; ++column) {
            auto name = source_->headerData(column, Qt::Horizontal, Qt::DisplayRole).toString();
            const auto old = settings.value(column - 1);
            result.append(FluentChartSeries{std::move(name), {}, old.colorIndex, old.visible});
            result.last().points.reserve(rows);
            sourceRows_[column - 1].reserve(rows);
        }
        QVector<int> orderedRows;
        orderedRows.reserve(rows);
        xByRow_.reserve(rows);
        for (int row = 0; row < rows; ++row) {
            const double x = columns > 0 ? readX(*source_, row, role_) : std::numeric_limits<double>::quiet_NaN();
            xByRow_.append(x);
            if (std::isfinite(x))
                orderedRows.append(row);
        }
        const auto ascending = [this](int a, int b) { return xByRow_.at(a) < xByRow_.at(b); };
        if (!std::is_sorted(orderedRows.cbegin(), orderedRows.cend(), ascending))
            std::stable_sort(orderedRows.begin(), orderedRows.end(), ascending);
        for (const int row : qAsConst(orderedRows)) {
            const double x = xByRow_.at(row);
            for (int column = 1; column < columns; ++column) {
                double y = 0;
                if (readNumber(source_->data(source_->index(row, column), role_), y)) {
                    result[column - 1].points.append(QPointF(x, y));
                    sourceRows_[column - 1].append(row);
                }
            }
        }
    }
    mappedRevision_ = pointsRevision() + 1;
    setSeries(std::move(result));
}

}} // namespace vizkit::fluent
