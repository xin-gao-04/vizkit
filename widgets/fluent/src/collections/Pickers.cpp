#include <vizkit/fluent/FluentComboBox.h>
#include <vizkit/fluent/FluentAutoComplete.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentItemRoles.h>
#include <vizkit/fluent/FluentTag.h>

#include "CollectionPainting.h"
#include "PickerPopup.h"
#include "../controls/FieldPainting.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <utility>

namespace vizkit { namespace fluent { namespace detail {

class TagStrip final : public QScrollArea
{
public:
    explicit TagStrip(QWidget* parent) : QScrollArea(parent), body_(new QWidget), row_(new QHBoxLayout(body_))
    {
        setFrameShape(QFrame::NoFrame);
        setFocusPolicy(Qt::NoFocus);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        viewport()->setAutoFillBackground(false);
        setWidget(body_);
        body_->setAutoFillBackground(false);
        row_->setContentsMargins(0, 0, 0, 0);
        row_->setSpacing(space(S::Xxs));
    }

    void setLimit(int width)
    {
        if (limit_ != width) {
            limit_ = width;
            updateGeometry();
        }
    }

    QSize sizeHint() const override
    {
        const auto hint = row_->sizeHint();
        return QSize(qMin(limit_, hint.width()), hint.height());
    }

    QSize minimumSizeHint() const override { return QSize(0, 0); }

    void showTags(const QModelIndexList& values, FluentSize size, const std::function<void(QModelIndex)>& dismiss)
    {
        std::vector<TagData> next;
        for (const auto& index : values)
            next.push_back({QPersistentModelIndex(index), index.data().toString(), index.data(IconNameRole).toString()});
        if (items_ == next && size_ == size)
            return;
        const bool followFocus = isAncestorOf(QApplication::focusWidget());
        items_ = std::move(next);
        size_ = size;
        while (auto* item = row_->takeAt(0)) {
            item->widget()->hide();
            item->widget()->deleteLater();
            delete item;
        }
        QWidget* previous = parentWidget();
        for (const auto& item : items_) {
            const auto index = item.index;
            auto* tag = new FluentTag(item.label, body_);
            tag->setControlSize(size == FluentSize::Large ? FluentSize::Medium : FluentSize::Small);
            tag->setAppearance(FluentTag::Appearance::Brand);
            tag->setIconName(item.icon);
            tag->setDismissable(true);
            // Keep the remove button visible for long labels as the strip scrolls.
            tag->setMaximumWidth(T::sliderLength() + space(S::Xl));
            tag->setMaximumHeight(T::controlHeight(size) - 2 * space(S::Xxs));
            row_->addWidget(tag);
            tag->show();
            connect(tag, &FluentTag::dismissed, tag, [dismiss, index] { dismiss(index); });
            if (auto* close = tag->findChild<QAbstractButton*>()) {
                close->setAccessibleName(tr("Remove %1").arg(item.label));
                close->installEventFilter(this);
                QWidget::setTabOrder(previous, close);
                previous = close;
            }
        }
        row_->activate();
        body_->resize(row_->sizeHint());
        horizontalScrollBar()->setValue(horizontalScrollBar()->maximum());
        updateGeometry();
        if (followFocus && parentWidget())
            parentWidget()->setFocus(Qt::TabFocusReason);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::FocusIn) {
            auto* widget = qobject_cast<QWidget*>(watched);
            if (widget && body_->isAncestorOf(widget))
                ensureWidgetVisible(widget, space(S::Xs), 0);
        }
        return QScrollArea::eventFilter(watched, event);
    }

    void wheelEvent(QWheelEvent* event) override
    {
        int delta = event->angleDelta().x();
        if (delta == 0)
            delta = event->angleDelta().y();
        auto* bar = horizontalScrollBar();
        if (bar->maximum() > 0 && delta != 0) {
            bar->setValue(bar->value() - delta / 4);
            event->accept();
        } else {
            QScrollArea::wheelEvent(event);
        }
    }

private:
    struct TagData {
        QPersistentModelIndex index;
        QString label;
        QString icon;

        bool operator==(const TagData& other) const
        {
            return index == other.index && label == other.label && icon == other.icon;
        }
    };

    QWidget* body_;
    QHBoxLayout* row_;
    int limit_ = 0;
    std::vector<TagData> items_;
    FluentSize size_ = FluentSize::Medium;
};

}}} // namespace vizkit::fluent::detail

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

using Id = FluentIcons::Id;

std::vector<QPersistentModelIndex> persistentSelection(const QModelIndexList& indexes)
{
    std::vector<QPersistentModelIndex> result;
    result.reserve(static_cast<std::size_t>(indexes.size()));
    for (const auto& index : indexes)
        result.emplace_back(index);
    return result;
}

bool handleNavigation(PickerPopup* popup, QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Up: popup->moveActive(-1); return true;
    case Qt::Key_Down: popup->moveActive(1); return true;
    case Qt::Key_Home: popup->moveActive(1, true); return true;
    case Qt::Key_End: popup->moveActive(-1, true); return true;
    case Qt::Key_Return:
    case Qt::Key_Enter: popup->activateCurrent(); return true;
    case Qt::Key_Escape: popup->dismiss(); return true;
    default: return false;
    }
}

bool shouldTabDismiss(QEvent* event)
{
    if (event->type() != QEvent::KeyPress)
        return false;
    const int key = static_cast<QKeyEvent*>(event)->key();
    return key == Qt::Key_Tab || key == Qt::Key_Backtab;
}

} // namespace

FluentComboBox::FluentComboBox(QWidget* parent)
    : QPushButton(parent), control_(new FluentControl(this)), popup_(new PickerPopup(this)),
      placeholder_(tr("Select an option"))
{
    setFocusPolicy(Qt::StrongFocus);
    setAutoDefault(false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    QAbstractButton::setText(placeholder_);
    connect(this, &QAbstractButton::clicked, this, [this] { isPopupVisible() ? hidePopup() : showPopup(); });
    popup_->selectionUpdated = [this] { syncSelection(); };
    popup_->visibilityUpdated = [this](bool visible) {
        update();
        emit popupVisibleChanged(visible);
    };
    popup_->sourceUpdated = [this](QAbstractItemModel* model) { emit modelChanged(model); };
    popup_->activated = [this](const QModelIndex& index) { emit activated(index); };
}

QAbstractItemModel* FluentComboBox::model() const { return popup_->source(); }
int FluentComboBox::currentIndex() const { return popup_->currentRow(); }
QModelIndexList FluentComboBox::selectedIndexes() const { return popup_->selected(); }
bool FluentComboBox::isMultiSelect() const { return popup_->multi(); }
bool FluentComboBox::isLoading() const { return popup_->loading(); }
bool FluentComboBox::isPopupVisible() const { return popup_->visible(); }

QString FluentComboBox::currentText() const
{
    QStringList labels;
    for (const auto& index : selectedIndexes())
        labels.append(index.data().toString());
    return labels.join(tr(", "));
}

void FluentComboBox::setModel(QAbstractItemModel* value) { popup_->setSource(value); }
void FluentComboBox::setItems(const QStringList& items) { popup_->setItems(items); }
void FluentComboBox::setCurrentIndex(int row) { setSelectedIndexes({model()->index(row, 0)}); }
void FluentComboBox::setSelectedIndexes(const QModelIndexList& values) { popup_->setSelected(values); }

void FluentComboBox::setPlaceholderText(const QString& value)
{
    if (placeholder_ == value)
        return;
    placeholder_ = value;
    syncSelection();
    updateGeometry();
    emit placeholderTextChanged(value);
}

void FluentComboBox::setControlSize(FluentSize value)
{
    if (size_ == value)
        return;
    size_ = value;
    popup_->setControlSize(value);
    updateGeometry();
    update();
    emit controlSizeChanged(value);
}

void FluentComboBox::setAppearance(FluentFieldAppearance value)
{
    if (appearance_ == value)
        return;
    appearance_ = value;
    update();
    emit appearanceChanged(value);
}

void FluentComboBox::setValidation(FluentValidation value)
{
    if (validation_ == value)
        return;
    validation_ = value;
    update();
    emit validationChanged(value);
}

void FluentComboBox::setMultiSelect(bool value)
{
    if (isMultiSelect() == value)
        return;
    popup_->setMulti(value);
    emit multiSelectChanged(value);
}

void FluentComboBox::setLoading(bool value)
{
    if (isLoading() == value)
        return;
    popup_->setLoading(value);
    emit loadingChanged(value);
}

void FluentComboBox::syncSelection()
{
    const auto current = currentIndex();
    const auto value = currentText();
    const auto indices = popup_->selected();
    const auto selection = persistentSelection(indices);
    QAbstractButton::setText(indices.isEmpty() ? placeholder_ : value);
    update();
    if (lastRow_ != current) {
        lastRow_ = current;
        emit currentIndexChanged(current);
    }
    if (lastText_ != value) {
        lastText_ = value;
        emit currentTextChanged(value);
    }
    if (lastSelection_ != selection) {
        lastSelection_ = selection;
        emit selectionChanged(indices);
    }
}

QSize FluentComboBox::sizeHint() const
{
    const auto metrics = QFontMetrics(controlFont(size_));
    const int width = metrics.horizontalAdvance(placeholder_) + T::iconSize(size_) + 3 * controlPadding(size_);
    return QSize(qMax(T::sliderLength(), width), T::controlHeight(size_));
}

QSize FluentComboBox::minimumSizeHint() const
{
    return QSize(T::minimumFieldWidth(), T::controlHeight(size_));
}

void FluentComboBox::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    paintField(p, *this, control_->hovered(), control_->focusVisible(), appearance_, validation_,
               isDown() || isPopupVisible());
    const int pad = controlPadding(size_);
    const int side = T::iconSize(size_);
    QRect area = rect().adjusted(pad, 0, -pad, -T::stroke(FluentStroke::Thin));
    const auto chevron = logicalRect(this, takeTrailing(area, side));
    const auto foregroundRole = selectedIndexes().isEmpty() ? C::NeutralForeground3 : C::NeutralForeground1;
    const auto ink = foreground(this, foregroundRole);
    const auto chevronInk = foreground(this, isDown() || isPopupVisible() ? C::BrandForeground1 : C::NeutralForeground2);
    FluentIcons::paint(p, Draw::centered(chevron, QSizeF(side, side)),
                       isPopupVisible() ? Id::ChevronUp : Id::ChevronDown, chevronInk);
    takeTrailing(area, space(S::Sn));
    const auto indexes = selectedIndexes();
    if (indexes.size() == 1) {
        const auto index = indexes.first();
        if (index.data(IconNameRole).isValid() || index.data(Qt::DecorationRole).isValid() || index.data(AvatarTextRole).isValid()) {
            const auto slot = logicalRect(this, takeLeading(area, side));
            paintLeading(p, Draw::centered(slot, QSizeF(side, side)).toRect(), index, ink, isEnabled());
            takeLeading(area, space(S::Sn));
        }
    }
    const auto font = controlFont(size_);
    const QFontMetrics metrics(font);
    auto caption = QAbstractButton::text();
    if (indexes.size() > 1 && metrics.horizontalAdvance(caption) > area.width())
        caption = tr("%n selected", nullptr, indexes.size());
    p.setLayoutDirection(layoutDirection());
    p.setPen(ink);
    p.setFont(font);
    p.drawText(logicalRect(this, area), Qt::AlignVCenter | Qt::AlignLeading, Draw::elide(metrics, caption, area.width()));
}

void FluentComboBox::showPopup()
{
    if (!isPopupVisible())
        popup_->present({}, true);
}

void FluentComboBox::hidePopup() { popup_->dismiss(); }

bool FluentComboBox::event(QEvent* event)
{
    if (shouldTabDismiss(event) && isPopupVisible()) {
        if (!isMultiSelect() && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Tab)
            popup_->activateCurrent();
        hidePopup();
    } else if (event->type() == QEvent::EnabledChange && !isEnabled()) {
        hidePopup();
    }
    return QPushButton::event(event);
}

void FluentComboBox::focusOutEvent(QFocusEvent* event)
{
    hidePopup();
    QPushButton::focusOutEvent(event);
}

void FluentComboBox::keyPressEvent(QKeyEvent* event)
{
    const int key = event->key();
    if ((event->modifiers() & Qt::AltModifier) && (key == Qt::Key_Down || key == Qt::Key_Up)) {
        isPopupVisible() ? hidePopup() : showPopup();
    } else if (isPopupVisible() && (handleNavigation(popup_, event) ||
                                   (key == Qt::Key_Space && popup_->activateCurrent()))) {
        // Navigation is handled without moving focus away from this button.
    } else if (key == Qt::Key_Down || key == Qt::Key_Up || key == Qt::Key_Home ||
               key == Qt::Key_End || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_F4) {
        showPopup();
        if (key == Qt::Key_End || key == Qt::Key_Home)
            popup_->moveActive(key == Qt::Key_End ? -1 : 1, true);
    } else if (!(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) &&
               !event->text().isEmpty() && event->text().at(0).isPrint() && key != Qt::Key_Space) {
        showPopup();
        if (!typeAheadClock_.isValid() || typeAheadClock_.elapsed() > QApplication::keyboardInputInterval())
            typeAhead_.clear();
        typeAheadClock_.restart();
        const auto letter = event->text();
        const bool cycle = typeAhead_.compare(letter, Qt::CaseInsensitive) == 0;
        if (!cycle)
            typeAhead_ += letter;
        if (!popup_->prefixSearch(typeAhead_, cycle)) {
            typeAhead_ = letter;
            popup_->prefixSearch(typeAhead_, true);
        }
    } else {
        QPushButton::keyPressEvent(event);
        return;
    }
    event->accept();
}

FluentAutoComplete::FluentAutoComplete(QWidget* parent)
    : FluentTextInput(parent), popup_(new PickerPopup(this)),
      expand_(makeActionButton(FluentIcons::name(Id::ChevronDown), tr("Show options")))
{
    setPlaceholderText(tr("Type to filter"));
    setClearButtonEnabled(true);
    expand_->setFocusPolicy(Qt::NoFocus);
    setContentAfter(expand_);
    connect(expand_, &FluentButton::clicked, this, [this] {
        setFocus(Qt::MouseFocusReason);
        isPopupVisible() ? hidePopup() : showPopup();
    });
    connect(this, &QLineEdit::textEdited, this, [this] {
        editing_ = true;
        if (!isMultiSelect())
            popup_->setSelected({});
        showPopup();
    });
    connect(this, &FluentTextInput::controlSizeChanged, this, [this](FluentSize size) {
        popup_->setControlSize(size);
        syncTags();
    });
    popup_->selectionUpdated = [this] { syncSelection(); };
    popup_->visibilityUpdated = [this](bool visible) {
        expand_->setIconName(FluentIcons::name(visible ? Id::ChevronUp : Id::ChevronDown));
        expand_->setAccessibleName(visible ? tr("Hide options") : tr("Show options"));
        emit popupVisibleChanged(visible);
    };
    popup_->sourceUpdated = [this](QAbstractItemModel* model) { emit modelChanged(model); };
    popup_->activated = [this](const QModelIndex& index) {
        if (!isMultiSelect()) {
            editing_ = false;
            syncSelection();
        }
        emit activated(index);
    };
}

QAbstractItemModel* FluentAutoComplete::model() const { return popup_->source(); }
int FluentAutoComplete::currentIndex() const { return popup_->currentRow(); }
QModelIndexList FluentAutoComplete::selectedIndexes() const { return popup_->selected(); }
bool FluentAutoComplete::isMultiSelect() const { return popup_->multi(); }
bool FluentAutoComplete::isLoading() const { return popup_->loading(); }
bool FluentAutoComplete::isPopupVisible() const { return popup_->visible(); }
void FluentAutoComplete::setModel(QAbstractItemModel* value) { popup_->setSource(value); }
void FluentAutoComplete::setItems(const QStringList& items) { popup_->setItems(items); }
void FluentAutoComplete::setCurrentIndex(int row) { setSelectedIndexes({model()->index(row, 0)}); }

void FluentAutoComplete::setSelectedIndexes(const QModelIndexList& values)
{
    if (!isMultiSelect())
        editing_ = false;
    popup_->setSelected(values);
    syncSelection();
}

void FluentAutoComplete::setMultiSelect(bool value)
{
    if (isMultiSelect() == value)
        return;
    editing_ = false;
    popup_->setMulti(value);
    if (value)
        clear();
    syncSelection();
    emit multiSelectChanged(value);
}

void FluentAutoComplete::setLoading(bool value)
{
    if (isLoading() == value)
        return;
    popup_->setLoading(value);
    emit loadingChanged(value);
}

void FluentAutoComplete::showPopup()
{
    if (!isReadOnly()) {
        const bool filtering = editing_ || (currentIndex() < 0 && !text().isEmpty()) || isMultiSelect();
        popup_->present(filtering ? text() : QString(), !filtering);
    }
}

void FluentAutoComplete::hidePopup() { popup_->dismiss(); }

QVector<QPair<int, int>> FluentAutoComplete::matchRanges(const QString& text, const QString& query)
{
    QVector<QPair<int, int>> result;
    if (query.isEmpty())
        return result;
    int offset = 0;
    while ((offset = text.indexOf(query, offset, Qt::CaseInsensitive)) >= 0) {
        result.append(qMakePair(offset, query.size()));
        offset += query.size();
    }
    return result;
}

void FluentAutoComplete::syncSelection()
{
    const auto current = currentIndex();
    const auto indexes = selectedIndexes();
    const auto selection = persistentSelection(indexes);
    if (!isMultiSelect() && !editing_ && text() != popup_->currentText())
        setText(popup_->currentText());
    syncTags();
    if (lastRow_ != current) {
        lastRow_ = current;
        emit currentIndexChanged(current);
    }
    if (lastSelection_ != selection) {
        lastSelection_ = selection;
        emit selectionChanged(indexes);
    }
}

void FluentAutoComplete::syncTags()
{
    const auto indexes = isMultiSelect() ? selectedIndexes() : QModelIndexList();
    if (!indexes.isEmpty() && !tags_) {
        tags_ = new TagStrip(this);
        tags_->setLimit(qMax(0, width() / 2 - space(S::M)));
        setContentBefore(tags_);
    }
    if (!tags_)
        return;
    tags_->showTags(indexes, controlSize(), [this](const QModelIndex& index) {
        auto choices = selectedIndexes();
        choices.removeOne(index);
        setSelectedIndexes(choices);
    });
    tags_->setVisible(!indexes.isEmpty());
}

void FluentAutoComplete::resizeEvent(QResizeEvent* event)
{
    if (tags_)
        tags_->setLimit(qMax(0, width() / 2 - space(S::M)));
    FluentTextInput::resizeEvent(event);
}

bool FluentAutoComplete::event(QEvent* event)
{
    if (shouldTabDismiss(event) && isPopupVisible()) {
        if (!isMultiSelect() && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Tab)
            popup_->activateCurrent();
        hidePopup();
    } else if ((event->type() == QEvent::EnabledChange && !isEnabled()) ||
               (event->type() == QEvent::ReadOnlyChange && isReadOnly())) {
        hidePopup();
    }
    return FluentTextInput::event(event);
}

void FluentAutoComplete::focusOutEvent(QFocusEvent* event)
{
    hidePopup();
    FluentTextInput::focusOutEvent(event);
}

void FluentAutoComplete::keyPressEvent(QKeyEvent* event)
{
    const int key = event->key();
    if ((event->modifiers() & Qt::AltModifier) && (key == Qt::Key_Down || key == Qt::Key_Up)) {
        isPopupVisible() ? hidePopup() : showPopup();
    } else if (isPopupVisible() && handleNavigation(popup_, event)) {
        // Navigation keeps the native editor in focus.
    } else if (key == Qt::Key_Down || key == Qt::Key_Up || key == Qt::Key_F4) {
        showPopup();
    } else if (isMultiSelect() && !isReadOnly() && key == Qt::Key_Backspace && text().isEmpty()) {
        auto choices = selectedIndexes();
        if (!choices.isEmpty()) {
            choices.removeLast();
            setSelectedIndexes(choices);
        }
    } else {
        FluentTextInput::keyPressEvent(event);
        return;
    }
    event->accept();
}

}} // namespace vizkit::fluent
