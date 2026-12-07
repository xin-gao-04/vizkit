#include <vizkit/fluent/FluentListView.h>
#include <vizkit/fluent/FluentTreeView.h>
#include <vizkit/fluent/FluentAnimation.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentEmptyState.h>
#include <vizkit/fluent/FluentIcons.h>

#include "CollectionPainting.h"
#include <QPaintEvent>
#include <QProxyStyle>

namespace vizkit { namespace fluent {
using namespace detail;

FluentListView::FluentListView(QWidget* parent)
    : QListView(parent), control_(new FluentControl(this, viewport())),
      delegate_(new CollectionDelegate(this, control_, CollectionDelegate::Kind::List)),
      empty_(new FluentEmptyState(viewport()))
{
    prepareView(this);
    setItemDelegate(delegate_);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setResizeMode(QListView::Adjust);
    setSelectionRectVisible(false);
    empty_->setTitle(tr("No items to show"));
}

void FluentListView::setModel(QAbstractItemModel* model)
{
    QListView::setModel(model);
    placeEmpty(this, empty_);
}

void FluentListView::setControlSize(FluentSize value)
{
    if (size_ == value)
        return;
    size_ = delegate_->size = value;
    doItemsLayout();
    viewport()->update();
    emit controlSizeChanged(value);
}

void FluentListView::setDividersVisible(bool value)
{
    if (dividers_ == value)
        return;
    dividers_ = delegate_->dividers = value;
    viewport()->update();
    emit dividersVisibleChanged(value);
}

void FluentListView::paintEvent(QPaintEvent* event)
{
    placeEmpty(this, empty_);
    QListView::paintEvent(event);
}

void FluentListView::resizeEvent(QResizeEvent* event)
{
    QListView::resizeEvent(event);
    placeEmpty(this, empty_);
}

namespace {

// Let QTreeView lay out branches, cells and inline editors with its own algorithms.
class TreeStyle final : public QProxyStyle
{
public:
    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                       const QWidget* widget) const override
    {
        if (element != PE_PanelItemViewRow)
            QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

} // namespace

FluentTreeView::FluentTreeView(QWidget* parent)
    : QTreeView(parent), control_(new FluentControl(this, viewport())),
      delegate_(new CollectionDelegate(this, control_, CollectionDelegate::Kind::Tree)),
      branch_(new FluentAnimation(this)), busy_(new FluentAnimation(this))
{
    auto* treeStyle = new TreeStyle;
    treeStyle->setParent(this);
    setStyle(treeStyle);
    prepareView(this);
    setItemDelegate(delegate_);
    setHeaderHidden(true);
    setIndentation(space(S::Xl));
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    delegate_->paintedLoading = &paintedLoading_;
    connect(this, &QTreeView::expanded, this, [this](const QModelIndex& index) { animateBranch(index, true); });
    connect(this, &QTreeView::collapsed, this, [this](const QModelIndex& index) { animateBranch(index, false); });
    connect(branch_, &FluentAnimation::valueChanged, this, [this] {
        const auto line = visualRect(animatedIndex_);
        if (line.isValid())
            viewport()->update(QRect(0, line.top(), viewport()->width(), line.height()));
    });
    connect(busy_, &FluentAnimation::valueChanged, this, [this](qreal phase) {
        delegate_->busyPhase = phase;
        viewport()->update();
    });
    connect(&FluentTheme::instance(), &FluentTheme::reduceMotionChanged, this, &FluentTreeView::syncBusyAnimation);
}

void FluentTreeView::setControlSize(FluentSize value)
{
    if (size_ == value)
        return;
    size_ = delegate_->size = value;
    setIndentation(T::iconSize(value) + space(S::S));
    doItemsLayout();
    viewport()->update();
    emit controlSizeChanged(value);
}

void FluentTreeView::setAppearance(Appearance value)
{
    if (appearance_ == value)
        return;
    appearance_ = value;
    viewport()->update();
    emit appearanceChanged(value);
}

void FluentTreeView::setIndentGuidesVisible(bool value)
{
    if (guides_ == value)
        return;
    guides_ = value;
    viewport()->update();
    emit indentGuidesVisibleChanged(value);
}

void FluentTreeView::setCheckBoxesVisible(bool value)
{
    if (checks_ == value)
        return;
    checks_ = delegate_->checkBoxes = value;
    viewport()->update();
    emit checkBoxesVisibleChanged(value);
}

void FluentTreeView::animateBranch(const QModelIndex& index, bool expanded)
{
    const qreal previous = animatedIndex_ == index && branch_->isRunning() ?
        branch_->value() : (expanded ? 0.0 : 90.0);
    const auto old = visualRect(animatedIndex_);
    if (old.isValid())
        viewport()->update(QRect(0, old.top(), viewport()->width(), old.height()));
    animatedIndex_ = index;
    branch_->transition(previous, expanded ? 90.0 : 0.0, FluentMotion::Fast);
}

void FluentTreeView::drawBranches(QPainter* painter, const QRect& bounds, const QModelIndex& index) const
{
    const int step = indentation();
    if (step <= 0 || bounds.isEmpty())
        return;
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    const int center = rtl ? bounds.left() + step / 2 : bounds.right() - step / 2;
    if (guides_) {
        const auto line = Draw::mix(color(C::NeutralBackground1), color(C::NeutralStroke2), 0.55);
        const int stroke = T::stroke(FluentStroke::Thin);
        if (rtl) {
            for (int x = center + step; x <= bounds.right(); x += step)
                painter->fillRect(x, bounds.top(), stroke, bounds.height(), line);
        } else {
            for (int x = center - step; x >= bounds.left(); x -= step)
                painter->fillRect(x, bounds.top(), stroke, bounds.height(), line);
        }
    }
    if ((index.flags() & Qt::ItemNeverHasChildren) || !model()->hasChildren(index))
        return;
    const bool enabled = isEnabled() && (index.flags() & Qt::ItemIsEnabled);
    const auto ink = color(enabled ? C::NeutralForeground2 : C::NeutralForegroundDisabled);
    const int side = qMin(step, T::iconSize(size_));
    const qreal angle = animatedIndex_ == index && branch_->isRunning() ? branch_->value() :
                        isExpanded(index) ? 90.0 : 0.0;
    painter->save();
    painter->translate(center, bounds.center().y());
    painter->rotate(rtl ? 180.0 - angle : angle);
    FluentIcons::paint(*painter, QRectF(-side / 2.0, -side / 2.0, side, side), FluentIcons::Id::ChevronRight, ink);
    painter->restore();
}

void FluentTreeView::drawRow(QPainter* painter, const QStyleOptionViewItem& options, const QModelIndex& index) const
{
    QStyleOptionViewItem state(options);
    const bool selected = selectionModel() && selectionModel()->isSelected(index);
    if (selected)
        state.state |= QStyle::State_Selected;
    if (!(index.flags() & Qt::ItemIsEnabled))
        state.state &= ~QStyle::State_Enabled;
    const int gap = space(S::Xxs);
    const QRect row(gap, options.rect.top(), viewport()->width() - gap * 2, options.rect.height());
    const auto fill = delegate_->rowFill(state, index);
    if (fill.isValid())
        Draw::roundedRect(*painter, row, controlRadius(), fill);
    if (selected) {
        const int width = T::stroke(FluentStroke::Thicker);
        const int height = row.height() - 2 * space(S::S);
        const auto bar = QStyle::visualRect(layoutDirection(), row, QRect(row.left() + gap, row.top() + space(S::S), width, height));
        Draw::roundedRect(*painter, bar, T::radius(FluentRadius::Small),
                          color(state.state & QStyle::State_Enabled ? C::BrandForeground1 : C::NeutralStrokeDisabled));
    }
    QTreeView::drawRow(painter, options, index);
    if (currentIndex().isValid() && currentIndex().sibling(currentIndex().row(), index.column()) == index &&
        control_->focusVisible()) {
        const int inset = T::stroke(FluentStroke::Thick);
        Draw::focusRing(*painter, row.adjusted(inset, inset, -inset, -inset), controlRadius(), tokens());
    }
}

void FluentTreeView::paintEvent(QPaintEvent* event)
{
    // A full paint can determine when the last visible busy row has left.
    if (event->region().contains(viewport()->rect()))
        paintedLoading_ = false;
    QTreeView::paintEvent(event);
    syncBusyAnimation();
}

void FluentTreeView::showEvent(QShowEvent* event)
{
    QTreeView::showEvent(event);
    syncBusyAnimation();
}

void FluentTreeView::hideEvent(QHideEvent* event)
{
    busy_->stop();
    QTreeView::hideEvent(event);
}

void FluentTreeView::syncBusyAnimation()
{
    if (isVisible() && paintedLoading_ && !FluentTheme::instance().reduceMotion()) {
        if (!busy_->isRunning())
            busy_->repeat(T::busyCycleDuration());
    } else {
        busy_->stop();
        delegate_->busyPhase = 0;
    }
}

}} // namespace vizkit::fluent
