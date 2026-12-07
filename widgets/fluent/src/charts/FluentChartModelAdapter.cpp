#include <vizkit/fluent/FluentChartModelAdapter.h>

#include <QDateTime>
#include <QVariant>
#include <cmath>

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
        connect(source_, &QObject::destroyed, this, [this] { setSeries({}); });
        connect(source_, &QAbstractItemModel::modelReset, this, &FluentChartModelAdapter::refresh);
        connect(source_, &QAbstractItemModel::layoutChanged, this, &FluentChartModelAdapter::refresh);
        connect(source_, &QAbstractItemModel::dataChanged, this, [this](const QModelIndex& first) {
            if (!first.parent().isValid())
                refresh();
        });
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

void FluentChartModelAdapter::rebuild(const QVector<FluentChartSeries>& settings)
{
    QVector<FluentChartSeries> result;
    if (source_) {
        const int columns = source_->columnCount();
        const int rows = source_->rowCount();
        for (int column = 1; column < columns; ++column) {
            auto name = source_->headerData(column, Qt::Horizontal, Qt::DisplayRole).toString();
            const auto old = settings.value(column - 1);
            result.append(FluentChartSeries{std::move(name), {}, old.colorIndex, old.visible});
            result.last().points.reserve(rows);
        }
        for (int row = 0; row < rows && !result.isEmpty(); ++row) {
            double x = 0;
            if (!readNumber(source_->data(source_->index(row, 0), role_), x, true))
                continue;
            for (int column = 1; column < columns; ++column) {
                double y = 0;
                if (readNumber(source_->data(source_->index(row, column), role_), y))
                    result[column - 1].points.append(QPointF(x, y));
            }
        }
    }
    setSeries(std::move(result));
}

}} // namespace vizkit::fluent
