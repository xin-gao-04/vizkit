#pragma once

#include <vizkit/fluent/FluentAxis.h>
#include <vizkit/fluent/FluentChartBase.h>

namespace vizkit { namespace fluent {

class FluentBarChart : public FluentChartBase
{
    Q_OBJECT

public:
    enum class Orientation { Column, Horizontal };
    Q_ENUM(Orientation)

    explicit FluentBarChart(QWidget* parent = nullptr);
    // Each point's X is a zero-based category index. The last sample wins for a repeated X.
    void setCategories(const QStringList& categories);
    QStringList categories() const { return categories_; }
    void setOrientation(Orientation orientation);
    void setStacked(bool stacked);
    void setValueLabelsVisible(bool visible);
    void setValueAxis(const FluentAxis& axis);

protected:
    bool hasPlotData() const override;
    void paintChart(QPainter& painter) override;

private:
    QStringList categories_;
    FluentAxis valueAxis_;
    Orientation orientation_ = Orientation::Column;
    bool stacked_ = false;
    bool valueLabels_ = false;
};

}} // namespace vizkit::fluent
