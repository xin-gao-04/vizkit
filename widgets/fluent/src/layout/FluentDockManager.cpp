#include <vizkit/fluent/FluentDockManager.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTabView.h>
#include <vizkit/fluent/FluentTheme.h>

#include <QAction>
#include <QApplication>
#include <QChildEvent>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QProxyStyle>
#include <QScopedValueRollback>
#include <QScreen>
#include <QSet>
#include <QStyleOption>
#include <QTabBar>
#include <QTimer>

namespace vizkit { namespace fluent {
namespace {

using Area = FluentDockManager::Area;
using C = FluentColor;
using Draw = FluentStyleHelper;
using Id = FluentIcons::Id;
using S = FluentSpace;
using T = FluentTokens;

constexpr int layoutVersion = 1;
const FluentTokens& tokens() { return FluentTheme::instance().tokens(); }
QColor color(C role) { return tokens().color(role); }
int space(S token) { return T::space(token); }

struct Target
{
    Area area;
    Qt::DockWidgetArea nativeArea;
    const char* name;
    Id icon;
};

constexpr Target targets[] = {
    {Area::Left, Qt::LeftDockWidgetArea, "left", Id::ArrowLeft},
    {Area::Right, Qt::RightDockWidgetArea, "right", Id::ArrowRight},
    {Area::Top, Qt::TopDockWidgetArea, "top", Id::ArrowUp},
    {Area::Bottom, Qt::BottomDockWidgetArea, "bottom", Id::ArrowDown},
    {Area::Center, Qt::NoDockWidgetArea, "center", Id::Grid}
};

const Target* targetFor(Area area)
{
    for (const auto& target : targets) {
        if (target.area == area)
            return &target;
    }
    return nullptr;
}

Area areaFor(const QString& name)
{
    for (const auto& target : targets) {
        if (name == QLatin1String(target.name))
            return target.area;
    }
    return Area::None;
}

QRect availableFloatingGeometry(QPoint position, QSize size, const QWidget* host)
{
    auto* screen = QGuiApplication::screenAt(position);
    if (!screen)
        screen = QGuiApplication::screenAt(host->mapToGlobal(host->rect().center()));
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    const QRect available = screen ? screen->availableGeometry() : QRect();
    if (available.isValid()) {
        size = size.boundedTo(available.size());
        position.setX(qBound(available.left(), position.x(), available.right() - size.width() + 1));
        position.setY(qBound(available.top(), position.y(), available.bottom() - size.height() + 1));
    }
    return QRect(position, size);
}

class DockStyle final : public QProxyStyle
{
public:
    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override
    {
        if (metric == PM_DockWidgetSeparatorExtent)
            return space(S::Xs);
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                       const QWidget* widget) const override
    {
        if (element == PE_IndicatorDockWidgetResizeHandle) {
            painter->fillRect(option->rect, color(option->state & State_MouseOver ?
                                                   C::CompoundBrandBackground : C::NeutralStroke2));
            return;
        }
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

class DockTitleBar final : public QWidget
{
public:
    explicit DockTitleBar(QDockWidget* dock)
        : QWidget(dock), dock_(dock), floating_(new FluentButton(this)), close_(new FluentButton(this))
    {
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(space(S::M), space(S::Xxs), space(S::Xs), space(S::Xxs));
        row->setSpacing(space(S::Xxs));
        row->addStretch();
        for (auto* button : {floating_, close_}) {
            button->setControlSize(FluentSize::Small);
            button->setAppearance(FluentButton::Appearance::Subtle);
            row->addWidget(button);
        }
        close_->setIconName(FluentIcons::name(Id::Close));
        setCursor(Qt::OpenHandCursor);
        floating_->setCursor(Qt::ArrowCursor);
        close_->setCursor(Qt::ArrowCursor);
    }

    void refresh(bool floating)
    {
        const auto title = dock_->windowTitle();
        setAccessibleName(title);
        close_->setAccessibleName(FluentDockManager::tr("Close %1").arg(title));
        close_->setToolTip(close_->accessibleName());
        floating_->setAccessibleName((floating ? FluentDockManager::tr("Dock %1") :
                                                 FluentDockManager::tr("Float %1")).arg(title));
        floating_->setToolTip(floating_->accessibleName());
        floating_->setIconName(FluentIcons::name(floating ? Id::NavigationPane : Id::Monitor));
        update();
    }

    FluentButton* floatButton() const { return floating_; }
    FluentButton* closeButton() const { return close_; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), color(C::NeutralBackground3));
        painter.setPen(color(C::NeutralStroke2));
        painter.drawLine(rect().bottomLeft(), rect().bottomRight());
        painter.setFont(T::font(FluentTextStyle::Caption1));
        painter.setPen(color(C::NeutralForeground1));
        const int start = space(S::M);
        const QRect text(start, 0, floating_->x() - start - space(S::Xs), height());
        painter.drawText(text, Qt::AlignVCenter | Qt::AlignLeft,
                         Draw::elide(painter.fontMetrics(), dock_->windowTitle(), text.width()));
    }

private:
    QDockWidget* dock_;
    FluentButton* floating_;
    FluentButton* close_;
};

} // namespace

class FluentDockManager::Panel final : public QDockWidget
{
public:
    Panel(FluentDockManager* owner, const QString& panelId, const QString& title, QWidget* content)
        : QDockWidget(title, owner), host(owner), id(panelId), titleBar(new DockTitleBar(this))
    {
        setObjectName(QStringLiteral("vizkit.fluent.dock.") + id);
        setTitleBarWidget(titleBar);
        setAutoFillBackground(true);
        setBackgroundRole(QPalette::Base);
        setWidget(content);
        setPalette(tokens().widgetPalette());
        setAccessibleName(title);
        titleBar->refresh(false);
        connect(titleBar->closeButton(), &FluentButton::clicked, host, [owner, panelId] { owner->closePanel(panelId); });
        connect(titleBar->floatButton(), &FluentButton::clicked, host, [this] {
            host->floatPanel(id, !isFloating());
        });
        auto* viewAction = toggleViewAction();
        // Route the native menu action through the managed visibility state.
        disconnect(viewAction, SIGNAL(triggered(bool)), this, nullptr);
        connect(viewAction, &QAction::triggered, host, [this](bool visible) {
            host->setPanelVisible(id, visible);
        });
        connect(this, &QDockWidget::visibilityChanged, this, [this, viewAction] {
            viewAction->setChecked(!closed);
        });
        connect(this, &QDockWidget::topLevelChanged, titleBar, &DockTitleBar::refresh);
        connect(this, &QWidget::windowTitleChanged, host, [this](const QString& text) {
            setAccessibleName(text);
            titleBar->refresh(isFloating());
            const int index = host->center_->indexOf(this);
            if (index >= 0)
                host->center_->setTabText(index, text);
        });
        titleBar->installEventFilter(host);
        installEventFilter(host);
    }

    FluentDockManager* const host;
    const QString id;
    DockTitleBar* const titleBar;
    Area area = Area::None;
    bool closed = false;

protected:
    void closeEvent(QCloseEvent* event) override
    {
        host->closePanel(id);
        event->accept();
    }
};

class FluentDockManager::Overlay final : public QWidget
{
public:
    explicit Overlay(QWidget* parent)
        : QWidget(parent, QApplication::platformName() == QStringLiteral("windows")
              ? Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint |
                    Qt::WindowStaysOnTopHint | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus
              : Qt::WindowFlags())
    {
        setObjectName(QStringLiteral("vizkit.fluent.dock.overlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        if (isWindow()) {
            setAttribute(Qt::WA_TranslucentBackground);
            setAttribute(Qt::WA_ShowWithoutActivating);
        }
        hide();
    }

    void preview(Area area, const QRect& bounds, const QRect& center)
    {
        const QRect position(isWindow() ? parentWidget()->mapToGlobal(bounds.topLeft()) : bounds.topLeft(),
                             bounds.size());
        if (geometry() != position)
            setGeometry(position);
        if (area_ != area || preview_ != center) {
            area_ = area;
            preview_ = center;
            update();
        }
        if (isHidden()) {
            show();
            raise();
        }
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        const int inset = space(S::Xxs);
        const auto radius = T::radius(FluentRadius::Medium);
        auto shade = color(C::BrandBackground);
        shade.setAlphaF(0.22);
        Draw::roundedRect(painter, preview_.adjusted(inset, inset, -inset, -inset), radius,
                          shade, color(C::BrandStroke1), T::stroke(FluentStroke::Thick));
        const int edge = T::controlHeight(FluentSize::Medium);
        const int icon = T::iconSize(FluentSize::Medium);
        for (const auto& target : targets) {
            const QRectF box = Draw::centered(QRectF(anchor(target.area), QSizeF(0, 0)), QSizeF(edge, edge));
            const bool active = area_ == target.area;
            Draw::roundedRect(painter, box, radius, color(active ? C::BrandBackground : C::NeutralBackground1),
                              color(C::BrandStroke1));
            FluentIcons::paint(painter, Draw::centered(box, QSizeF(icon, icon)), target.icon,
                               color(active ? C::NeutralForegroundOnBrand : C::BrandForeground1));
        }
    }

private:
    QPointF anchor(Area area) const
    {
        const auto center = rect().center();
        switch (area) {
        case Area::Left: return QPointF(width() / 8.0, center.y());
        case Area::Right: return QPointF(width() * 7.0 / 8.0, center.y());
        case Area::Top: return QPointF(center.x(), height() / 8.0);
        case Area::Bottom: return QPointF(center.x(), height() * 7.0 / 8.0);
        default: return center;
        }
    }

    Area area_ = Area::None;
    QRect preview_;
};

FluentDockManager::FluentDockManager(QWidget* parent) : QMainWindow(parent)
{
    if (parent)
        setWindowFlags(Qt::Widget);
    auto* dockStyle = new DockStyle;
    dockStyle->setParent(this);
    setStyle(dockStyle);
    setAccessibleName(tr("Dock layout"));
    setContextMenuPolicy(Qt::NoContextMenu);
    setDockOptions(AllowNestedDocks | AllowTabbedDocks);
    setTabPosition(Qt::AllDockWidgetAreas, QTabWidget::North);
    center_ = new FluentTabView(this);
    center_->setAccessibleName(tr("Center tabs"));
    center_->setMovable(true);
    setCentralWidget(center_);
    overlay_ = new Overlay(this);
    connect(center_, &QTabWidget::currentChanged, this, &FluentDockManager::notifyLayoutChanged);
    connect(center_->tabBar(), &QTabBar::tabMoved, this, [this] {
        if (updating_)
            return;
        const auto visible = centerPanelIds();
        const auto visibleIds = visible.toSet();
        auto next = visible.cbegin();
        // Keep the slots occupied by closed or floating documents.
        for (auto& id : centerOrder_) {
            if (visibleIds.contains(id))
                id = *next++;
        }
        notifyLayoutChanged();
    });
    connect(this, &QMainWindow::tabifiedDockWidgetActivated, this, &FluentDockManager::notifyLayoutChanged);
    const auto applyTheme = [this] {
        setPalette(tokens().widgetPalette());
        for (auto* pane : panels_) {
            pane->setPalette(palette());
            pane->titleBar->update();
        }
        for (auto* bar : findChildren<QTabBar*>(QString(), Qt::FindDirectChildrenOnly))
            bar->update();
        overlay_->update();
        update();
    };
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, applyTheme);
    applyTheme();
}

FluentDockManager::~FluentDockManager()
{
    cancelDrag();
    disconnect(center_, nullptr, this, nullptr);
    disconnect(center_->tabBar(), nullptr, this, nullptr);
    for (auto* pane : panels_) {
        disconnect(pane, &QObject::destroyed, this, nullptr);
        pane->titleBar->removeEventFilter(this);
        pane->removeEventFilter(this);
    }
    for (auto* bar : findChildren<QTabBar*>(QString(), Qt::FindDirectChildrenOnly))
        bar->setStyle(nullptr);
    setStyle(nullptr);
}

QDockWidget* FluentDockManager::addPanel(const QString& id, const QString& title, QWidget* content, Area area)
{
    if (id.isEmpty() || panels_.contains(id) || !content || !targetFor(area))
        return nullptr;
    auto* pane = new Panel(this, id, title, content);
    connect(pane, &QObject::destroyed, this, [this, id, pane] {
        if (unregisterPanel(id, pane))
            QTimer::singleShot(0, this, &FluentDockManager::notifyLayoutChanged);
    });
    {
        QScopedValueRollback<bool> change(updating_, true);
        panels_.insert(id, pane);
        ids_.append(id);
        placePanel(pane, area);
    }
    const QPointer<QDockWidget> alive(pane);
    notifyLayoutChanged();
    return alive.data();
}

QDockWidget* FluentDockManager::panel(const QString& id) const { return panels_.value(id); }

bool FluentDockManager::unregisterPanel(const QString& id, Panel* pane)
{
    if (panels_.value(id) != pane)
        return false;
    panels_.remove(id);
    ids_.removeOne(id);
    centerOrder_.removeOne(id);
    if (dragPanel_ == pane)
        cancelDrag();
    return true;
}

bool FluentDockManager::removePanel(const QString& id)
{
    auto* pane = panels_.value(id);
    if (!pane)
        return false;
    {
        QScopedValueRollback<bool> change(updating_, true);
        unregisterPanel(id, pane);
        disconnect(pane, &QObject::destroyed, this, nullptr);
        disconnect(pane->toggleViewAction(), nullptr, this, nullptr);
        pane->toggleViewAction()->setEnabled(false);
        pane->titleBar->removeEventFilter(this);
        pane->removeEventFilter(this);
        pane->hide();
        removeCenterTab(pane);
        removeDockWidget(pane);
        pane->setObjectName(QString());
        pane->deleteLater();
    }
    notifyLayoutChanged();
    return true;
}

bool FluentDockManager::closePanel(const QString& id) { return setPanelVisible(id, false); }
bool FluentDockManager::reopenPanel(const QString& id) { return setPanelVisible(id, true); }

bool FluentDockManager::setPanelVisible(const QString& id, bool visible)
{
    auto* pane = panels_.value(id);
    if (!pane)
        return false;
    const bool closed = !visible;
    if (pane->closed == closed)
        return true;
    {
        QScopedValueRollback<bool> change(updating_, true);
        pane->closed = closed;
        updatePanelVisibility(pane);
        if (visible) {
            if (center_->indexOf(pane) >= 0)
                center_->setCurrentWidget(pane);
            else
                pane->raise();
        }
    }
    const QPointer<FluentDockManager> alive(this);
    const QString panelId = id;
    if (visible)
        emit panelReopened(panelId);
    else
        emit panelClosed(panelId);
    if (alive)
        notifyLayoutChanged();
    return true;
}

void FluentDockManager::updatePanelVisibility(Panel* pane)
{
    if (pane->area == Area::Center && !pane->isFloating()) {
        if (pane->closed) {
            removeCenterTab(pane);
            pane->hide();
        } else if (center_->indexOf(pane) < 0) {
            int index = center_->count();
            for (int i = centerOrder_.indexOf(pane->id) + 1; i < centerOrder_.size(); ++i) {
                const int next = center_->indexOf(panels_.value(centerOrder_.at(i)));
                if (next >= 0) {
                    index = next;
                    break;
                }
            }
            center_->insertTab(index, pane, pane->windowTitle());
        }
    } else {
        pane->setVisible(!pane->closed && (!pane->isFloating() || isVisible()));
    }
    pane->toggleViewAction()->setChecked(!pane->closed);
}

void FluentDockManager::removeCenterTab(Panel* pane)
{
    const int index = center_->indexOf(pane);
    if (index >= 0)
        center_->removeTab(index);
}

void FluentDockManager::placePanel(Panel* pane, Area area, bool detachTab)
{
    if (area == Area::Center) {
        if (pane->area != Area::Center)
            centerOrder_.append(pane->id);
        if (dockWidgetArea(pane) != Qt::NoDockWidgetArea || pane->isFloating()) {
            pane->setFloating(false);
            removeDockWidget(pane);
        }
        if (pane->area != Area::Center || pane->parentWidget() == this)
            pane->setParent(center_);
    } else {
        const auto native = targetFor(area)->nativeArea;
        if (pane->area == Area::Center)
            centerOrder_.removeOne(pane->id);
        removeCenterTab(pane);
        pane->setFloating(false);
        if (detachTab && !tabifiedDockWidgets(pane).isEmpty())
            removeDockWidget(pane);
        if (dockWidgetArea(pane) != native)
            addDockWidget(native, pane);
    }
    pane->area = area;
    updatePanelVisibility(pane);
}

bool FluentDockManager::movePanel(const QString& id, Area area)
{
    auto* pane = panels_.value(id);
    if (!pane || !targetFor(area))
        return false;
    {
        QScopedValueRollback<bool> change(updating_, true);
        placePanel(pane, area, true);
        if (!pane->closed && area == Area::Center)
            center_->setCurrentWidget(pane);
    }
    notifyLayoutChanged();
    return true;
}

bool FluentDockManager::tabify(const QString& idA, const QString& idB)
{
    auto* first = panels_.value(idA);
    auto* second = panels_.value(idB);
    if (!first || !second || first == second)
        return false;
    {
        QScopedValueRollback<bool> change(updating_, true);
        const Area area = first->area;
        placePanel(first, area);
        placePanel(second, area);
        if (area == Area::Center) {
            centerOrder_.removeOne(second->id);
            centerOrder_.insert(centerOrder_.indexOf(first->id) + 1, second->id);
            reorderCenterTabs();
            if (!second->closed)
                center_->setCurrentWidget(second);
        } else {
            tabifyDockWidget(first, second);
            if (!second->closed)
                second->raise();
        }
    }
    notifyLayoutChanged();
    return true;
}

void FluentDockManager::updatePanelFloating(Panel* pane, bool floating)
{
    if (floating == pane->isFloating())
        return;
    if (floating) {
        if (pane->area == Area::Center) {
            removeCenterTab(pane);
            addDockWidget(Qt::LeftDockWidgetArea, pane);
        }
        pane->setFloating(true);
        updatePanelVisibility(pane);
    } else {
        placePanel(pane, pane->area);
    }
}

bool FluentDockManager::floatPanel(const QString& id, bool floating)
{
    auto* pane = panels_.value(id);
    if (!pane)
        return false;
    if (pane->isFloating() != floating) {
        {
            QScopedValueRollback<bool> change(updating_, true);
            updatePanelFloating(pane, floating);
            if (!floating && pane->area == Area::Center && !pane->closed)
                center_->setCurrentWidget(pane);
        }
        notifyLayoutChanged();
    }
    return true;
}

Area FluentDockManager::panelArea(const QString& id) const
{
    const auto* pane = panels_.value(id);
    return pane ? pane->area : Area::None;
}

QStringList FluentDockManager::panelIds() const { return ids_; }

QStringList FluentDockManager::closedPanelIds() const
{
    QStringList result;
    for (const auto& id : ids_) {
        if (panels_.value(id)->closed)
            result.append(id);
    }
    return result;
}

QStringList FluentDockManager::centerPanelIds() const
{
    QStringList result;
    for (int index = 0; index < center_->count(); ++index) {
        const auto id = centerPanelId(center_->widget(index));
        if (!id.isEmpty())
            result.append(id);
    }
    return result;
}

QString FluentDockManager::centerPanelId(const QWidget* page) const
{
    const auto* pane = dynamic_cast<const Panel*>(page);
    return pane && pane->area == Area::Center && panels_.value(pane->id) == pane ? pane->id : QString();
}

void FluentDockManager::reorderCenterTabs()
{
    int nextIndex = 0;
    for (const auto& id : centerOrder_) {
        const int index = center_->indexOf(panels_.value(id));
        if (index >= nextIndex) {
            if (index != nextIndex)
                center_->tabBar()->moveTab(index, nextIndex);
            ++nextIndex;
        }
    }
}

Area FluentDockManager::dropAreaAt(const QPoint& position) const
{
    if (!rect().contains(position))
        return Area::None;
    const qreal x = (position.x() + 0.5) / width();
    const qreal y = (position.y() + 0.5) / height();
    const qreal horizontal = qMin(x, 1.0 - x);
    const qreal vertical = qMin(y, 1.0 - y);
    if (qMin(horizontal, vertical) >= 0.25)
        return Area::Center;
    if (horizontal < vertical)
        return x < 0.5 ? Area::Left : Area::Right;
    return y < 0.5 ? Area::Top : Area::Bottom;
}

void FluentDockManager::childEvent(QChildEvent* event)
{
    QMainWindow::childEvent(event);
    if (!event->polished() || !center_)
        return;
    auto* bar = qobject_cast<QTabBar*>(event->child());
    if (bar && bar->style() != center_->tabBar()->style()) {
        bar->setStyle(center_->tabBar()->style());
        bar->setFont(T::font());
        bar->setAccessibleName(tr("Dock tabs"));
        connect(bar, &QTabBar::tabMoved, this, &FluentDockManager::notifyLayoutChanged, Qt::UniqueConnection);
    }
}

void FluentDockManager::hideEvent(QHideEvent* event)
{
    cancelDrag();
    QMainWindow::hideEvent(event);
    for (auto* pane : panels_) {
        if (pane->isFloating())
            pane->hide();
    }
}

void FluentDockManager::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    for (auto* pane : panels_) {
        if (pane->isFloating())
            updatePanelVisibility(pane);
    }
}

FluentDockManager::Panel* FluentDockManager::tabTargetAt(const QPoint& position, Panel* dragged) const
{
    for (auto* pane : panels_) {
        if (pane != dragged && pane->isVisible() && !pane->isFloating() && pane->area != Area::Center &&
            pane->titleBar->rect().contains(pane->titleBar->mapFromGlobal(position)))
            return pane;
    }
    return nullptr;
}

void FluentDockManager::cancelDrag()
{
    if (dragPanel_)
        qApp->removeEventFilter(this);
    dragPanel_ = nullptr;
    dragging_ = false;
    overlay_->hide();
}

void FluentDockManager::moveFloatingPanel(Panel* pane, const QPoint& globalPosition, const QPoint& titleOffset)
{
    // Docking and floating can use different frame and title bar insets.
    pane->move(pane->pos() + globalPosition - pane->titleBar->mapToGlobal(titleOffset));
}

bool FluentDockManager::eventFilter(QObject* object, QEvent* event)
{
    if (dragPanel_ && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) &&
        static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        event->accept();
        if (event->type() == QEvent::KeyPress) {
            auto* pane = dragPanel_;
            const auto original = floatingPressGeometry_;
            cancelDrag();
            if (original.isValid() && pane->isFloating() && pane->geometry() != original)
                pane->setGeometry(original);
        }
        return true;
    }

    if (const auto* panel = dynamic_cast<Panel*>(object)) {
        if (panel->host != this)
            return QMainWindow::eventFilter(object, event);
        if (!updating_ && !geometryChanged_ && isVisible() &&
            (event->type() == QEvent::Move || event->type() == QEvent::Resize)) {
            geometryChanged_ = true;
            QTimer::singleShot(0, this, [this] {
                geometryChanged_ = false;
                notifyLayoutChanged();
            });
        }
        return QMainWindow::eventFilter(object, event);
    }

    const auto* bar = qobject_cast<QWidget*>(object);
    auto* dock = bar ? qobject_cast<QDockWidget*>(bar->parentWidget()) : nullptr;
    if (!dock || dock->titleBarWidget() != object)
        return QMainWindow::eventFilter(object, event);
    auto* pane = dynamic_cast<Panel*>(dock);
    if (!pane || pane->host != this)
        return QMainWindow::eventFilter(object, event);
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() != Qt::LeftButton)
            break;
        if (event->type() == QEvent::MouseButtonDblClick) {
            cancelDrag();
            floatPanel(pane->id, !pane->isFloating());
        } else {
            dragPanel_ = pane;
            pressPosition_ = mouse->globalPos();
            dragOffset_ = bar->mapFromGlobal(pressPosition_);
            floatingPressGeometry_ = pane->isFloating() ? pane->geometry() : QRect();
            qApp->installEventFilter(this);
        }
        return true;
    }
    case QEvent::MouseMove:
    case QEvent::MouseButtonRelease: {
        auto* mouse = static_cast<QMouseEvent*>(event);
        const bool releasing = event->type() == QEvent::MouseButtonRelease;
        if (dragPanel_ != pane || (releasing ? mouse->button() != Qt::LeftButton :
                                               !(mouse->buttons() & Qt::LeftButton)))
            break;
        const QPoint global = mouse->globalPos();
        const QPoint local = mapFromGlobal(global);
        auto area = dropAreaAt(local);
        auto* group = area == Area::None ? nullptr : tabTargetAt(global, pane);
        if (group)
            area = group->area;
        if (releasing) {
            const bool drop = dragging_;
            cancelDrag();
            if (drop && group)
                tabify(group->id, pane->id);
            else if (drop && area != Area::None)
                movePanel(pane->id, area);
            else if (drop) {
                const QPointer<FluentDockManager> owner(this);
                const QPointer<Panel> alive(pane);
                const auto id = pane->id;
                const auto titleOffset = dragOffset_;
                floatPanel(id, true);
                if (owner && alive && owner->panel(id) == alive && alive->isFloating() && !alive->closed)
                    owner->moveFloatingPanel(alive, global, titleOffset);
            }
            return true;
        }
        dragging_ = dragging_ || (global - pressPosition_).manhattanLength() >= QApplication::startDragDistance();
        if (!dragging_)
            return true;
        if (area == Area::None) {
            overlay_->hide();
            if (pane->isFloating())
                moveFloatingPanel(pane, global, dragOffset_);
            return true;
        }
        QRect preview = rect();
        switch (area) {
        case Area::Left: preview.setWidth(width() / 4); break;
        case Area::Right: preview.setLeft(width() * 3 / 4); break;
        case Area::Top: preview.setHeight(height() / 4); break;
        case Area::Bottom: preview.setTop(height() * 3 / 4); break;
        case Area::Center: preview = center_->geometry(); break;
        default: break;
        }
        if (group)
            preview = group->geometry();
        overlay_->preview(area, rect(), preview);
        return true;
    }
    case QEvent::Hide:
    case QEvent::UngrabMouse:
        if (dragPanel_ == pane)
            cancelDrag();
        break;
    default:
        break;
    }
    return QMainWindow::eventFilter(object, event);
}

void FluentDockManager::notifyLayoutChanged()
{
    if (!updating_)
        emit layoutChanged();
}

QByteArray FluentDockManager::saveLayout() const
{
    return QJsonDocument(layoutToJson()).toJson(QJsonDocument::Compact);
}

bool FluentDockManager::restoreLayout(const QByteArray& layout)
{
    return restoreFromJson(QJsonDocument::fromJson(layout).object());
}

QJsonObject FluentDockManager::layoutToJson() const
{
    QJsonArray records;
    for (const auto& id : ids_) {
        const auto* pane = panels_.value(id);
        QJsonObject entry{
            {QStringLiteral("id"), id},
            {QStringLiteral("area"), QLatin1String(targetFor(pane->area)->name)},
            {QStringLiteral("closed"), pane->closed},
            {QStringLiteral("floating"), pane->isFloating()}
        };
        if (pane->isFloating()) {
            const QRect bounds = pane->geometry();
            entry.insert(QStringLiteral("geometry"), QJsonArray{bounds.x(), bounds.y(), bounds.width(), bounds.height()});
        }
        records.append(entry);
    }
    return {{QStringLiteral("version"), layoutVersion},
            {QStringLiteral("dockState"), QString::fromLatin1(saveState(layoutVersion).toBase64())},
            {QStringLiteral("panels"), records},
            {QStringLiteral("centerTabs"), QJsonArray::fromStringList(centerPanelIds())},
            {QStringLiteral("centerTabOrder"), QJsonArray::fromStringList(centerOrder_)},
            {QStringLiteral("activeCenterTab"), centerPanelId(center_->currentWidget())}};
}

bool FluentDockManager::restoreFromJson(const QJsonObject& layout)
{
    if (layout.value(QStringLiteral("version")).toInt() != layoutVersion ||
        !layout.value(QStringLiteral("dockState")).isString() ||
        !layout.value(QStringLiteral("panels")).isArray() ||
        !layout.value(QStringLiteral("centerTabs")).isArray())
        return false;

    QSet<QString> seen;
    for (const auto& value : layout.value(QStringLiteral("panels")).toArray()) {
        const auto entry = value.toObject();
        const auto id = entry.value(QStringLiteral("id")).toString();
        if (id.isEmpty() || seen.contains(id) || areaFor(entry.value(QStringLiteral("area")).toString()) == Area::None ||
            !entry.value(QStringLiteral("closed")).isBool() || !entry.value(QStringLiteral("floating")).isBool())
            return false;
        seen.insert(id);
    }

    const auto previous = layoutToJson();
    const auto wasClosed = closedPanelIds().toSet();
    {
        QScopedValueRollback<bool> change(updating_, true);
        cancelDrag();
        if (!applyLayout(layout)) {
            applyLayout(previous);
            return false;
        }
    }
    const auto nowClosed = closedPanelIds().toSet();
    const auto ids = panelIds();
    const QPointer<FluentDockManager> alive(this);
    for (const auto& id : ids) {
        const auto* pane = panels_.value(id);
        const bool closed = nowClosed.contains(id);
        if (!pane || pane->closed != closed || closed == wasClosed.contains(id))
            continue;
        if (closed)
            emit panelClosed(id);
        else
            emit panelReopened(id);
        if (!alive)
            return true;
    }
    notifyLayoutChanged();
    return true;
}

bool FluentDockManager::applyLayout(const QJsonObject& layout)
{
    const auto records = layout.value(QStringLiteral("panels")).toArray();
    for (const auto& value : records) {
        const auto entry = value.toObject();
        auto* pane = panels_.value(entry.value(QStringLiteral("id")).toString());
        if (!pane)
            continue;
        pane->closed = entry.value(QStringLiteral("closed")).toBool();
        placePanel(pane, areaFor(entry.value(QStringLiteral("area")).toString()));
        if (pane->area == Area::Center && entry.value(QStringLiteral("floating")).toBool())
            updatePanelFloating(pane, true);
    }
    const auto state = QByteArray::fromBase64(layout.value(QStringLiteral("dockState")).toString().toLatin1());
    if (!restoreState(state, layoutVersion))
        return false;

    for (const auto& value : records) {
        const auto entry = value.toObject();
        auto* pane = panels_.value(entry.value(QStringLiteral("id")).toString());
        if (!pane)
            continue;
        const bool floating = entry.value(QStringLiteral("floating")).toBool();
        updatePanelFloating(pane, floating);
        if (floating) {
            const auto bounds = entry.value(QStringLiteral("geometry")).toArray();
            if (bounds.size() == 4) {
                const QSize size(bounds.at(2).toInt(), bounds.at(3).toInt());
                if (!size.isEmpty()) {
                    const QPoint position(bounds.at(0).toInt(), bounds.at(1).toInt());
                    pane->setGeometry(availableFloatingGeometry(position, size, this));
                }
            }
        } else if (pane->area != Area::Center && dockWidgetArea(pane) != targetFor(pane->area)->nativeArea) {
            placePanel(pane, pane->area);
        }
        updatePanelVisibility(pane);
    }

    const auto savedOrder = layout.value(QStringLiteral("centerTabOrder"));
    auto remaining = centerOrder_;
    centerOrder_.clear();
    for (const auto& item : (savedOrder.isArray() ? savedOrder : layout.value(QStringLiteral("centerTabs"))).toArray()) {
        const auto id = item.toString();
        if (remaining.removeOne(id))
            centerOrder_.append(id);
    }
    centerOrder_.append(remaining);
    reorderCenterTabs();
    auto* active = panels_.value(layout.value(QStringLiteral("activeCenterTab")).toString());
    if (center_->indexOf(active) >= 0)
        center_->setCurrentWidget(active);
    return true;
}

}} // namespace vizkit::fluent
