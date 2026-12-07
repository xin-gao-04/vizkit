#include <vizkit/fluent/FluentIcons.h>

#include <QMap>
#include <QPainterPath>
#include <initializer_list>
#include <utility>

namespace vizkit { namespace fluent {
namespace {

const char* const builtinNames[] = {
    "chevrondown",
    "chevronup",
    "chevronleft",
    "chevronright",
    "check",
    "close",
    "search",
    "calendar",
    "clock",
    "eye",
    "eyeoff",
    "info",
    "warning",
    "error",
    "success",
    "folder",
    "file",
    "arrowleft",
    "arrowright",
    "arrowup",
    "arrowdown",
    "more",
    "add",
    "remove",
    "home",
    "settings",
    "star",
    "user",
    "link",
    "grid",
    "text",
    "palette",
    "sun",
    "moon",
    "monitor",
    "navigationpane",
    "chart",
};
static_assert(sizeof(builtinNames) / sizeof(builtinNames[0]) ==
              static_cast<unsigned>(FluentIcons::Id::Chart) + 1, "Icon names must match their IDs.");

QMap<QString, FluentIcons::Painter>& providers()
{
    static QMap<QString, FluentIcons::Painter> icons;
    return icons;
}

QString key(const QString& name) { return name.trimmed().toLower(); }

void lines(QPainterPath& path, std::initializer_list<QPointF> points)
{
    path.moveTo(*points.begin());
    for (auto point = points.begin() + 1; point != points.end(); ++point)
        path.lineTo(*point);
}

void dot(QPainterPath& path, qreal x, qreal y)
{
    path.addEllipse(QPointF(x, y), 0.3, 0.3);
}

QPainterPath iconPath(FluentIcons::Id icon)
{
    using Id = FluentIcons::Id;
    QPainterPath path;
    switch (icon) {
    case Id::ChevronDown:
        lines(path, {{5, 8}, {10, 13}, {15, 8}});
        break;
    case Id::ChevronUp:
        lines(path, {{5, 12}, {10, 7}, {15, 12}});
        break;
    case Id::ChevronLeft:
        lines(path, {{12, 5}, {7, 10}, {12, 15}});
        break;
    case Id::ChevronRight:
        lines(path, {{8, 5}, {13, 10}, {8, 15}});
        break;
    case Id::Check:
        lines(path, {{4, 10}, {8, 14}, {16, 6}});
        break;
    case Id::Close:
        lines(path, {{5, 5}, {15, 15}});
        lines(path, {{5, 15}, {15, 5}});
        break;
    case Id::Search:
        path.addEllipse(QRectF(3, 3, 10, 10));
        lines(path, {{11.5, 11.5}, {17, 17}});
        break;
    case Id::Calendar:
        path.addRoundedRect(QRectF(3, 5, 14, 12), 2, 2);
        lines(path, {{3, 9}, {17, 9}});
        lines(path, {{7, 3}, {7, 7}});
        lines(path, {{13, 3}, {13, 7}});
        break;
    case Id::Clock:
        path.addEllipse(QRectF(3, 3, 14, 14));
        lines(path, {{10, 6}, {10, 10}, {13, 12}});
        break;
    case Id::Eye:
        path.moveTo(2, 10);
        path.cubicTo(6, 3, 14, 3, 18, 10);
        path.cubicTo(14, 17, 6, 17, 2, 10);
        path.addEllipse(QRectF(8, 8, 4, 4));
        break;
    case Id::EyeOff:
        lines(path, {{3, 3}, {17, 17}});
        path.moveTo(7, 6);
        path.cubicTo(11, 4, 15, 6, 18, 10);
        path.quadTo(17, 12, 15, 13);
        path.moveTo(12, 14);
        path.quadTo(6, 16, 2, 10);
        path.lineTo(4, 8);
        break;
    case Id::Info:
        path.addEllipse(QRectF(3, 3, 14, 14));
        lines(path, {{10, 9}, {10, 14}});
        dot(path, 10, 6.5);
        break;
    case Id::Warning:
        lines(path, {{10, 3}, {18, 16.5}, {2, 16.5}, {10, 3}});
        lines(path, {{10, 8}, {10, 11.5}});
        dot(path, 10, 14);
        break;
    case Id::Error:
        path.addEllipse(QRectF(3, 3, 14, 14));
        lines(path, {{7.5, 7.5}, {12.5, 12.5}});
        lines(path, {{7.5, 12.5}, {12.5, 7.5}});
        break;
    case Id::Success:
        path.addEllipse(QRectF(3, 3, 14, 14));
        lines(path, {{6.5, 10}, {9, 12.5}, {13.5, 8}});
        break;
    case Id::Folder:
        path.moveTo(2.5, 14.5);
        path.lineTo(2.5, 6);
        path.quadTo(2.5, 4, 4.5, 4);
        path.lineTo(8, 4);
        path.lineTo(10, 6);
        path.lineTo(15.5, 6);
        path.quadTo(17.5, 6, 17.5, 8);
        path.lineTo(17.5, 14.5);
        path.quadTo(17.5, 16, 16, 16);
        path.lineTo(4, 16);
        path.quadTo(2.5, 16, 2.5, 14.5);
        break;
    case Id::File:
        lines(path, {{5, 3}, {11, 3}, {15, 7}, {15, 17}, {5, 17}, {5, 3}});
        lines(path, {{11, 3}, {11, 7}, {15, 7}});
        break;
    case Id::ArrowLeft:
        lines(path, {{10, 5}, {5, 10}, {10, 15}});
        lines(path, {{5, 10}, {16, 10}});
        break;
    case Id::ArrowRight:
        lines(path, {{10, 5}, {15, 10}, {10, 15}});
        lines(path, {{4, 10}, {15, 10}});
        break;
    case Id::ArrowUp:
        lines(path, {{5, 10}, {10, 5}, {15, 10}});
        lines(path, {{10, 5}, {10, 16}});
        break;
    case Id::ArrowDown:
        lines(path, {{5, 10}, {10, 15}, {15, 10}});
        lines(path, {{10, 4}, {10, 15}});
        break;
    case Id::More:
        dot(path, 5, 10);
        dot(path, 10, 10);
        dot(path, 15, 10);
        break;
    case Id::Add:
        lines(path, {{4, 10}, {16, 10}});
        lines(path, {{10, 4}, {10, 16}});
        break;
    case Id::Remove:
        lines(path, {{4, 10}, {16, 10}});
        break;
    case Id::Home:
        lines(path, {{2.5, 9}, {10, 3}, {17.5, 9}});
        lines(path, {{4.5, 8}, {4.5, 17}, {8, 17}, {8, 12}, {12, 12}, {12, 17}, {15.5, 17}, {15.5, 8}});
        break;
    case Id::Settings:
        path.addEllipse(QRectF(7.5, 7.5, 5, 5));
        lines(path, {{8, 3}, {12, 3}, {13, 5.5}, {16, 6}, {17.5, 9}, {16, 11.5}, {16, 14},
                     {13, 15.5}, {12, 17}, {8, 17}, {7, 15.5}, {4, 14}, {4, 11.5}, {2.5, 9},
                     {4, 6}, {7, 5.5}, {8, 3}});
        break;
    case Id::Star:
        lines(path, {{10, 2.8}, {12.2, 7.2}, {17.2, 8}, {13.5, 11.5}, {14.5, 17},
                     {10, 14.6}, {5.5, 17}, {6.5, 11.5}, {2.8, 8}, {7.8, 7.2}, {10, 2.8}});
        break;
    case Id::User:
        path.addEllipse(QRectF(7, 3, 6, 6));
        path.moveTo(3.5, 16.5);
        path.cubicTo(3.5, 10, 16.5, 10, 16.5, 16.5);
        path.lineTo(3.5, 16.5);
        break;
    case Id::Link:
        lines(path, {{11, 3.5}, {16.5, 3.5}, {16.5, 9}});
        lines(path, {{16.5, 3.5}, {8, 12}});
        lines(path, {{8, 5}, {4, 5}, {4, 16}, {15, 16}, {15, 12}});
        break;
    case Id::Grid:
        path.addRoundedRect(QRectF(3, 3, 6, 6), 1, 1);
        path.addRoundedRect(QRectF(11, 3, 6, 6), 1, 1);
        path.addRoundedRect(QRectF(3, 11, 6, 6), 1, 1);
        path.addRoundedRect(QRectF(11, 11, 6, 6), 1, 1);
        break;
    case Id::Text:
        lines(path, {{4, 5}, {16, 5}});
        lines(path, {{10, 5}, {10, 16}});
        lines(path, {{7, 16}, {13, 16}});
        break;
    case Id::Palette:
        path.moveTo(10, 17);
        path.cubicTo(0, 17, 1, 3, 10, 3);
        path.cubicTo(20, 3, 19, 12, 14, 12);
        path.cubicTo(10, 12, 14, 17, 10, 17);
        dot(path, 6, 9);
        dot(path, 9, 6.5);
        dot(path, 13, 7);
        break;
    case Id::Sun:
        path.addEllipse(QRectF(6.5, 6.5, 7, 7));
        lines(path, {{10, 2.5}, {10, 4}});
        lines(path, {{10, 16}, {10, 17.5}});
        lines(path, {{2.5, 10}, {4, 10}});
        lines(path, {{16, 10}, {17.5, 10}});
        lines(path, {{4.7, 4.7}, {5.7, 5.7}});
        lines(path, {{14.3, 14.3}, {15.3, 15.3}});
        lines(path, {{4.7, 15.3}, {5.7, 14.3}});
        lines(path, {{14.3, 5.7}, {15.3, 4.7}});
        break;
    case Id::Moon:
        path.moveTo(14.5, 14.5);
        path.cubicTo(6, 16, 4, 8, 8, 4);
        path.cubicTo(2, 5.3, 1.5, 15, 8, 16.5);
        path.cubicTo(11, 17.4, 13.5, 16.3, 14.5, 14.5);
        break;
    case Id::Monitor:
        path.addRoundedRect(QRectF(2.5, 4, 15, 10), 1.5, 1.5);
        lines(path, {{10, 14}, {10, 17}});
        lines(path, {{6.5, 17}, {13.5, 17}});
        break;
    case Id::NavigationPane:
        path.addRoundedRect(QRectF(2.5, 4, 15, 12), 2, 2);
        lines(path, {{8, 4}, {8, 16}});
        break;
    case Id::Chart:
        lines(path, {{3, 3.5}, {3, 16.5}, {17, 16.5}});
        lines(path, {{6, 12.5}, {9.5, 8}, {12.5, 10}, {17, 4.5}});
        break;
    }
    return path;
}

} // namespace

QString FluentIcons::name(Id id)
{
    const auto index = static_cast<unsigned>(id);
    return index < sizeof(builtinNames) / sizeof(builtinNames[0])
        ? QString::fromLatin1(builtinNames[index]) : QString();
}

QStringList FluentIcons::names()
{
    QStringList result = providers().keys();
    for (const auto* entry : builtinNames)
        result.append(QString::fromLatin1(entry));
    result.removeDuplicates();
    result.sort();
    return result;
}

void FluentIcons::registerIcon(const QString& name, Painter painter)
{
    if (!key(name).isEmpty() && painter)
        providers().insert(key(name), std::move(painter));
}

void FluentIcons::registerIcon(const QString& name, const QIcon& icon)
{
    if (!icon.isNull()) {
        registerIcon(name, [icon](QPainter& painter, const QRectF& bounds, const QColor&) {
            icon.paint(&painter, bounds.toAlignedRect());
        });
    }
}

void FluentIcons::registerIcon(const QString& name, PixmapProvider provider)
{
    if (provider) {
        registerIcon(name, [provider](QPainter& painter, const QRectF& bounds, const QColor& color) {
            const auto pixmap = provider(bounds.size().toSize(), painter.device()->devicePixelRatioF(), color);
            painter.drawPixmap(bounds, pixmap, QRectF(pixmap.rect()));
        });
    }
}

void FluentIcons::unregisterIcon(const QString& name) { providers().remove(key(name)); }

bool FluentIcons::paint(QPainter& painter, const QRectF& bounds, const QString& name, const QColor& color)
{
    const QString normalized = key(name);
    const auto provider = providers().value(normalized);
    if (provider) {
        painter.save();
        provider(painter, bounds, color);
        painter.restore();
        return true;
    }

    for (unsigned i = 0; i < sizeof(builtinNames) / sizeof(builtinNames[0]); ++i) {
        if (normalized == QLatin1String(builtinNames[i])) {
            const qreal edge = qMin(bounds.width(), bounds.height());
            painter.save();
            painter.setRenderHint(QPainter::Antialiasing);
            painter.translate(bounds.center() - QPointF(edge / 2, edge / 2));
            painter.scale(edge / 20, edge / 20);
            painter.setPen(QPen(color, 1.55, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(iconPath(static_cast<Id>(i)));
            painter.restore();
            return true;
        }
    }
    return false;
}

bool FluentIcons::paint(QPainter& painter, const QRectF& bounds, Id id, const QColor& color)
{
    return paint(painter, bounds, name(id), color);
}

}} // namespace vizkit::fluent
