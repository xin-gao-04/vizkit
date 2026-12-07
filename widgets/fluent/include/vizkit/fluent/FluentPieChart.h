#pragma once

#include <vizkit/fluent/FluentChartBase.h>

namespace vizkit { namespace fluent {

// Each visible series contributes one slice equal to the sum of its positive Y values.
class FluentPieChart : public FluentChartBase
{
    Q_OBJECT

public:
    explicit FluentPieChart(QWidget* parent = nullptr);
    void setInnerRadiusRatio(qreal ratio);
    qreal innerRadiusRatio() const { return innerRadiusRatio_; }
    void setLabelsVisible(bool visible);
    void setCenterText(const QString& text);

protected:
    bool hasPlotData() const override;
    void paintChart(QPainter& painter) override;

private:
    qreal innerRadiusRatio_ = 0;
    bool labels_ = false;
    QString centerText_;
};

}} // namespace vizkit::fluent
