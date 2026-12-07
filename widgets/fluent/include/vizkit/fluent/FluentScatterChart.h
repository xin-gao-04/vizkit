#pragma once

#include <vizkit/fluent/FluentAxis.h>
#include <vizkit/fluent/FluentChartBase.h>

namespace vizkit { namespace fluent {

class FluentScatterChart : public FluentChartBase
{
    Q_OBJECT

public:
    explicit FluentScatterChart(QWidget* parent = nullptr);
    void setXAxis(const FluentAxis& axis);
    void setYAxis(const FluentAxis& axis);
    void setMarkerSize(qreal diameter);
    qreal markerSize() const { return markerSize_; }

protected:
    void paintChart(QPainter& painter) override;

private:
    FluentAxis xAxis_;
    FluentAxis yAxis_;
    qreal markerSize_;
};

}} // namespace vizkit::fluent
