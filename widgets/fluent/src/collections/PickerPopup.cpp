#include "PickerPopup.h"
#include "CollectionPainting.h"

#include <vizkit/fluent/FluentAnimation.h>
#include <vizkit/fluent/FluentAutoComplete.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentItemRoles.h>
#include <vizkit/fluent/FluentPopupSurface.h>

#include <QListView>
#include <QTextLayout>
#include <QVBoxLayout>
#include <algorithm>

namespace vizkit { namespace fluent { namespace detail {
namespace {

constexpr int visibleOptions = 8;
using Id = FluentIcons::Id;

void emphasizedText(QPainter& p, const QRect& bounds, const QFont& font, const QColor& ink,
                    const QString& text, const QString& query, bool enabled, Qt::LayoutDirection direction)
{
    const QString elided = Draw::elide(QFontMetrics(font), text, bounds.width());
    if (bounds.isEmpty() || elided.isEmpty())
        return;
    p.setFont(font);
    p.setPen(ink);
    const auto matches = FluentAutoComplete::matchRanges(text, query);
    if (matches.isEmpty()) {
        p.drawText(bounds, Qt::AlignLeading | Qt::AlignVCenter, elided);
        return;
    }
    QTextLayout layout(elided, font);
    QTextOption option;
    option.setTextDirection(direction);
    option.setAlignment(Qt::AlignLeading);
    layout.setTextOption(option);
    QVector<QTextLayout::FormatRange> formats;
    const int visibleLength = elided.endsWith(QChar(0x2026)) ? elided.size() - 1 : elided.size();
    for (const auto& match : matches) {
        if (match.first >= visibleLength)
            break;
        QTextLayout::FormatRange range;
        range.start = match.first;
        range.length = qMin(match.second, visibleLength - match.first);
        range.format.setFontWeight(QFont::DemiBold);
        if (enabled)
            range.format.setForeground(color(C::BrandForeground1));
        formats.append(range);
    }
    layout.setFormats(formats);
    layout.beginLayout();
    auto line = layout.createLine();
    if (line.isValid())
        line.setLineWidth(bounds.width());
    layout.endLayout();
    p.save();
    p.setClipRect(bounds, Qt::IntersectClip);
    if (line.isValid())
        layout.draw(&p, QPointF(bounds.left(), bounds.top() + (bounds.height() - line.height()) / 2));
    p.restore();
}

class PickerDelegate final : public QStyledItemDelegate
{
public:
    PickerDelegate(PickerPopup* popup, QObject* parent) : QStyledItemDelegate(parent), popup_(popup) {}

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex& index) const override
    {
        const auto& row = popup_->row(index.row());
        const auto size = popup_->controlSize();
        if (row.kind == PickerPopup::RowKind::Group)
            return QSize(0, T::controlHeight(FluentSize::Small));
        const auto detail = row.index.data(SecondaryTextRole).toString();
        const int twoLine = detail.isEmpty() ? 0 : QFontMetrics(controlFont(size)).height() +
            T::typography(FluentTextStyle::Caption2).lineHeight + space(S::Xs);
        return QSize(0, qMax(T::controlHeight(size), twoLine));
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& options, const QModelIndex& index) const override
    {
        auto& p = *painter;
        p.save();
        p.setLayoutDirection(options.direction);
        p.setClipRect(options.rect, Qt::IntersectClip);
        const auto& row = popup_->row(index.row());
        const auto size = popup_->controlSize();
        const int pad = controlPadding(size);
        QRect text = options.rect.adjusted(pad, 0, -pad, 0);
        const auto visual = [&options](const QRect& rect) { return QStyle::visualRect(options.direction, options.rect, rect); };
        const auto muted = color(C::NeutralForeground2);
        if (row.kind == PickerPopup::RowKind::Group) {
            const auto font = T::font(FluentTextStyle::Caption1);
            if (index.row() > 0)
                p.fillRect(text.left(), text.top(), text.width(), T::stroke(FluentStroke::Thin), color(C::NeutralStroke2));
            emphasizedText(p, visual(text), font, muted, row.label, {}, true, options.direction);
        } else if (row.kind != PickerPopup::RowKind::Option) {
            if (row.kind == PickerPopup::RowKind::Loading) {
                const int side = T::iconSize(size);
                const auto slot = visual(takeLeading(text, side));
                busyArc(p, Draw::centered(slot, QSizeF(side, side)), color(C::BrandForeground1),
                        T::stroke(FluentStroke::Thick), popup_->busyPhase());
                takeLeading(text, space(S::Sn));
            }
            emphasizedText(p, visual(text), controlFont(size), muted, row.label, {}, true, options.direction);
        } else {
            const bool enabled = popup_->flags(index) & Qt::ItemIsEnabled;
            const bool chosen = popup_->selected(row.index);
            const bool active = options.state & (QStyle::State_Selected | QStyle::State_MouseOver);
            if (enabled && (active || chosen)) {
                Draw::roundedRect(p, options.rect, controlRadius(),
                                  color(active ? C::SubtleBackgroundHover : C::NeutralBackground1Selected));
            }
            const auto ink = color(enabled ? C::NeutralForeground1 : C::NeutralForegroundDisabled);
            if (popup_->multi()) {
                const auto check = visual(takeLeading(text, T::indicatorSize(size)));
                paintCheck(p, check, chosen ? Qt::Checked : Qt::Unchecked, enabled, size);
                takeLeading(text, space(S::Sn));
            } else if (chosen) {
                const int side = T::iconSize(size);
                const auto slot = visual(takeTrailing(text, side));
                FluentIcons::paint(p, Draw::centered(slot, QSizeF(side, side)), Id::Check, color(C::BrandForeground1));
                takeTrailing(text, space(S::Sn));
            }
            if (row.index.data(IconNameRole).isValid() || row.index.data(Qt::DecorationRole).isValid() ||
                row.index.data(AvatarTextRole).isValid()) {
                const int side = T::iconSize(size);
                const auto slot = visual(takeLeading(text, side));
                paintLeading(p, Draw::centered(slot, QSizeF(side, side)).toRect(), row.index, ink, enabled);
                takeLeading(text, space(S::Sn));
            }
            text = visual(text);
            const auto font = controlFont(size);
            const auto secondary = row.index.data(SecondaryTextRole).toString();
            QRect primary = text;
            if (!secondary.isEmpty()) {
                const auto caption = T::font(FluentTextStyle::Caption2);
                const int mainHeight = QFontMetrics(font).height();
                const int subHeight = QFontMetrics(caption).height();
                primary.setTop(text.top() + (text.height() - mainHeight - subHeight) / 2);
                primary.setHeight(mainHeight);
                const QRect lower(text.left(), primary.bottom() + 1, text.width(), subHeight);
                emphasizedText(p, lower, caption, enabled ? muted : ink, secondary, popup_->query(), enabled, options.direction);
            }
            emphasizedText(p, primary, font, ink, row.label, popup_->query(), enabled, options.direction);
        }
        p.restore();
    }

private:
    PickerPopup* popup_;
};

} // namespace

PickerPopup::PickerPopup(QWidget* owner)
    : QAbstractListModel(owner), owner_(owner),
      surface_(new FluentPopupSurface(owner, FluentPopupSurface::FocusMode::KeepAnchorFocus)),
      list_(new QListView(surface_)), animation_(new FluentAnimation(this))
{
    list_->setObjectName(QStringLiteral("fluent-picker-options"));
    list_->setAccessibleName(tr("Available options"));
    list_->setFocusPolicy(Qt::NoFocus);
    list_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    prepareView(list_);
    list_->viewport()->setAutoFillBackground(false);
    auto* layout = new QVBoxLayout(surface_);
    const int pad = space(S::Xs);
    layout->setContentsMargins(pad, pad, pad, pad);
    layout->addWidget(list_);
    list_->setItemDelegate(new PickerDelegate(this, list_));
    list_->setModel(this);
    connect(list_, &QListView::clicked, this, &PickerPopup::activate);
    connect(surface_, &FluentPopupSurface::dismissed, this, [this] {
        syncBusy();
        if (visibilityUpdated)
            visibilityUpdated(false);
    });
    connect(animation_, &FluentAnimation::valueChanged, list_->viewport(), qOverload<>(&QWidget::update));
    connect(&FluentTheme::instance(), &FluentTheme::reduceMotionChanged, this, &PickerPopup::syncBusy);
    setSource(nullptr);
}

PickerPopup::~PickerPopup()
{
    if (source_)
        disconnect(source_, nullptr, this, nullptr);
    if (surface_) {
        disconnect(surface_, nullptr, this, nullptr);
        delete surface_.data();
    }
}

bool PickerPopup::isOption(const QModelIndex& index) const
{
    const auto flags = index.flags();
    return index.isValid() && index.model() == source_ && !index.parent().isValid() && index.column() == 0 &&
           (flags & Qt::ItemIsEnabled) && (flags & Qt::ItemIsSelectable);
}

void PickerPopup::setSource(QAbstractItemModel* value)
{
    if (!value)
        value = &items_;
    if (source_ == value || value == this)
        return;
    if (source_)
        disconnect(source_, nullptr, this, nullptr);
    source_ = value;
    connect(value, &QAbstractItemModel::dataChanged, this, &PickerPopup::refreshSource);
    connect(value, &QAbstractItemModel::rowsInserted, this, &PickerPopup::refreshSource);
    connect(value, &QAbstractItemModel::rowsRemoved, this, &PickerPopup::refreshSource);
    connect(value, &QAbstractItemModel::rowsMoved, this, &PickerPopup::refreshSource);
    connect(value, &QAbstractItemModel::columnsInserted, this, &PickerPopup::refreshSource);
    connect(value, &QAbstractItemModel::columnsRemoved, this, &PickerPopup::refreshSource);
    connect(value, &QAbstractItemModel::columnsMoved, this, &PickerPopup::refreshSource);
    connect(value, &QAbstractItemModel::layoutChanged, this, &PickerPopup::refreshSource);
    connect(value, &QAbstractItemModel::modelReset, this, &PickerPopup::refreshSource);
    if (value != &items_)
        connect(value, &QObject::destroyed, this, [this] { setSource(nullptr); });
    selected_.clear();
    refreshSource();
    if (sourceUpdated)
        sourceUpdated(value);
}

void PickerPopup::setItems(const QStringList& items)
{
    items_.clear();
    items_.setColumnCount(1);
    QList<QStandardItem*> rows;
    for (const auto& text : items)
        rows.append(new QStandardItem(text));
    items_.invisibleRootItem()->appendRows(rows);
    setSource(nullptr);
}

int PickerPopup::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : rows_.size();
}

QVariant PickerPopup::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= rows_.size())
        return {};
    const auto& item = row(index.row());
    if (role == Qt::DisplayRole || role == Qt::AccessibleTextRole)
        return item.label;
    if (role == Qt::CheckStateRole && multi_ && item.kind == RowKind::Option)
        return selected(item.index) ? Qt::Checked : Qt::Unchecked;
    if (role == Qt::AccessibleDescriptionRole)
        return item.index.data(SecondaryTextRole);
    return item.index.data(role);
}

Qt::ItemFlags PickerPopup::flags(const QModelIndex& index) const
{
    if (!index.isValid() || index.row() >= rows_.size() || !isOption(row(index.row()).index))
        return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | (multi_ ? Qt::ItemIsUserCheckable : Qt::NoItemFlags);
}

QModelIndexList PickerPopup::selected() const
{
    QModelIndexList result;
    for (const auto& index : selected_) {
        if (index.isValid())
            result.append(index);
    }
    return result;
}

bool PickerPopup::selected(const QModelIndex& index) const
{
    return std::find(selected_.begin(), selected_.end(), index) != selected_.end();
}

int PickerPopup::currentRow() const
{
    return selected_.empty() ? -1 : selected_.front().row();
}

QString PickerPopup::currentText() const
{
    return selected_.empty() ? QString() : selected_.front().data().toString();
}

void PickerPopup::setSelected(const QModelIndexList& values)
{
    std::vector<QPersistentModelIndex> next;
    for (const auto& index : values) {
        if (!isOption(index) || std::find(next.begin(), next.end(), index) != next.end())
            continue;
        next.emplace_back(index);
        if (!multi_)
            break;
    }
    if (next == selected_)
        return;
    selected_ = next;
    list_->viewport()->update();
    if (selectionUpdated)
        selectionUpdated();
}

void PickerPopup::setMulti(bool value)
{
    multi_ = value;
    if (!value && selected_.size() > 1)
        setSelected({selected_.front()});
    list_->viewport()->update();
}

void PickerPopup::refreshSource()
{
    auto valid = selected();
    setSelected(valid);
    if (visible())
        rebuild(false, true);
    if (selectionUpdated)
        selectionUpdated();
}

bool PickerPopup::visible() const { return surface_->isVisible(); }

void PickerPopup::setControlSize(FluentSize value)
{
    size_ = value;
    if (visible()) {
        list_->doItemsLayout();
        layoutPopup();
    }
}

void PickerPopup::setLoading(bool value)
{
    loading_ = value;
    if (visible())
        rebuild(true, false);
    syncBusy();
}

qreal PickerPopup::busyPhase() const
{
    return animation_->isRunning() ? animation_->value() : 0;
}

void PickerPopup::syncBusy()
{
    if (loading_ && visible() && !FluentTheme::instance().reduceMotion()) {
        if (!animation_->isRunning())
            animation_->repeat(T::busyCycleDuration());
    } else {
        animation_->stop();
    }
    list_->viewport()->update();
}

void PickerPopup::present(const QString& query, bool preferSelection)
{
    if (!owner_->isEnabled() || !owner_->isVisible())
        return;
    const bool wasVisible = visible();
    query_ = query.trimmed();
    rebuild(preferSelection, false);
    if (visible() && !wasVisible && visibilityUpdated)
        visibilityUpdated(true);
    syncBusy();
}

void PickerPopup::dismiss() { surface_->hide(); }

void PickerPopup::rebuild(bool preferSelection, bool retainHighlight)
{
    const auto current = list_->currentIndex();
    const QPersistentModelIndex highlighted = retainHighlight && current.isValid() ?
        row(current.row()).index : QPersistentModelIndex();
    beginResetModel();
    rows_.clear();
    if (loading_) {
        rows_.append(Row{{}, tr("Loading options…"), RowKind::Loading});
    } else if (source_) {
        const int count = source_->rowCount();
        rows_.reserve(count);
        QString group;
        for (int offset = 0; offset < count; ++offset) {
            const auto item = source_->index(offset, 0);
            if (!item.isValid())
                continue;
            const auto label = item.data().toString();
            if (!query_.isEmpty() && !label.contains(query_, Qt::CaseInsensitive) &&
                !item.data(SecondaryTextRole).toString().contains(query_, Qt::CaseInsensitive))
                continue;
            const auto nextGroup = item.data(GroupRole).toString();
            if (group != nextGroup && !nextGroup.isEmpty())
                rows_.append(Row{{}, nextGroup, RowKind::Group});
            group = nextGroup;
            rows_.append(Row{QPersistentModelIndex(item), label, RowKind::Option});
        }
    }
    if (rows_.isEmpty())
        rows_.append(Row{{}, tr("No matches"), RowKind::Empty});
    endResetModel();
    int target = -1;
    for (int i = 0; i < rows_.size(); ++i) {
        const auto item = rows_.at(i).index;
        if (!isOption(item))
            continue;
        if (target < 0)
            target = i;
        if ((highlighted.isValid() && highlighted == item) ||
            (!highlighted.isValid() && preferSelection && selected(item))) {
            target = i;
            break;
        }
    }
    layoutPopup();
    if (target >= 0)
        list_->setCurrentIndex(index(target, 0));
}

void PickerPopup::layoutPopup()
{
    const auto* delegate = list_->itemDelegate();
    int height = 0;
    const int count = qMin(visibleOptions, rows_.size());
    for (int offset = 0; offset < count; ++offset)
        height += delegate->sizeHint(QStyleOptionViewItem(), index(offset, 0)).height();
    const int pad = space(S::Xs);
    const auto margins = surface_->contentsMargins();
    const int width = qMax(owner_->width(), T::minimumFieldWidth() + 2 * controlPadding(size_));
    surface_->setFixedSize(width + margins.left() + margins.right(),
                           height + 2 * pad + margins.top() + margins.bottom());
    surface_->setLayoutDirection(owner_->layoutDirection());
    surface_->openBelow(owner_);
}

bool PickerPopup::moveActive(int step, bool boundary)
{
    const auto current = list_->currentIndex();
    int offset = !boundary && current.isValid() ? current.row() + step : step > 0 ? 0 : rows_.size() - 1;
    for (; offset >= 0 && offset < rows_.size(); offset += step) {
        const auto item = index(offset, 0);
        if (flags(item) & Qt::ItemIsSelectable) {
            list_->setCurrentIndex(item);
            return true;
        }
    }
    return false;
}

bool PickerPopup::activateCurrent()
{
    const auto current = list_->currentIndex();
    if (!(flags(current) & Qt::ItemIsSelectable))
        return false;
    activate(current);
    return true;
}

void PickerPopup::activate(const QModelIndex& displayIndex)
{
    if (!(flags(displayIndex) & Qt::ItemIsSelectable))
        return;
    const QPersistentModelIndex sourceIndex = row(displayIndex.row()).index;
    auto values = multi_ ? selected() : QModelIndexList();
    if (!values.removeOne(sourceIndex))
        values.append(sourceIndex);
    setSelected(values);
    if (!multi_)
        dismiss();
    if (activated && sourceIndex.isValid())
        activated(sourceIndex);
}

bool PickerPopup::prefixSearch(const QString& prefix, bool advance)
{
    const int count = rows_.size();
    const auto current = list_->currentIndex();
    const int first = current.isValid() ? current.row() + (advance ? 1 : 0) : 0;
    for (int offset = 0; offset < count; ++offset) {
        const int candidate = (first + offset) % count;
        if (isOption(row(candidate).index) && row(candidate).label.startsWith(prefix, Qt::CaseInsensitive)) {
            list_->setCurrentIndex(index(candidate, 0));
            return true;
        }
    }
    return false;
}

}}} // namespace vizkit::fluent::detail
