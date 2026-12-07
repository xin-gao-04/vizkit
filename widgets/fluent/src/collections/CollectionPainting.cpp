#include "CollectionPainting.h"
#include "../controls/StatusColors.h"

#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentDataGrid.h>
#include <vizkit/fluent/FluentEmptyState.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentItemRoles.h>
#include <vizkit/fluent/FluentToolTip.h>
#include <vizkit/fluent/FluentScrollBar.h>
#include <vizkit/fluent/FluentTreeView.h>

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QDateTime>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QLocale>
#include <QMouseEvent>
#include <QRegion>
#include <QScrollBar>

namespace vizkit { namespace fluent { namespace detail {
namespace {

using Id = FluentIcons::Id;

FluentCellKind cellKind(const QModelIndex& index)
{
    const auto explicitKind = index.data(CellKindRole);
    if (explicitKind.isValid())
        return static_cast<FluentCellKind>(explicitKind.toInt());
    const auto type = index.data().type();
    return type == QVariant::Int || type == QVariant::UInt || type == QVariant::LongLong ||
           type == QVariant::ULongLong || type == QVariant::Double ? FluentCellKind::Number : FluentCellKind::Text;
}

QString relativeText(const QDateTime& stamp)
{
    if (!stamp.isValid())
        return {};
    const qint64 seconds = stamp.secsTo(QDateTime::currentDateTime());
    const qint64 elapsed = qAbs(seconds);
    if (elapsed < 60)
        return QCoreApplication::translate("FluentDataGrid", "Just now");
    const int amount = static_cast<int>(qMin<qint64>(elapsed / (elapsed < 3600 ? 60 : elapsed < 86400 ? 3600 : 86400),
                                                    2147483647));
    if (elapsed < 3600)
        return (seconds < 0 ? QCoreApplication::translate("FluentDataGrid", "In %1 min") :
                QCoreApplication::translate("FluentDataGrid", "%1 min ago")).arg(amount);
    if (elapsed < 86400)
        return (seconds < 0 ? QCoreApplication::translate("FluentDataGrid", "In %1 hr") :
                QCoreApplication::translate("FluentDataGrid", "%1 hr ago")).arg(amount);
    return (seconds < 0 ? QCoreApplication::translate("FluentDataGrid", "In %1 d") :
            QCoreApplication::translate("FluentDataGrid", "%1 d ago")).arg(amount);
}

QString cellText(const QModelIndex& index, FluentCellKind kind, const QLocale& locale)
{
    if (kind == FluentCellKind::RelativeTime) {
        const auto value = index.data(CellValueRole);
        const auto text = relativeText((value.isValid() ? value : index.data()).toDateTime());
        if (!text.isEmpty())
            return text;
    }
    const QVariant display = index.data();
    switch (display.type()) {
    case QVariant::UInt:
    case QVariant::ULongLong: return locale.toString(display.toULongLong());
    case QVariant::Int:
    case QVariant::LongLong: return locale.toString(display.toLongLong());
    case QVariant::Double: return locale.toString(display.toDouble(), 'g', 12);
    default: return display.toString();
    }
}

bool sameRow(const QModelIndex& first, const QModelIndex& second)
{
    return first.isValid() && second.isValid() &&
           first.row() == second.row() && first.parent() == second.parent();
}

void paintAvatar(QPainter& painter, const QRect& bounds, const QString& text, const QColor& ink, bool enabled)
{
    Draw::roundedRect(painter, bounds, T::radius(FluentRadius::Circular),
                      color(enabled ? C::BrandSubtleBackground : C::NeutralBackgroundDisabled));
    painter.setPen(ink);
    painter.setFont(T::font(FluentTextStyle::Caption2));
    painter.drawText(bounds, Qt::AlignCenter, text.left(2).toUpper());
}

} // namespace

void prepareView(QAbstractItemView* view)
{
    FluentScrollBar::installOn(view);
    view->setFrameShape(QFrame::NoFrame);
    view->setMouseTracking(true);
    view->viewport()->setMouseTracking(true);
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    const auto apply = [view] {
        view->setPalette(tokens().widgetPalette());
        view->viewport()->update();
    };
    QObject::connect(&FluentTheme::instance(), &FluentTheme::themeChanged, view, apply);
    apply();
}

void placeEmpty(QAbstractItemView* view, FluentEmptyState* empty, bool suppressed)
{
    const auto* model = view->model();
    empty->setGeometry(view->viewport()->rect());
    empty->setVisible(!suppressed && (!model || model->rowCount(view->rootIndex()) == 0));
}

QRect takeLeading(QRect& area, int width)
{
    width = qBound(0, width, area.width());
    const QRect result(area.left(), area.top(), width, area.height());
    area.adjust(width, 0, 0, 0);
    return result;
}

QRect takeTrailing(QRect& area, int width)
{
    width = qBound(0, width, area.width());
    const QRect result(area.right() - width + 1, area.top(), width, area.height());
    area.adjust(0, 0, -width, 0);
    return result;
}

void paintCheck(QPainter& painter, const QRect& bounds, Qt::CheckState state, bool enabled, FluentSize size)
{
    const int side = T::indicatorSize(size);
    const auto box = Draw::centered(bounds, QSizeF(side, side));
    const auto fill = color(state == Qt::Unchecked ? C::NeutralBackground1 :
                            enabled ? C::CompoundBrandBackground : C::NeutralBackgroundDisabled);
    const auto stroke = color(!enabled ? C::NeutralStrokeDisabled :
                              state == Qt::Unchecked ? C::NeutralStrokeAccessible : C::CompoundBrandStroke);
    Draw::roundedRect(painter, box, T::radius(FluentRadius::Small), fill, stroke);
    if (state != Qt::Unchecked)
        FluentIcons::paint(painter, box, state == Qt::Checked ? Id::Check : Id::Remove,
                           color(enabled ? C::NeutralForegroundOnBrand : C::NeutralForegroundDisabled));
}

void paintSkeleton(QPainter& painter, const QRectF& bounds, qreal radius, qreal phase)
{
    const auto base = color(C::NeutralBackground3);
    if (phase <= 0) {
        Draw::roundedRect(painter, bounds, radius, base);
        return;
    }
    const qreal width = bounds.width();
    const qreal center = bounds.left() + width * (phase * 1.7 - 0.35);
    QLinearGradient gradient(center - width * 0.35, 0, center + width * 0.35, 0);
    gradient.setColorAt(0, base);
    gradient.setColorAt(0.5, color(C::NeutralBackground1));
    gradient.setColorAt(1, base);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawRoundedRect(bounds, radius, radius);
    painter.restore();
}

void paintLeading(QPainter& painter, const QRect& bounds, const QModelIndex& index,
                  const QColor& ink, bool enabled, const QString& fallback)
{
    if (bounds.isEmpty())
        return;
    const auto avatar = index.data(AvatarTextRole).toString();
    const auto iconName = index.data(IconNameRole).toString();
    const auto decoration = index.data(Qt::DecorationRole);
    if (!avatar.isEmpty()) {
        paintAvatar(painter, bounds, avatar, ink, enabled);
    } else if (!iconName.isEmpty()) {
        FluentIcons::paint(painter, bounds, iconName, ink);
    } else if (decoration.canConvert<QIcon>() && !qvariant_cast<QIcon>(decoration).isNull()) {
        qvariant_cast<QIcon>(decoration).paint(&painter, bounds, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
    } else if (decoration.canConvert<QPixmap>() && !qvariant_cast<QPixmap>(decoration).isNull()) {
        painter.save();
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        if (!enabled)
            painter.setOpacity(0.45);
        const auto pixmap = qvariant_cast<QPixmap>(decoration);
        const auto target = Draw::centered(bounds, pixmap.size().scaled(bounds.size(), Qt::KeepAspectRatio));
        painter.drawPixmap(target, pixmap, pixmap.rect());
        painter.restore();
    } else if (!fallback.isEmpty()) {
        FluentIcons::paint(painter, bounds, fallback, ink);
    }
}

CollectionDelegate::CollectionDelegate(QAbstractItemView* view, FluentControl* state, Kind kind)
    : QStyledItemDelegate(view), view_(view), state_(state), kind_(kind),
      tip_(new FluentToolTip(view->viewport(), QString(), false))
{
    view_->viewport()->installEventFilter(this);
    connect(view->verticalScrollBar(), &QAbstractSlider::valueChanged, tip_, &FluentToolTip::hide);
    connect(view->horizontalScrollBar(), &QAbstractSlider::valueChanged, tip_, &FluentToolTip::hide);
}

void CollectionDelegate::updateInteractionRows(const QModelIndex& previous, const QModelIndex& current)
{
    auto* viewport = view_->viewport();
    if (kind_ != Kind::Grid) {
        viewport->update();
        return;
    }
    if (sameRow(previous, current))
        return;
    const auto* grid = static_cast<const FluentDataGrid*>(view_);
    const auto rowRect = [grid, viewport](const QModelIndex& index) -> QRect {
        if (!index.isValid() || index.model() != grid->model() || index.parent() != grid->rootIndex() ||
            grid->isRowHidden(index.row()))
            return {};
        const QRect row(0, grid->rowViewportPosition(index.row()), viewport->width(), grid->rowHeight(index.row()));
        return row.intersected(viewport->rect());
    };
    viewport->update(QRegion(rowRect(previous)) | rowRect(current));
}

bool CollectionDelegate::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == view_->viewport()) {
        const auto type = event->type();
        if (type == QEvent::MouseMove || type == QEvent::MouseButtonPress) {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            const auto hit = view_->indexAt(mouse->pos());
            if (hover_ != hit) {
                updateInteractionRows(hover_, hit);
                hover_ = hit;
                tip_->hide();
            }
            if (type == QEvent::MouseButtonPress && mouse->button() == Qt::LeftButton) {
                tip_->hide();
                updateInteractionRows(pressed_, hit);
                pressed_ = hit;
            }
        } else if (type == QEvent::Leave || type == QEvent::Hide ||
                   type == QEvent::MouseButtonRelease || type == QEvent::UngrabMouse) {
            if (type == QEvent::Leave || type == QEvent::Hide) {
                updateInteractionRows(hover_, {});
                hover_ = QPersistentModelIndex();
                tip_->hide();
            }
            updateInteractionRows(pressed_, {});
            pressed_ = QPersistentModelIndex();
        }
        return false;
    }
    return QStyledItemDelegate::eventFilter(watched, event);
}

QColor CollectionDelegate::rowFill(const QStyleOptionViewItem& options, const QModelIndex& index) const
{
    const bool enabled = options.state & QStyle::State_Enabled;
    const bool selected = options.state & QStyle::State_Selected;
    const bool pressed = enabled && sameRow(pressed_, index);
    const bool hover = enabled && ((options.state & QStyle::State_MouseOver) || sameRow(hover_, index));
    if (kind_ == Kind::Tree) {
        const auto appearance = static_cast<const FluentTreeView*>(view_)->appearance();
        if (appearance == FluentTreeView::Appearance::Transparent && !pressed && !hover)
            return selected ? color(C::BrandSubtleBackground) : QColor();
        if (appearance == FluentTreeView::Appearance::SubtleAlpha && (selected || pressed || hover)) {
            const auto base = color(pressed ? C::NeutralBackground1Pressed :
                                    selected ? C::NeutralBackground1Selected : C::NeutralBackground1Hover);
            return Draw::mix(color(C::NeutralBackground1), base, 0.65);
        }
    }
    if (selected)
        return color(enabled ? pressed ? C::NeutralBackground1Pressed : C::NeutralBackground1Selected :
                     C::NeutralBackgroundDisabled);
    if (pressed || hover)
        return color(pressed ? C::SubtleBackgroundPressed : C::SubtleBackgroundHover);
    return {};
}

bool CollectionDelegate::hasCheck(const QModelIndex& index) const
{
    return checkBoxes && index.data(Qt::CheckStateRole).isValid() &&
           (index.flags() & Qt::ItemIsUserCheckable);
}

QRect CollectionDelegate::contentRect(const QStyleOptionViewItem& options, const QModelIndex& index, QPainter* painter) const
{
    QRect text = options.rect.adjusted(controlPadding(size), 0, -controlPadding(size), 0);
    const bool enabled = options.state & QStyle::State_Enabled;
    const auto secondary = color(enabled ? C::NeutralForeground2 : C::NeutralForegroundDisabled);
    const auto visual = [&options](const QRect& rect) { return QStyle::visualRect(options.direction, options.rect, rect); };
    if (hasCheck(index)) {
        const auto box = takeLeading(text, T::indicatorSize(size));
        if (painter)
            paintCheck(*painter, visual(box), static_cast<Qt::CheckState>(index.data(Qt::CheckStateRole).toInt()), enabled, size);
        takeLeading(text, space(S::Sn));
    }
    const auto avatar = index.data(AvatarTextRole).toString();
    const bool gridAvatar = kind_ == Kind::Grid && cellKind(index) == FluentCellKind::Avatar;
    const bool treeIcon = kind_ == Kind::Tree && index.column() == 0;
    if (treeIcon || gridAvatar || !avatar.isEmpty() || index.data(IconNameRole).isValid() ||
        index.data(Qt::DecorationRole).isValid()) {
        const int iconSize = !avatar.isEmpty() || gridAvatar ? T::indicatorSize(size) + space(S::Xs) : T::iconSize(size);
        const auto slot = takeLeading(text, iconSize);
        if (painter) {
            const auto bounds = Draw::centered(visual(slot), QSizeF(qMin(slot.width(), iconSize), iconSize)).toRect();
            auto fallback = QString();
            if (treeIcon)
                fallback = FluentIcons::name(index.model()->hasChildren(index) ? Id::Folder : Id::File);
            if (gridAvatar && avatar.isEmpty() && !index.data(IconNameRole).isValid() && !index.data(Qt::DecorationRole).isValid())
                paintAvatar(*painter, bounds, index.data().toString(), secondary, enabled);
            else
                paintLeading(*painter, bounds, index, secondary, enabled, fallback);
        }
        takeLeading(text, space(S::Sn));
    }
    if (kind_ != Kind::Tree)
        return visual(text);
    const auto badge = index.data(CountRole).toString();
    const auto aside = index.data(AsideTextRole).toString();
    const auto caption = T::font(FluentTextStyle::Caption1);
    const QFontMetrics metrics(caption);
    if (!badge.isEmpty()) {
        const auto area = takeTrailing(text, qMin(text.width() / 3, metrics.horizontalAdvance(badge) + 2 * space(S::S)));
        takeTrailing(text, space(S::Xs));
        if (painter && !area.isEmpty()) {
            const int height = metrics.height() + space(S::Xxs);
            const auto bounds = Draw::centered(visual(area), QSizeF(area.width(), height));
            Draw::roundedRect(*painter, bounds, T::radius(FluentRadius::Circular), color(C::NeutralBackground3));
            painter->setFont(caption);
            painter->setPen(secondary);
            painter->drawText(bounds, Qt::AlignCenter, Draw::elide(metrics, badge, bounds.width() - space(S::S)));
        }
    }
    if (!aside.isEmpty()) {
        const auto area = takeTrailing(text, qMin(text.width() / 2, metrics.horizontalAdvance(aside)));
        takeTrailing(text, space(S::Sn));
        if (painter && !area.isEmpty()) {
            painter->setPen(secondary);
            painter->setFont(caption);
            painter->drawText(visual(area), Qt::AlignCenter, Draw::elide(metrics, aside, area.width()));
        }
    }
    return visual(text);
}

void CollectionDelegate::paintBackground(QPainter& p, const QStyleOptionViewItem& options, const QModelIndex& index) const
{
    if (kind_ != Kind::Tree) {
        const auto fill = rowFill(options, index);
        if (fill.isValid()) {
            if (kind_ == Kind::Grid)
                p.fillRect(options.rect, fill);
            else
                Draw::roundedRect(p, options.rect.adjusted(space(S::Xxs), 0, -space(S::Xxs), 0), controlRadius(), fill);
        }
    }
    if (dividers && index.row() + 1 < index.model()->rowCount(index.parent())) {
        const int stroke = T::stroke(FluentStroke::Thin);
        p.fillRect(options.rect.left(), options.rect.bottom() + 1 - stroke, options.rect.width(),
                   stroke, color(C::NeutralStroke2));
    }
}

void CollectionDelegate::paintFocus(QPainter& p, const QStyleOptionViewItem& options) const
{
    if ((options.state & QStyle::State_HasFocus) && state_->focusVisible() && kind_ != Kind::Tree) {
        const int inset = T::stroke(FluentStroke::Thick);
        Draw::focusRing(p, options.rect.adjusted(inset, inset, -inset, -inset), controlRadius(), tokens());
    }
}

void CollectionDelegate::paint(QPainter* painter, const QStyleOptionViewItem& options, const QModelIndex& index) const
{
    QPainter& p = *painter;
    p.save();
    p.setClipRect(options.rect, Qt::IntersectClip);
    paintBackground(p, options, index);
    const bool enabled = options.state & QStyle::State_Enabled;
    const auto ink = color(enabled ? C::NeutralForeground1 : C::NeutralForegroundDisabled);
    const auto text = contentRect(options, index, &p);
    const auto kind = kind_ == Kind::Grid ? cellKind(index) : FluentCellKind::Text;
    const auto primary = cellText(index, kind, options.locale);
    const auto secondary = index.data(SecondaryTextRole).toString();
    const auto font = controlFont(size);
    const auto caption = T::font(FluentTextStyle::Caption2);
    const QFontMetrics metrics(font);
    if (index.data(LoadingRole).toBool()) {
        if (paintedLoading)
            *paintedLoading = true;
        const int side = T::iconSize(size);
        QRect slot = text;
        const auto arc = Draw::centered(takeLeading(slot, side), QSizeF(side, side));
        busyArc(p, arc, color(C::BrandForeground1), T::stroke(FluentStroke::Thick), busyPhase);
        slot.adjust(space(S::Sn), 0, 0, 0);
        p.setFont(font);
        p.setPen(ink);
        p.drawText(slot, Qt::AlignLeading | Qt::AlignVCenter, Draw::elide(metrics, primary, slot.width()));
    } else if (kind == FluentCellKind::Progress) {
        const QVariant value = index.data(CellValueRole);
        const int percent = qBound(0, (value.isValid() ? value : index.data()).toInt(), 100);
        const QString label = options.locale.toString(percent) + QLatin1Char('%');
        QRect track = text;
        const auto labelArea = takeTrailing(track, metrics.horizontalAdvance(label));
        takeTrailing(track, space(S::Sn));
        const auto line = Draw::centered(track, QSizeF(track.width(), T::progressThickness(size)));
        Draw::roundedRect(p, line, controlRadius(), color(C::NeutralBackground4));
        auto filled = line;
        filled.setWidth(line.width() * percent / 100.0);
        Draw::roundedRect(p, filled, controlRadius(), color(enabled ? C::BrandBackground : C::NeutralStrokeDisabled));
        p.setFont(font);
        p.setPen(ink);
        p.drawText(labelArea, Qt::AlignCenter, label);
    } else if (kind == FluentCellKind::Status) {
        const auto status = static_cast<FluentStatus>(index.data(StatusRole).toInt());
        const QFontMetrics badgeMetrics(caption);
        const int padding = 2 * space(S::Sn);
        const int width = qMin(text.width(), badgeMetrics.horizontalAdvance(primary) + padding);
        QRect logical = QStyle::visualRect(options.direction, options.rect, text);
        const auto slot = QStyle::visualRect(options.direction, options.rect, takeLeading(logical, width));
        const auto badge = Draw::centered(slot, QSizeF(width, badgeMetrics.height() + space(S::Xs)));
        Draw::roundedRect(p, badge, T::radius(FluentRadius::Circular),
                          color(enabled ? statusTint(status) : C::NeutralBackgroundDisabled));
        p.setFont(caption);
        p.setPen(enabled ? color(statusInk(status)) : ink);
        p.drawText(badge, Qt::AlignCenter, Draw::elide(badgeMetrics, primary, width - padding));
    } else {
        auto alignment = static_cast<Qt::Alignment>(index.data(Qt::TextAlignmentRole).toInt());
        if (!(alignment & Qt::AlignHorizontal_Mask))
            alignment |= kind == FluentCellKind::Number ? Qt::AlignRight : Qt::AlignLeading;
        alignment |= Qt::AlignVCenter;
        p.setLayoutDirection(options.direction);
        p.setFont(font);
        p.setPen(ink);
        QRect main = text;
        if (!secondary.isEmpty()) {
            const QFontMetrics small(caption);
            const int height = metrics.height() + small.height();
            main.setTop(text.top() + (text.height() - height) / 2);
            main.setHeight(metrics.height());
            const QRect sub(text.left(), main.bottom() + 1, text.width(), small.height());
            p.setFont(caption);
            p.setPen(color(enabled ? C::NeutralForeground2 : C::NeutralForegroundDisabled));
            p.drawText(sub, alignment, Draw::elide(small, secondary, sub.width()));
            p.setFont(font);
            p.setPen(ink);
        }
        p.drawText(main, alignment, Draw::elide(metrics, primary, main.width()));
    }
    paintFocus(p, options);
    p.restore();
}

QSize CollectionDelegate::sizeHint(const QStyleOptionViewItem&, const QModelIndex& index) const
{
    const QFontMetrics metrics(controlFont(size));
    const auto secondary = index.data(SecondaryTextRole).toString();
    const int doubleLine = secondary.isEmpty() ? 0 :
        metrics.height() + QFontMetrics(T::font(FluentTextStyle::Caption2)).height() + space(S::Xs);
    return QSize(metrics.horizontalAdvance(index.data().toString()) + 2 * controlPadding(size),
                 qMax(T::controlHeight(size), doubleLine));
}

bool CollectionDelegate::editorEvent(QEvent* event, QAbstractItemModel* model,
                                     const QStyleOptionViewItem& options, const QModelIndex& index)
{
    if (!hasCheck(index) || !(index.flags() & Qt::ItemIsEnabled) || !(options.state & QStyle::State_Enabled))
        return false;
    if (event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key != Qt::Key_Space && key != Qt::Key_Select)
            return false;
    } else {
        if (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::MouseButtonRelease &&
            event->type() != QEvent::MouseButtonDblClick)
            return false;
        const auto* mouse = static_cast<QMouseEvent*>(event);
        QRect area = options.rect.adjusted(controlPadding(size), 0, -controlPadding(size), 0);
        const auto hit = QStyle::visualRect(options.direction, options.rect, takeLeading(area, T::indicatorSize(size)));
        if (mouse->button() != Qt::LeftButton || !hit.contains(mouse->pos()))
            return false;
        if (event->type() != QEvent::MouseButtonRelease)
            return true;
    }
    const int state = index.data(Qt::CheckStateRole).toInt();
    const int next = index.flags() & Qt::ItemIsUserTristate ? (state + 1) % 3 :
                     state == Qt::Checked ? Qt::Unchecked : Qt::Checked;
    return model->setData(index, next, Qt::CheckStateRole);
}

bool CollectionDelegate::helpEvent(QHelpEvent* event, QAbstractItemView*, const QStyleOptionViewItem& options,
                                   const QModelIndex& index)
{
    if (!event || event->type() != QEvent::ToolTip)
        return false;
    auto text = index.data(Qt::ToolTipRole).toString();
    const auto kind = kind_ == Kind::Grid ? cellKind(index) : FluentCellKind::Text;
    const auto primary = cellText(index, kind, options.locale);
    const auto secondary = index.data(SecondaryTextRole).toString();
    const int width = contentRect(options, index).width() - (kind == FluentCellKind::Status ? 2 * space(S::Sn) : 0);
    if (text.isEmpty() && (QFontMetrics(controlFont(size)).horizontalAdvance(primary) > width ||
        QFontMetrics(T::font(FluentTextStyle::Caption2)).horizontalAdvance(secondary) > width))
        text = secondary.isEmpty() ? primary : primary + QLatin1Char('\n') + secondary;
    tip_->setText(text);
    if (text.isEmpty())
        return false;
    tip_->showNear(options.rect);
    return true;
}

}}} // namespace vizkit::fluent::detail
