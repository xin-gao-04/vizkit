#pragma once

#include <vizkit/fluent/FluentChartModel.h>
#include <QAbstractItemModel>
#include <QPointer>

namespace vizkit { namespace fluent {

// Reads root rows. Column zero supplies X and the other columns each supply a Y series.
class FluentChartModelAdapter : public FluentChartModel
{
    Q_OBJECT

public:
    explicit FluentChartModelAdapter(QObject* parent = nullptr);
    QAbstractItemModel* sourceModel() const { return source_.data(); }
    void setSourceModel(QAbstractItemModel* source);
    int dataRole() const { return role_; }
    void setDataRole(int role);

private:
    void refresh();
    void rebuild(const QVector<FluentChartSeries>& columnSettings);
    QPointer<QAbstractItemModel> source_;
    int role_ = Qt::DisplayRole;
};

}} // namespace vizkit::fluent
