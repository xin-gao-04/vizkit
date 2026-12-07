#pragma once

#include <vizkit/fluent/FluentChartModel.h>
#include <QPointer>
#include <QStringList>
#include <QWidget>

class QCheckBox;
class QPainter;

namespace vizkit { namespace fluent {

class ChartLegendPopup;
class FluentButton;
class FluentControl;
class FluentEmptyState;
class FluentSkeleton;

class FluentChartBase : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString subtitle READ subtitle WRITE setSubtitle NOTIFY subtitleChanged)
    Q_PROPERTY(bool loading READ isLoading WRITE setLoading NOTIFY loadingChanged)
    Q_PROPERTY(LegendPosition legendPosition READ legendPosition WRITE setLegendPosition NOTIFY legendPositionChanged)
    Q_PROPERTY(int legendMaxRows READ legendMaxRows WRITE setLegendMaxRows NOTIFY legendMaxRowsChanged)

public:
    enum class LegendPosition { Hidden, Top, Bottom };
    Q_ENUM(LegendPosition)

    explicit FluentChartBase(QWidget* parent = nullptr);
    ~FluentChartBase() override;
    FluentChartModel* model() const { return model_.data(); }
    // The caller owns an attached model. A destroyed model leaves an empty chart.
    void setModel(FluentChartModel* model);
    QString title() const { return title_; }
    QString subtitle() const { return subtitle_; }
    bool isLoading() const { return loading_; }
    LegendPosition legendPosition() const { return legendPosition_; }
    // Defaults to one row. Values less than one are treated as one.
    int legendMaxRows() const { return legendMaxRows_; }
    FluentEmptyState* emptyState() const { return empty_; }
    bool toolTipsEnabled() const { return toolTips_; }
    void setTitle(const QString& title);
    void setSubtitle(const QString& subtitle);
    void setLoading(bool loading);
    void setLegendPosition(LegendPosition position);
    void setLegendMaxRows(int rows);
    void setToolTipsEnabled(bool enabled);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void titleChanged(const QString& title);
    void subtitleChanged(const QString& subtitle);
    void loadingChanged(bool loading);
    void legendPositionChanged(LegendPosition position);
    void legendMaxRowsChanged(int rows);

protected:
    virtual const QVector<FluentChartSeries>& series() const;
    QColor seriesColor(int index) const;
    QString seriesLabel(int index) const;
    QRectF chartRect() const { return chartRect_; }
    virtual bool hasPlotData() const;
    QPointF hoverPosition() const { return hoverPosition_; }
    bool hasPlotHover() const { return hovered_ && chartRect_.contains(hoverPosition_); }
    void syncContent();
    static void paintToolTip(QPainter& painter, const QRectF& bounds, QPointF cursor, const QStringList& lines);
    QRect toolTipUpdateRect(const QRectF& bounds, QPointF cursor, const QStringList& lines);

    virtual void paintChart(QPainter& painter) = 0;
    virtual void chartDataChanged() {}
    virtual bool needsPointUpdate(int firstSeries, int lastSeries) const;
    virtual void updatePlotHover() { update(); }
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void syncLegend();
    void layoutChart();
    int layoutLegend(const QRect& area);
    void openLegendPopup();
    void paintHeading(QPainter& painter) const;
    QPointer<FluentChartModel> model_;
    FluentControl* control_;
    FluentEmptyState* empty_;
    FluentSkeleton* skeleton_;
    QVector<QCheckBox*> legend_;
    FluentButton* legendOverflow_;
    QPointer<ChartLegendPopup> legendPopup_;
    QRectF chartRect_;
    QPointF hoverPosition_;
    QString title_;
    QString subtitle_;
    LegendPosition legendPosition_ = LegendPosition::Bottom;
    int legendMaxRows_ = 1;
    bool loading_ = false;
    bool toolTips_ = true;
    bool hovered_ = false;
};

}} // namespace vizkit::fluent
