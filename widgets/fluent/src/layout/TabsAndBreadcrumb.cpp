#include <vizkit/fluent/FluentTabView.h>
#include <vizkit/fluent/FluentBreadcrumb.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>

#include "../controls/ControlPainting.h"
#include <QChildEvent>
#include <QHBoxLayout>
#include <QProxyStyle>
#include <QStyleOptionTab>
#include <QTabBar>
#include <QToolButton>
#include <algorithm>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

using Id = FluentIcons::Id;

class TabStyle final : public QProxyStyle
{
public:
    void drawPrimitive(PrimitiveElement what, const QStyleOption* opt, QPainter* p,
                       const QWidget* widget) const override
    {
        if (what == PE_FrameTabBarBase)
            return;
        if (what == PE_IndicatorTabClose) {
            const bool active = opt->state & (State_MouseOver | State_Sunken);
            if (active)
                Draw::roundedRect(*p, opt->rect, controlRadius(), color(C::SubtleBackgroundHover));
            const auto edge = T::iconSize(FluentSize::Small);
            FluentIcons::paint(*p, Draw::centered(opt->rect, QSizeF(edge, edge)), Id::Close,
                               color(opt->state & State_Enabled ? C::NeutralForeground2 : C::NeutralForegroundDisabled));
            if (widget && widget->hasFocus() && widget->testAttribute(Qt::WA_KeyboardFocusChange))
                Draw::focusRing(*p, opt->rect, controlRadius(), tokens());
            return;
        }
        QProxyStyle::drawPrimitive(what, opt, p, widget);
    }

    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override
    {
        switch (metric) {
        case PM_TabCloseIndicatorWidth:
        case PM_TabCloseIndicatorHeight: return T::controlHeight(FluentSize::Small);
        case PM_TabBarTabHSpace: return 2 * space(S::M);
        case PM_TabBarTabVSpace: return space(S::Sn);
        default: return QProxyStyle::pixelMetric(metric, option, widget);
        }
    }

    void drawControl(ControlElement what, const QStyleOption* opt, QPainter* p,
                     const QWidget* widget) const override
    {
        const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(opt);
        if (!tab || what != CE_TabBarTab) {
            QProxyStyle::drawControl(what, opt, p, widget);
            return;
        }
        const bool selected = tab->state & State_Selected;
        const bool enabled = tab->state & State_Enabled;
        const bool hover = enabled && (tab->state & State_MouseOver);
        const QRectF bounds = QRectF(tab->rect).adjusted(space(S::Xxs), 0, -space(S::Xxs), 0);
        Draw::roundedRect(*p, bounds, controlRadius(), color(selected ? C::NeutralBackground1 :
                          hover ? C::SubtleBackgroundHover : C::SubtleBackground),
                          selected ? color(C::NeutralStroke2) : QColor());
        if (selected) {
            const int stroke = T::stroke(FluentStroke::Thick);
            const QRectF line(bounds.center().x() - space(S::M), bounds.bottom() - stroke,
                              2 * space(S::M), stroke);
            Draw::roundedRect(*p, line, T::radius(FluentRadius::Circular), color(C::CompoundBrandBackground));
        }
        p->save();
        auto copy = *tab;
        copy.palette = tokens().widgetPalette();
        if (!enabled)
            copy.palette.setCurrentColorGroup(QPalette::Disabled);
        copy.state &= ~State_HasFocus;
        QProxyStyle::drawControl(CE_TabBarTabLabel, &copy, p, widget);
        p->restore();
        if (tab->state.testFlag(State_HasFocus) && tab->state.testFlag(State_KeyboardFocusChange))
            Draw::focusRing(*p, bounds, controlRadius(), tokens());
    }
};

class TabBar final : public QTabBar
{
public:
    explicit TabBar(QWidget* parent) : QTabBar(parent)
    {
        auto* tabStyle = new TabStyle;
        tabStyle->setParent(this);
        setStyle(tabStyle);
        setFont(T::font());
        setDrawBase(false);
        setElideMode(Qt::ElideRight);
        setUsesScrollButtons(true);
    }

protected:
    void childEvent(QChildEvent* event) override
    {
        QTabBar::childEvent(event);
        if (!event->polished())
            return;
        auto* button = qobject_cast<QAbstractButton*>(event->child());
        if (button && !qobject_cast<QToolButton*>(button) && button->style() != style()) {
            button->setStyle(style());
            button->setFocusPolicy(Qt::StrongFocus);
            button->setAccessibleName(tr("Close tab"));
            new FluentControl(button);
        }
    }
};

class BreadcrumbSeparator final : public QWidget
{
public:
    explicit BreadcrumbSeparator(QWidget* parent) : QWidget(parent)
    {
        setFixedWidth(T::iconSize(FluentSize::Small));
        new FluentControl(this);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        FluentIcons::paint(p, rect(), layoutDirection() == Qt::RightToLeft ? Id::ChevronLeft : Id::ChevronRight,
                           color(C::NeutralForeground3));
    }
};

} // namespace

FluentTabView::FluentTabView(QWidget* parent) : QTabWidget(parent), add_(new FluentButton(this))
{
    setTabBar(new TabBar(this));
    add_->setIconName(FluentIcons::name(Id::Add));
    add_->setAppearance(FluentButton::Appearance::Subtle);
    add_->setAccessibleName(tr("Add tab"));
    add_->setToolTip(add_->accessibleName());
    setCornerWidget(add_);
    add_->hide();
    connect(add_, &QPushButton::clicked, this, &FluentTabView::addRequested);
    const auto applyTheme = [this] { setPalette(tokens().widgetPalette()); tabBar()->update(); update(); };
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, applyTheme);
    applyTheme();
}

bool FluentTabView::isAddButtonVisible() const { return !add_->isHidden(); }

void FluentTabView::setAddButtonVisible(bool visible)
{
    if (isAddButtonVisible() == visible)
        return;
    add_->setVisible(visible);
    updateGeometry();
    emit addButtonVisibleChanged(visible);
}

void FluentTabView::paintEvent(QPaintEvent*)
{
    QStyleOptionTabWidgetFrame option;
    initStyleOption(&option);
    const QRect pane = style()->subElementRect(QStyle::SE_TabWidgetTabPane, &option, this);
    QPainter p(this);
    Draw::roundedRect(p, pane, T::radius(FluentRadius::XLarge),
                      color(C::NeutralBackground1), color(C::NeutralStroke2));
}

FluentBreadcrumb::FluentBreadcrumb(QWidget* parent) : QWidget(parent), layout_(new QHBoxLayout(this))
{
    layout_->setContentsMargins(0, 0, 0, 0);
    layout_->setSpacing(space(S::Xs));
}

void FluentBreadcrumb::setItems(const QStringList& items)
{
    if (std::equal(items_.cbegin(), items_.cend(), items.cbegin(), items.cend()))
        return;
    while (auto* item = layout_->takeAt(0)) {
        if (auto* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
    items_ = items;
    for (int i = 0; i < items_.size(); ++i) {
        if (i)
            layout_->addWidget(new BreadcrumbSeparator(this));
        if (i == items_.size() - 1) {
            auto* current = new FluentLabel(items_.at(i), this);
            current->setTextStyle(FluentTextStyle::Body1Strong);
            layout_->addWidget(current);
        } else {
            auto* part = new FluentButton(items_.at(i), this);
            part->setAppearance(FluentButton::Appearance::Subtle);
            layout_->addWidget(part);
            connect(part, &QPushButton::clicked, this, [this, i] { emit itemActivated(i); });
        }
    }
    layout_->addStretch();
    emit itemsChanged(items_);
}

}} // namespace vizkit::fluent
