#pragma once

#include <vizkit/fluent/FluentLineChart.h>

namespace vizkit { namespace fluent {

class FluentAreaChart : public FluentLineChart
{
    Q_OBJECT

public:
    explicit FluentAreaChart(QWidget* parent = nullptr);
    void setStacked(bool stacked);
    bool isStacked() const { return stacked_; }
    void setGradientEnabled(bool enabled);

protected:
    QVector<AreaBand> areaBands() const override;
    double markerY(int seriesIndex, QPointF point) const override;

private:
    bool stacked_ = false;
};

}} // namespace vizkit::fluent
