#pragma once

#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTheme.h>

#include <QFontMetrics>
#include <QPen>
#include <QStyle>
#include <QWidget>

namespace vizkit { namespace fluent { namespace detail {

using C = FluentColor;
using S = FluentSpace;
using T = FluentTokens;
using Draw = FluentStyleHelper;

inline const T& tokens() { return FluentTheme::instance().tokens(); }
inline QColor color(C value) { return tokens().color(value); }
inline int space(S value) { return T::space(value); }

inline int controlPadding(FluentSize size)
{
    switch (size) {
    case FluentSize::Small: return space(S::Sn);
    case FluentSize::Medium: return space(S::M);
    case FluentSize::Large: return space(S::L);
    }
    return space(S::M);
}

inline int controlRadius() { return T::radius(FluentRadius::Medium); }

inline QFont controlFont(FluentSize size, bool strong = false)
{
    if (size == FluentSize::Small && !strong)
        return T::font(FluentTextStyle::Caption1);
    if (size == FluentSize::Large)
        return T::font(strong ? FluentTextStyle::Subtitle2 : FluentTextStyle::Body2);
    auto font = T::font(strong ? FluentTextStyle::Body1Strong : FluentTextStyle::Body1);
    if (size == FluentSize::Small)
        font.setPixelSize(T::typography(FluentTextStyle::Caption1).pixels);
    return font;
}

inline QColor foreground(const QWidget* widget, C normal = C::NeutralForeground1)
{
    return color(widget->isEnabled() ? normal : C::NeutralForegroundDisabled);
}

inline QRect logicalRect(const QWidget* widget, const QRect& bounds)
{
    return QStyle::visualRect(widget->layoutDirection(), widget->rect(), bounds);
}

inline QString buttonCaption(QString value)
{
    value.replace(QStringLiteral("&&"), QString(QChar(0x1f)));
    value.remove(QLatin1Char('&'));
    value.replace(QChar(0x1f), QLatin1Char('&'));
    return value;
}

inline void busyArc(QPainter& p, const QRectF& bounds, const QColor& ink, int thickness, qreal phase)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(ink, thickness, Qt::SolidLine, Qt::RoundCap));
    const qreal inset = thickness / 2.0;
    p.drawArc(bounds.adjusted(inset, inset, -inset, -inset),
              qRound((90 - 360 * phase) * 16), -105 * 16);
    p.restore();
}

}}} // namespace vizkit::fluent::detail
