#include <vizkit/fluent/FluentMenu.h>
#include <vizkit/fluent/FluentMenuBar.h>
#include <vizkit/fluent/FluentPopupSurface.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>

#include "../controls/ControlPainting.h"
#include <QActionGroup>
#include <QProxyStyle>
#include <QStyleOptionMenuItem>
#include <QVariant>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

using Id = FluentIcons::Id;
constexpr auto dangerProperty = "fluentDanger";
constexpr auto iconProperty = "fluentIconName";

class MenuStyle final : public QProxyStyle
{
public:
    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* p,
                       const QWidget* widget) const override
    {
        if (element != PE_PanelMenu && element != PE_FrameMenu && element != PE_PanelMenuBar)
            QProxyStyle::drawPrimitive(element, option, p, widget);
    }

    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override
    {
        switch (metric) {
        case PM_MenuPanelWidth: return T::space(S::M);
        case PM_MenuHMargin:
        case PM_MenuVMargin: return T::space(S::Xs);
        case PM_SubMenuOverlap: return T::space(S::M);
        case PM_MenuBarPanelWidth: return 0;
        case PM_MenuBarItemSpacing:
        case PM_MenuBarHMargin:
        case PM_MenuBarVMargin: return T::space(S::Xxs);
        default: return QProxyStyle::pixelMetric(metric, option, widget);
        }
    }

    QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size,
                           const QWidget* widget) const override
    {
        if (const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option)) {
            if (type == CT_MenuItem) {
                if (item->menuItemType == QStyleOptionMenuItem::Separator)
                    return QSize(size.width(), item->text.isEmpty() ? space(S::Sn) :
                                 T::controlHeight(FluentSize::Small));
                const auto parts = item->text.split(QLatin1Char('\t'));
                const int caption = item->fontMetrics.size(Qt::TextShowMnemonic, parts.value(0)).width();
                const int shortcut = item->fontMetrics.horizontalAdvance(parts.value(1));
                return QSize(qMax(size.width(), caption + shortcut) + 2 * space(S::Xxl) + space(S::L),
                             qMax(T::controlHeight(FluentSize::Medium), item->fontMetrics.height() + space(S::Sn)));
            }
            if (type == CT_MenuBarItem)
                return QSize(size.width() + 2 * space(S::M), T::controlHeight(FluentSize::Medium));
        }
        return QProxyStyle::sizeFromContents(type, option, size, widget);
    }

    void drawControl(ControlElement element, const QStyleOption* option, QPainter* p,
                     const QWidget* widget) const override
    {
        if (element == CE_MenuBarEmptyArea || element == CE_MenuEmptyArea)
            return;
        const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
        if (item && element == CE_MenuBarItem) {
            const bool enabled = item->state.testFlag(State_Enabled);
            if (enabled && (item->state & (State_Selected | State_Sunken))) {
                Draw::roundedRect(*p, item->rect, controlRadius(),
                                  color(item->state & State_Sunken ? C::SubtleBackgroundPressed : C::SubtleBackgroundHover));
            }
            p->save();
            p->setFont(T::font());
            p->setPen(color(enabled ? C::NeutralForeground1 : C::NeutralForegroundDisabled));
            p->drawText(item->rect, Qt::AlignCenter | Qt::TextShowMnemonic, item->text);
            p->restore();
            return;
        }
        if (item && element == CE_MenuItem) {
            drawItem(*p, *item, qobject_cast<const FluentMenu*>(widget));
            return;
        }
        QProxyStyle::drawControl(element, option, p, widget);
    }

private:
    void drawItem(QPainter& p, const QStyleOptionMenuItem& item, const FluentMenu* menu) const
    {
        p.save();
        const QRect bounds = item.rect;
        const int pad = space(S::Sn);
        const auto logical = [&item, bounds](const QRect& rect) {
            return QStyle::visualRect(item.direction, bounds, rect);
        };
        const auto leading = QStyle::visualAlignment(item.direction, Qt::AlignLeft) | Qt::AlignVCenter;
        if (item.menuItemType == QStyleOptionMenuItem::Separator) {
            if (item.text.isEmpty()) {
                p.setPen(color(C::NeutralStroke2));
                p.drawLine(bounds.left() + pad, bounds.center().y(), bounds.right() - pad, bounds.center().y());
            } else {
                p.setFont(T::font(FluentTextStyle::Caption1));
                p.setPen(color(C::NeutralForeground2));
                p.drawText(bounds.adjusted(pad, 0, -pad, 0), leading, item.text);
            }
            p.restore();
            return;
        }

        const bool enabled = item.state.testFlag(State_Enabled);
        const bool highlighted = enabled && item.state.testFlag(State_Selected);
        if (highlighted)
            Draw::roundedRect(p, bounds, controlRadius(), color(C::SubtleBackgroundHover));
        const auto* action = menu ? menu->actionAt(bounds.center()) : nullptr;
        const QColor ink = color(!enabled ? C::NeutralForegroundDisabled :
                                 action && action->property(dangerProperty).toBool() ? C::DangerForeground :
                                 C::NeutralForeground1);
        const int icon = T::iconSize(FluentSize::Medium);
        const int iconY = bounds.y() + (bounds.height() - icon) / 2;
        const QRect mark = logical(QRect(bounds.x() + pad, iconY, icon, icon));
        if (item.checked) {
            if (item.checkType == QStyleOptionMenuItem::Exclusive) {
                const auto dot = Draw::centered(mark, QSizeF(space(S::Sn), space(S::Sn)));
                Draw::roundedRect(p, dot, T::radius(FluentRadius::Circular), ink);
            } else {
                FluentIcons::paint(p, mark, Id::Check, ink);
            }
        } else if (item.checkType == QStyleOptionMenuItem::NotCheckable) {
            const auto name = action ? action->property(iconProperty).toString() : QString();
            if (!FluentIcons::paint(p, mark, name, ink) && !item.icon.isNull())
                item.icon.paint(&p, mark, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
        }
        if (item.menuItemType == QStyleOptionMenuItem::SubMenu) {
            const auto arrow = item.direction == Qt::RightToLeft ? Id::ChevronLeft : Id::ChevronRight;
            FluentIcons::paint(p, logical(QRect(bounds.right() - pad - icon + 1, iconY, icon, icon)), arrow, ink);
        }
        int start = bounds.left() + pad + icon + space(S::S);
        if (item.checkType != QStyleOptionMenuItem::NotCheckable && !item.icon.isNull()) {
            item.icon.paint(&p, logical(QRect(start, iconY, icon, icon)), Qt::AlignCenter,
                            enabled ? QIcon::Normal : QIcon::Disabled);
            start += icon + space(S::S);
        }
        const int end = bounds.right() - pad - icon;
        const auto parts = item.text.split(QLatin1Char('\t'));
        p.setFont(T::font(item.menuItemType == QStyleOptionMenuItem::DefaultItem ?
                          FluentTextStyle::Body1Strong : FluentTextStyle::Body1));
        const int shortcut = p.fontMetrics().horizontalAdvance(parts.value(1));
        p.setPen(ink);
        p.drawText(logical(QRect(start, bounds.y(), qMax(0, end - start - shortcut), bounds.height())),
                   leading | Qt::TextShowMnemonic, parts.value(0));
        if (shortcut) {
            p.setPen(enabled ? color(C::NeutralForeground3) : ink);
            p.drawText(logical(QRect(end - shortcut, bounds.y(), shortcut, bounds.height())), leading, parts.at(1));
        }
        p.restore();
    }
};

void applyMenuStyle(QWidget* widget)
{
    auto* menuStyle = new MenuStyle;
    menuStyle->setParent(widget);
    widget->setStyle(menuStyle);
    widget->setFont(T::font());
    new FluentControl(widget);
}

} // namespace

FluentMenu::FluentMenu(QWidget* parent) : FluentMenu(QString(), parent) {}

FluentMenu::FluentMenu(const QString& title, QWidget* parent) : QMenu(title, parent)
{
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setSeparatorsCollapsible(false);
    applyMenuStyle(this);
}

FluentMenu* FluentMenu::addMenu(const QString& title)
{
    auto* submenu = new FluentMenu(title, this);
    QMenu::addMenu(submenu);
    return submenu;
}

QAction* FluentMenu::addDangerAction(const QString& text)
{
    auto* action = addAction(text);
    setDanger(action);
    return action;
}

void FluentMenu::setDanger(QAction* action, bool danger)
{
    if (action) {
        action->setProperty(dangerProperty, danger);
        for (auto* widget : action->associatedWidgets())
            widget->update();
    }
}

void FluentMenu::setIconName(QAction* action, const QString& name)
{
    if (action) {
        action->setProperty(iconProperty, name);
        // Notify command rows as well as menu views.
        emit action->changed();
    }
}

void FluentMenu::openBelow(QWidget* anchor)
{
    if (!anchor)
        return;
    const auto size = sizeHint();
    const int margin = style()->pixelMetric(QStyle::PM_MenuPanelWidth, nullptr, this);
    const int x = anchor->layoutDirection() == Qt::RightToLeft ?
                  anchor->width() - size.width() + margin : -margin;
    popup(anchor->mapToGlobal(QPoint(x, anchor->height() - margin + space(S::Xs))));
}

void FluentMenu::paintEvent(QPaintEvent* event)
{
    {
        QPainter p(this);
        const int margin = style()->pixelMetric(QStyle::PM_MenuPanelWidth, nullptr, this);
        FluentPopupSurface::paintSurface(p, QRectF(rect()).adjusted(margin, margin, -margin, -margin));
    }
    QMenu::paintEvent(event);
}

FluentMenuBar::FluentMenuBar(QWidget* parent) : QMenuBar(parent)
{
    setNativeMenuBar(false);
    applyMenuStyle(this);
}

FluentMenu* FluentMenuBar::addMenu(const QString& title)
{
    auto* menu = new FluentMenu(title, this);
    QMenuBar::addMenu(menu);
    return menu;
}

}} // namespace vizkit::fluent
