#pragma once

#include <QIcon>
#include <QPainter>
#include <QStringList>
#include <functional>

namespace vizkit { namespace fluent {

class FluentIcons
{
public:
    enum class Id {
        ChevronDown,
        ChevronUp,
        ChevronLeft,
        ChevronRight,
        Check,
        Close,
        Search,
        Calendar,
        Clock,
        Eye,
        EyeOff,
        Info,
        Warning,
        Error,
        Success,
        Folder,
        File,
        ArrowLeft,
        ArrowRight,
        ArrowUp,
        ArrowDown,
        More,
        Add,
        Remove,
        Home,
        Settings,
        Star,
        User,
        Link,
        Grid,
        Text,
        Palette,
        Sun,
        Moon,
        Monitor,
        NavigationPane,
        Chart
    };
    using Painter = std::function<void(QPainter&, const QRectF&, const QColor&)>;
    using PixmapProvider = std::function<QPixmap(const QSize& logicalSize, qreal devicePixelRatio,
                                                  const QColor& color)>;

    static QString name(Id id);
    static QStringList names();
    static void registerIcon(const QString& name, Painter painter);
    static void registerIcon(const QString& name, const QIcon& icon);
    static void registerIcon(const QString& name, PixmapProvider provider);
    static void unregisterIcon(const QString& name);
    static bool paint(QPainter& painter, const QRectF& bounds, const QString& name, const QColor& color);
    static bool paint(QPainter& painter, const QRectF& bounds, Id id, const QColor& color);
};

}} // namespace vizkit::fluent
