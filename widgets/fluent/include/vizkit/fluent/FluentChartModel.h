#pragma once

#include <QObject>
#include <QPointF>
#include <QString>
#include <QVector>

namespace vizkit { namespace fluent {

struct FluentChartSeries
{
    QString name;
    QVector<QPointF> points;
    int colorIndex = -1;
    bool visible = true;
    QVector<qreal> pointSizes{}; // Optional marker diameters in logical pixels.
};

// Points are stored in ascending X order. Non-finite samples are discarded.
// Time axes interpret X as UTC milliseconds since the Unix epoch.
class FluentChartModel : public QObject
{
    Q_OBJECT

public:
    explicit FluentChartModel(QObject* parent = nullptr) : QObject(parent) {}
    const QVector<FluentChartSeries>& series() const { return publishedSeries(); }
    void setSeries(QVector<FluentChartSeries> series);
    void setPoints(int index, QVector<QPointF> points);
    void setPoints(int index, QVector<QPointF> points, QVector<qreal> pointSizes);
    void setSeriesVisible(int index, bool visible);

signals:
    void dataChanged();
    void seriesChanged();
    // Inclusive series indexes for point edits. Both are -1 for a full replacement.
    void pointsChanged(int firstSeries, int lastSeries);

protected:
    virtual const QVector<FluentChartSeries>& publishedSeries() const { return series_; }
    const QVector<FluentChartSeries>& storedSeries() const { return series_; }
    QVector<FluentChartSeries>& editSeries() { return series_; }
    quint64 pointsRevision() const { return pointsRevision_; }
    void notifyPointsChanged(int firstSeries, int lastSeries, bool structureChanged = false);

private:
    friend class FluentChartBase;
    Q_SIGNAL void chartChanged(int firstSeries, int lastSeries, bool legendChanged);

    QVector<FluentChartSeries> series_;
    quint64 pointsRevision_ = 0;
};

}} // namespace vizkit::fluent
