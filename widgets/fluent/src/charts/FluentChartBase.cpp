#include <vizkit/fluent/FluentChartBase.h>

#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentCheckBox.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentEmptyState.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentPopupSurface.h>
#include <vizkit/fluent/FluentScrollArea.h>
#include <vizkit/fluent/FluentSkeleton.h>
#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTextInput.h>
#include <vizkit/fluent/FluentTheme.h>
#include <QCheckBox>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QStringList>
#include <QVBoxLayout>
#include <algorithm>

namespace vizkit { namespace fluent {
namespace {

using C = FluentColor;
using T = FluentTokens;
using S = FluentSpace;
using Text = FluentTextStyle;
using Draw = FluentStyleHelper;

const FluentTokens& tokens() { return FluentTheme::instance().tokens(); }
int space(S size) { return T::space(size); }
int lineHeight(Text style) { return T::typography(style).lineHeight; }

class ChartFocusControl final : public FluentControl
{
public:
    using FluentControl::FluentControl;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave)
            return false; // The chart handles plot hover and its repaint region.
        return FluentControl::eventFilter(watched, event);
    }
};

QRectF toolTipBox(const QRectF& bounds, QPointF cursor, const QStringList& lines, const QFontMetrics& metrics)
{
    const int horizontal = space(S::Sn);
    const int vertical = space(S::S);
    const int row = lineHeight(Text::Caption1);
    const int count = qMin(lines.size(), qMax(0, static_cast<int>((bounds.height() - 2 * vertical) / row)));
    if (count == 0 || bounds.width() <= 2 * horizontal)
        return {};
    int labelWidth = 0;
    for (int i = 0; i < count; ++i)
        labelWidth = qMax(labelWidth, metrics.horizontalAdvance(lines.at(i)));
    const qreal wide = qMin(bounds.width(), qreal(labelWidth + 2 * horizontal));
    const qreal tall = count * row + 2 * vertical;
    const int gap = space(S::M);
    const qreal x = cursor.x() + gap + wide <= bounds.right() ? cursor.x() + gap : cursor.x() - gap - wide;
    return {qBound(bounds.left(), x, bounds.right() - wide),
            qBound(bounds.top(), cursor.y() + gap, bounds.bottom() - tall), wide, tall};
}

class LegendButton final : public QCheckBox
{
public:
    explicit LegendButton(QWidget* parent) : QCheckBox(parent), control_(new FluentControl(this))
    {
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setMouseTracking(true);
        setFont(T::font(Text::Caption1));
    }

    void setColorIndex(int index) { index_ = index; }
    void updateToolTip() { setToolTip(width() < sizeHint().width() ? text() : QString()); }
    int minimumElidedWidth() const
    {
        return textInset() + fontMetrics().horizontalAdvance(QChar(0x2026)) + space(S::Sn);
    }

    QSize sizeHint() const override
    {
        return QSize(fontMetrics().horizontalAdvance(text()) + textInset() + space(S::Sn), heightHint());
    }

    static int heightHint() { return T::controlHeight(FluentSize::Small); }

protected:
    bool hitButton(const QPoint& pos) const override { return rect().contains(pos); }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        const auto& palette = tokens();
        const int corner = T::radius(FluentRadius::Medium);
        if (control_->hovered() || isDown())
            Draw::roundedRect(painter, rect(), corner, palette.color(isDown() ? C::SubtleBackgroundPressed
                                                                            : C::SubtleBackgroundHover));
        const int side = space(S::Mn);
        const QRectF swatch(space(S::Sn), (height() - side) / 2.0, side, side);
        const auto ink = palette.chartColor(index_);
        Draw::roundedRect(painter, swatch, T::radius(FluentRadius::Small), isChecked() ? ink : QColor(), ink);
        auto labelFont = font();
        labelFont.setStrikeOut(!isChecked());
        painter.setFont(labelFont);
        painter.setPen(palette.color(C::ChartAxisForeground));
        const QRectF label(textInset(), 0, width() - textInset() - space(S::Sn), height());
        painter.drawText(label, Qt::AlignLeft | Qt::AlignVCenter,
                         Draw::elide(painter.fontMetrics(), text(), label.width()));
        if (control_->focusVisible())
            Draw::focusRing(painter, rect(), corner, palette);
    }

private:
    static int textInset() { return space(S::Sn) + space(S::Mn) + space(S::Xs); }
    FluentControl* control_;
    int index_ = 0;
};

class LegendPopupCheckBox final : public FluentCheckBox
{
public:
    explicit LegendPopupCheckBox(QWidget* parent) : FluentCheckBox(parent)
    {
        setControlSize(FluentSize::Small);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFixedHeight(T::controlHeight(controlSize()));
    }

    void setLabel(const QString& label)
    {
        if (accessibleName() == label)
            return;
        setAccessibleName(label);
        updateLabel();
    }

    bool hasHeightForWidth() const override { return false; }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        FluentCheckBox::resizeEvent(event);
        updateLabel();
    }

private:
    void updateLabel()
    {
        const auto label = accessibleName();
        const int inset = T::indicatorSize(controlSize()) + 2 * space(S::Xs) + space(S::Sn);
        auto display = Draw::elide(fontMetrics(), label, width() - inset);
        setToolTip(display == label ? QString() : label);
        setText(display.replace(QLatin1Char('&'), QStringLiteral("&&")));
    }
};

} // namespace

class ChartLegendPopup final : public FluentPopupSurface
{
public:
    explicit ChartLegendPopup(FluentChartBase* chart)
        : FluentPopupSurface(chart), chart_(chart), search_(new FluentTextInput(this)),
          scroll_(new FluentScrollArea(this)), list_(new QWidget), rows_(new QVBoxLayout(list_))
    {
        setObjectName(QStringLiteral("fluent-chart-legend-popup"));
        setAccessibleName(tr("Chart legend"));
        search_->setPlaceholderText(tr("Search series"));
        search_->setAccessibleName(search_->placeholderText());
        search_->setClearButtonEnabled(true);
        scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll_->setFixedWidth(3 * T::minimumFieldWidth());
        scroll_->setWidget(list_);
        scroll_->viewport()->setAutoFillBackground(false);
        list_->setAutoFillBackground(false);
        rows_->setContentsMargins(0, 0, 0, 0);
        rows_->setSpacing(space(S::Xxs));
        rows_->addStretch();

        auto* layout = new QVBoxLayout(this);
        const int margin = space(S::S);
        layout->setContentsMargins(margin, margin, margin, margin);
        layout->setSpacing(margin);
        layout->addWidget(search_);
        layout->addWidget(scroll_);
        connect(search_, &QLineEdit::textChanged, this, &ChartLegendPopup::filterRows);
        connect(this, &FluentPopupSurface::dismissed, this, &QObject::deleteLater);
    }

    void sync(const QVector<QCheckBox*>& legend)
    {
        while (items_.size() > legend.size())
            delete items_.takeLast();
        for (int i = 0; i < legend.size(); ++i) {
            if (i == items_.size()) {
                auto* item = new LegendPopupCheckBox(list_);
                rows_->insertWidget(i, item);
                items_.append(item);
                connect(item, &QCheckBox::clicked, this, [this, i](bool checked) {
                    if (auto* model = chart_->model())
                        model->setSeriesVisible(i, checked);
                });
            }
            items_.at(i)->setLabel(legend.at(i)->text());
            items_.at(i)->setChecked(legend.at(i)->isChecked());
        }
        search_->setVisible(items_.size() > 8);
        if (search_->isHidden())
            search_->clear();
        const int visibleRows = qMin(8, items_.size());
        scroll_->setFixedHeight(visibleRows * T::controlHeight(FluentSize::Small) +
                               qMax(0, visibleRows - 1) * rows_->spacing());
        filterRows();
    }

    void open(QWidget* anchor)
    {
        openBelow(anchor);
        activateWindow();
        QWidget* first = search_->isVisible() ? static_cast<QWidget*>(search_) : items_.first();
        first->setFocus(Qt::PopupFocusReason);
    }

private:
    void filterRows()
    {
        const auto query = search_->text().trimmed();
        for (auto* item : items_)
            item->setVisible(item->accessibleName().contains(query, Qt::CaseInsensitive));
    }

    FluentChartBase* chart_;
    FluentTextInput* search_;
    FluentScrollArea* scroll_;
    QWidget* list_;
    QVBoxLayout* rows_;
    QVector<LegendPopupCheckBox*> items_;
};

FluentChartBase::FluentChartBase(QWidget* parent)
    : QWidget(parent), control_(new ChartFocusControl(this)), empty_(new FluentEmptyState(this)),
      skeleton_(new FluentSkeleton(this)), legendOverflow_(new FluentButton(this))
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMouseTracking(true);
    setAccessibleName(tr("Chart"));
    empty_->setTitle(tr("No chart data"));
    empty_->setIconName(FluentIcons::name(FluentIcons::Id::Chart));
    skeleton_->hide();
    legendOverflow_->setObjectName(QStringLiteral("fluent-chart-legend-overflow"));
    legendOverflow_->setControlSize(FluentSize::Small);
    legendOverflow_->setAppearance(FluentButton::Appearance::Outline);
    legendOverflow_->setFocusPolicy(Qt::StrongFocus);
    legendOverflow_->setAutoDefault(true);
    connect(legendOverflow_, &FluentButton::clicked, this, &FluentChartBase::openLegendPopup);
    layoutChart();
}

FluentChartBase::~FluentChartBase()
{
    if (model_)
        disconnect(model_, nullptr, this, nullptr);
}

QSize FluentChartBase::sizeHint() const
{
    return QSize(4 * T::minimumFieldWidth(), 6 * T::controlHeight(FluentSize::Large));
}

QSize FluentChartBase::minimumSizeHint() const
{
    return QSize(2 * T::minimumFieldWidth(), 4 * T::controlHeight(FluentSize::Large));
}

const QVector<FluentChartSeries>& FluentChartBase::series() const
{
    static const QVector<FluentChartSeries> empty;
    return model_ ? model_->series() : empty;
}

QColor FluentChartBase::seriesColor(int index) const
{
    const int overrideIndex = series().at(index).colorIndex;
    return tokens().chartColor(overrideIndex < 0 ? index : overrideIndex);
}

QString FluentChartBase::seriesLabel(int index) const
{
    const auto& name = series().at(index).name;
    return name.isEmpty() ? tr("Series %1").arg(index + 1) : name;
}

bool FluentChartBase::hasPlotData() const
{
    return std::any_of(series().cbegin(), series().cend(), [](const FluentChartSeries& item) {
        return item.visible && !item.points.isEmpty();
    });
}

void FluentChartBase::setModel(FluentChartModel* model)
{
    if (model_ == model)
        return;
    if (model_)
        disconnect(model_, nullptr, this, nullptr);
    model_ = model;
    if (model_) {
        connect(model_, &FluentChartModel::seriesChanged, this, &FluentChartBase::syncLegend);
        connect(model_, &FluentChartModel::pointsChanged, this, [this](int first, int last) {
            if (first < 0 || needsPointUpdate(first, last))
                syncContent();
        });
        connect(model_, &QObject::destroyed, this, &FluentChartBase::syncLegend);
    }
    syncLegend();
}

bool FluentChartBase::needsPointUpdate(int firstSeries, int lastSeries) const
{
    for (int i = firstSeries; i <= lastSeries && i < series().size(); ++i) {
        if (series().at(i).visible)
            return true;
    }
    return false;
}

void FluentChartBase::setTitle(const QString& title)
{
    if (title_ == title)
        return;
    if (accessibleName() == tr("Chart") || accessibleName() == title_)
        setAccessibleName(title.isEmpty() ? tr("Chart") : title);
    title_ = title;
    layoutChart();
    emit titleChanged(title_);
}

void FluentChartBase::setSubtitle(const QString& subtitle)
{
    if (subtitle_ == subtitle)
        return;
    subtitle_ = subtitle;
    layoutChart();
    emit subtitleChanged(subtitle_);
}

void FluentChartBase::setLoading(bool loading)
{
    if (loading_ == loading)
        return;
    loading_ = loading;
    layoutChart();
    emit loadingChanged(loading_);
}

void FluentChartBase::setLegendPosition(LegendPosition position)
{
    if (legendPosition_ == position)
        return;
    legendPosition_ = position;
    layoutChart();
    emit legendPositionChanged(legendPosition_);
}

void FluentChartBase::setLegendMaxRows(int rows)
{
    rows = qMax(1, rows);
    if (legendMaxRows_ == rows)
        return;
    legendMaxRows_ = rows;
    layoutChart();
    emit legendMaxRowsChanged(legendMaxRows_);
}

void FluentChartBase::setToolTipsEnabled(bool enabled)
{
    toolTips_ = enabled;
    update();
}

void FluentChartBase::syncLegend()
{
    while (legend_.size() > series().size())
        delete legend_.takeLast();
    for (int i = 0; i < series().size(); ++i) {
        if (i == legend_.size()) {
            auto* item = new LegendButton(this);
            legend_.append(item);
            connect(item, &QCheckBox::clicked, this, [this, i](bool checked) {
                if (model_)
                    model_->setSeriesVisible(i, checked);
            });
        }
        auto* item = static_cast<LegendButton*>(legend_.at(i));
        const auto label = seriesLabel(i);
        item->setText(label);
        item->setAccessibleName(label);
        item->setColorIndex(series().at(i).colorIndex < 0 ? i : series().at(i).colorIndex);
        item->setChecked(series().at(i).visible);
    }
    if (!legend_.isEmpty())
        setTabOrder(legend_.last(), legendOverflow_);
    layoutChart();
    if (legendPopup_ && legendPopup_->isVisible())
        legendPopup_->sync(legend_);
    syncContent();
}

void FluentChartBase::openLegendPopup()
{
    if (!legendOverflow_->isVisible() || (legendPopup_ && legendPopup_->isVisible()))
        return;
    legendPopup_ = new ChartLegendPopup(this);
    legendPopup_->sync(legend_);
    legendPopup_->open(legendOverflow_);
}

void FluentChartBase::syncContent()
{
    empty_->setVisible(!loading_ && !hasPlotData() && !chartRect_.isEmpty());
    chartDataChanged();
    update();
}

void FluentChartBase::layoutChart()
{
    const int inset = space(S::M);
    const int gap = space(S::Xs);
    const int available = qMax(0, width() - 2 * inset);
    int top = inset;
    int bottom = height() - inset;
    if (!title_.isEmpty())
        top += lineHeight(Text::Subtitle2) + gap;
    if (!subtitle_.isEmpty())
        top += lineHeight(Text::Caption1) + gap;

    const int legendHeight = layoutLegend(QRect(inset, top, available, qMax(0, bottom - top)));
    if (legendPosition_ == LegendPosition::Top)
        top += legendHeight;
    else
        bottom -= legendHeight;

    chartRect_ = QRectF(inset, top, available, qMax(0, bottom - top));
    empty_->setGeometry(chartRect_.toRect());
    skeleton_->setGeometry(chartRect_.toRect().adjusted(gap, gap, -gap, -gap));
    skeleton_->setVisible(loading_ && !chartRect_.isEmpty());
    empty_->setVisible(!loading_ && !hasPlotData() && !chartRect_.isEmpty());
    update();
}

int FluentChartBase::layoutLegend(const QRect& area)
{
    const int gap = space(S::Xs);
    const int row = LegendButton::heightHint();
    const int rowStep = row + gap;
    const int available = area.width();
    const bool showLegend = legendPosition_ != LegendPosition::Hidden && !loading_ && available > 0;
    const int rows = showLegend ? qMin(legendMaxRows_, area.height() / rowStep) : 0;
    QVector<QRect> items;
    QRect overflow;
    int x = 0;
    int y = 0;
    if (rows > 0) {
        for (auto* item : legend_) {
            const int width = qMin(available, item->sizeHint().width());
            if (x > 0 && x + width > available) {
                if (y == (rows - 1) * rowStep)
                    break;
                x = 0;
                y += rowStep;
            }
            items.append(QRect(x, y, width, row));
            x += width + gap;
        }
        if (items.size() < legend_.size()) {
            for (;;) {
                const int hidden = legend_.size() - items.size();
                legendOverflow_->setText(QStringLiteral("+%1").arg(hidden));
                const int chipWidth = qMin(available, legendOverflow_->sizeHint().width());
                const int itemSpace = available - chipWidth - gap;
                if (x + chipWidth <= available) {
                    overflow = QRect(x, y, chipWidth, row);
                    break;
                }
                auto& last = items.last();
                // An oversized first label can still share the row with the overflow button.
                auto* button = static_cast<LegendButton*>(legend_.at(items.size() - 1));
                if (last.x() == 0 && itemSpace >= button->minimumElidedWidth()) {
                    last.setWidth(itemSpace);
                    overflow = QRect(itemSpace + gap, y, chipWidth, row);
                    break;
                }
                x = last.x() == 0 ? 0 : last.x() - gap;
                items.removeLast();
            }
            legendOverflow_->setAccessibleName(tr("Show all chart series (%1 in overflow)")
                                               .arg(legend_.size() - items.size()));
        }
    }

    const int height = items.isEmpty() && overflow.isEmpty() ? 0 : y + rowStep;
    const int legendTop = legendPosition_ == LegendPosition::Bottom
                        ? area.y() + area.height() - height + gap : area.y();
    for (int i = 0; i < legend_.size(); ++i) {
        auto* item = static_cast<LegendButton*>(legend_.at(i));
        if (i < items.size()) {
            item->setGeometry(items.at(i).translated(area.x(), legendTop));
            item->updateToolTip();
        }
        item->setVisible(i < items.size());
    }
    if (!overflow.isEmpty())
        legendOverflow_->setGeometry(overflow.translated(area.x(), legendTop));
    legendOverflow_->setVisible(!overflow.isEmpty());
    return height;
}
void FluentChartBase::paintHeading(QPainter& painter) const
{
    int y = space(S::M);
    const auto line = [this, &painter, &y](const QString& text, Text type, C ink) {
        if (text.isEmpty())
            return;
        painter.setFont(T::font(type));
        painter.setPen(tokens().color(ink));
        const QRectF bounds(chartRect_.left(), y, chartRect_.width(), lineHeight(type));
        painter.drawText(bounds, Qt::AlignLeft | Qt::AlignVCenter,
                         Draw::elide(painter.fontMetrics(), text, bounds.width()));
        y += lineHeight(type) + space(S::Xs);
    };
    line(title_, Text::Subtitle2, C::NeutralForeground1);
    line(subtitle_, Text::Caption1, C::ChartAxisForeground);
}

QRect FluentChartBase::toolTipUpdateRect(const QRectF& bounds, QPointF cursor, const QStringList& lines)
{
    const QRectF box = toolTipBox(bounds, cursor, lines, QFontMetrics(T::font(Text::Caption1), this));
    if (box.isEmpty())
        return {};
    const int blur = T::elevation(FluentElevation::Level16);
    const int spread = blur / 2 + 2;
    return box.adjusted(-spread, -spread, spread, spread + blur / 4).toAlignedRect();
}

void FluentChartBase::paintToolTip(QPainter& painter, const QRectF& bounds, QPointF cursor, const QStringList& lines)
{
    if (lines.isEmpty() || bounds.isEmpty())
        return;
    painter.save();
    painter.setFont(T::font(Text::Caption1));
    const auto metrics = painter.fontMetrics();
    const QRectF box = toolTipBox(bounds, cursor, lines, metrics);
    if (box.isEmpty()) {
        painter.restore();
        return;
    }
    const int horizontal = space(S::Sn);
    const int vertical = space(S::S);
    const int row = lineHeight(Text::Caption1);
    const int count = qRound((box.height() - 2 * vertical) / row);
    const auto& palette = tokens();
    const int corner = T::radius(FluentRadius::XLarge);
    Draw::shadow(painter, box, corner, FluentElevation::Level16, palette);
    Draw::roundedRect(painter, box, corner, palette.color(C::ChartTooltipBackground), palette.color(C::NeutralStroke2));
    painter.setPen(palette.color(C::NeutralForeground1));
    for (int i = 0; i < count; ++i) {
        const QRectF label(box.left() + horizontal, box.top() + vertical + i * row, box.width() - 2 * horizontal, row);
        painter.drawText(label, Qt::AlignVCenter | Qt::AlignLeft,
                         Draw::elide(metrics, lines.at(i), label.width()));
    }
    painter.restore();
}

void FluentChartBase::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const int radius = T::radius(FluentRadius::Large);
    Draw::roundedRect(painter, rect(), radius, tokens().color(C::NeutralBackground1), tokens().color(C::NeutralStroke2));
    paintHeading(painter);
    if (!loading_ && hasPlotData() && !chartRect_.isEmpty())
        paintChart(painter);
    if (control_->focusVisible())
        Draw::focusRing(painter, rect(), radius, tokens());
}

void FluentChartBase::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    layoutChart();
}

void FluentChartBase::mouseMoveEvent(QMouseEvent* event)
{
    hoverPosition_ = event->localPos();
    hovered_ = true;
    updatePlotHover();
    QWidget::mouseMoveEvent(event);
}

void FluentChartBase::leaveEvent(QEvent* event)
{
    hovered_ = false;
    updatePlotHover();
    QWidget::leaveEvent(event);
}

void FluentChartBase::hideEvent(QHideEvent* event)
{
    hovered_ = false;
    QWidget::hideEvent(event);
}

}} // namespace vizkit::fluent
