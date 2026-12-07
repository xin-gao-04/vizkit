#pragma once

#include <vizkit/fluent/FluentAxis.h>
#include <vizkit/fluent/FluentChartBase.h>
#include <memory>

namespace vizkit { namespace fluent {

class FluentScatterChart : public FluentChartBase
{
    Q_OBJECT

public:
    explicit FluentScatterChart(QWidget* parent = nullptr);
    ~FluentScatterChart() override;
    void setXAxis(const FluentAxis& axis);
    void setYAxis(const FluentAxis& axis);
    void setMarkerSize(qreal diameter);
    qreal markerSize() const { return markerSize_; }

protected:
    void paintChart(QPainter& painter) override;
    void chartDataChanged() override;
    void updatePlotHover() override;

private:
    struct PlotCache;
    void rebuildGeometry();
    void rebuildCanvas(qreal dpr);
    void syncHover();
    std::unique_ptr<PlotCache> cache_;
    FluentAxis xAxis_;
    FluentAxis yAxis_;
    qreal markerSize_;
};

}} // namespace vizkit::fluent
