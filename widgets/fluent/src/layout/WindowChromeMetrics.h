#pragma once

#include <QSize>
#include <QtMath>

namespace vizkit { namespace fluent { namespace detail {

inline QSize scaleResizeBorder(const QSize& border, unsigned sourceDpi, unsigned targetDpi)
{
    const qreal scale = qreal(targetDpi) / sourceDpi;
    return {qMax(1, qRound(border.width() * scale)), qMax(1, qRound(border.height() * scale))};
}

}}} // namespace vizkit::fluent::detail
