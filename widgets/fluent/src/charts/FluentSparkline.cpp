#include <vizkit/fluent/FluentSparkline.h>
#include <vizkit/fluent/FluentSparklineDelegate.h>

#include "../collections/CollectionPainting.h"
#include <vizkit/fluent/FluentAxis.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentDataGrid.h>
#include <vizkit/fluent/FluentItemRoles.h>
#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTheme.h>
#include <QApplication>
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <utility>

namespace vizkit { namespace fluent {
namespace {

using C = FluentColor;
using T = FluentTokens;
using S = FluentSpace;
using Draw = FluentStyleHelper;

const FluentTokens& tokens() { return FluentTheme::instance().tokens(); }
bool finite(double value) { return std::isfinite(value); }

} // namespace

FluentSparkline::FluentSparkline(QWidget* parent) : QWidget(parent)
{
    new FluentControl(this);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setAccessibleName(tr("Sparkline"));
}

void FluentSparkline::setValues(QVector<double> values)
{
    values.erase(std::remove_if(values.begin(), values.end(), [](double value) { return !finite(value); }), values.end());
    values_ = std::move(values);
    if (values_.isEmpty()) {
        setAccessibleDescription(tr("No chart data"));
    } else {
        const auto extrema = std::minmax_element(values_.cbegin(), values_.cend());
        setAccessibleDescription(tr("Latest %1, minimum %2, maximum %3")
                                 .arg(values_.last()).arg(*extrema.first).arg(*extrema.second));
    }
    update();
}

void FluentSparkline::setAppearance(Appearance appearance)
{
    appearance_ = appearance;
    update();
}

QSize FluentSparkline::sizeHint() const
{
    return QSize(T::minimumFieldWidth(), T::controlHeight(FluentSize::Large));
}

QSize FluentSparkline::minimumSizeHint() const
{
    return QSize(T::controlHeight(FluentSize::Large), T::controlHeight(FluentSize::Small));
}

void FluentSparkline::paint(QPainter& painter, const QRectF& bounds, const QVector<double>& values,
                            Appearance appearance)
{
    const qreal inset = T::space(S::Xs);
    const QRectF plot = bounds.adjusted(inset, inset, -inset, -inset);
    if (values.isEmpty() || plot.isEmpty())
        return;
    const auto extrema = std::minmax_element(values.cbegin(), values.cend());
    const bool bars = appearance.variant == Variant::Bar;
    const auto range = FluentAxis::normalized(bars ? FluentChartRange{qMin(0.0, *extrema.first), qMax(0.0, *extrema.second)}
                                                  : FluentChartRange{*extrema.first, *extrema.second});
    const qreal slotWidth = plot.width() / values.size();
    const auto map = [&](int index) {
        const qreal x = bars ? plot.left() + (index + 0.5) * slotWidth
            : values.size() == 1 ? plot.center().x() : plot.left() + plot.width() * index / (values.size() - 1);
        const qreal y = plot.bottom() - plot.height() * FluentAxis::fraction(range, values.at(index));
        return QPointF(x, y);
    };

    painter.save();
    painter.setClipRect(bounds, Qt::IntersectClip);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor ink = tokens().chartColor(appearance.colorIndex);
    if (bars) {
        const qreal baseline = plot.bottom() - plot.height() * FluentAxis::fraction(range, 0);
        const qreal width = slotWidth - qMin(slotWidth / 3, qreal(T::space(S::Xxs)));
        const int stroke = T::stroke(FluentStroke::Thin);
        for (int i = 0; i < values.size(); ++i) {
            const auto point = map(i);
            const QRectF bar(point.x() - width / 2, qMin(baseline, point.y()),
                             width, qMax(qreal(stroke), std::abs(baseline - point.y())));
            Draw::roundedRect(painter, bar, T::radius(FluentRadius::Small), ink);
        }
    } else {
        QPainterPath path(map(0));
        for (int i = 1; i < values.size(); ++i)
            path.lineTo(map(i));
        if (appearance.variant == Variant::Area && values.size() > 1) {
            auto area = path;
            area.lineTo(plot.bottomRight());
            area.lineTo(plot.bottomLeft());
            area.closeSubpath();
            auto fill = ink;
            fill.setAlphaF(T::chartFillOpacity());
            painter.fillPath(area, fill);
        }
        painter.setPen(QPen(ink, T::stroke(FluentStroke::Thick), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(path);
    }

    painter.setPen(QPen(tokens().color(C::NeutralBackground1), T::stroke(FluentStroke::Thin)));
    painter.setBrush(ink);
    const qreal radius = T::radius(FluentRadius::Small);
    if (appearance.showExtrema) {
        painter.drawEllipse(map(static_cast<int>(extrema.first - values.cbegin())), radius, radius);
        if (extrema.second != extrema.first)
            painter.drawEllipse(map(static_cast<int>(extrema.second - values.cbegin())), radius, radius);
    }
    if (appearance.showLast || (!bars && values.size() == 1)) {
        const int lastRadius = T::space(S::S) / 2;
        painter.drawEllipse(map(values.size() - 1), lastRadius, lastRadius);
    }
    painter.restore();
}

void FluentSparkline::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    paint(painter, rect(), values_, appearance_);
}

FluentSparklineDelegate::FluentSparklineDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

FluentSparklineDelegate::FluentSparklineDelegate(FluentSparkline::Appearance appearance, QObject* parent)
    : QStyledItemDelegate(parent), appearance_(appearance) {}

void FluentSparklineDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                                   const QModelIndex& index) const
{
    const auto* grid = qobject_cast<const FluentDataGrid*>(option.widget);
    const auto* gridDelegate = grid ? dynamic_cast<const detail::CollectionDelegate*>(grid->itemDelegate()) : nullptr;
    const auto samples = index.data(SparklineValuesRole).toList();
    QVector<double> values;
    values.reserve(samples.size());
    for (const auto& sample : samples) {
        bool valid = false;
        const double value = sample.toDouble(&valid);
        if (valid && finite(value))
            values.append(value);
    }
    if (gridDelegate && (values.isEmpty() || index.data(LoadingRole).toBool())) {
        gridDelegate->paint(painter, option, index);
        return;
    }
    if (values.isEmpty()) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }
    if (gridDelegate) {
        painter->save();
        painter->setClipRect(option.rect, Qt::IntersectClip);
        gridDelegate->paintBackground(*painter, option, index);
        const auto bounds = gridDelegate->contentRect(option, index, painter);
        FluentSparkline::paint(*painter, bounds, values, appearance_);
        gridDelegate->paintFocus(*painter, option);
        painter->restore();
        return;
    }
    QStyleOptionViewItem styled(option);
    initStyleOption(&styled, index);
    styled.text.clear();
    styled.palette = tokens().widgetPalette();
    if (styled.state & QStyle::State_Selected)
        styled.palette.setColor(QPalette::Highlight, tokens().color(C::NeutralBackground1Selected));
    const auto* style = styled.widget ? styled.widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &styled, painter, styled.widget);
    const auto inset = T::space(S::Sn);
    FluentSparkline::paint(*painter, styled.rect.adjusted(inset, 0, -inset, 0), values, appearance_);
}

}} // namespace vizkit::fluent
