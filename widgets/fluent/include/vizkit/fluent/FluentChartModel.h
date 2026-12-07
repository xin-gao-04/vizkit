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
    const QVector<FluentChartSeries>& series() const { return series_; }
    void setSeries(QVector<FluentChartSeries> series);
    void setPoints(int index, QVector<QPointF> points);
    void setPoints(int index, QVector<QPointF> points, QVector<qreal> pointSizes);
    void setSeriesVisible(int index, bool visible);

signals:
    void dataChanged();
    void seriesChanged();

private:
    QVector<FluentChartSeries> series_;
};

}} // namespace vizkit::fluent
