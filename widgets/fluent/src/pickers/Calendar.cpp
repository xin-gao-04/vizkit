#include <vizkit/fluent/FluentCalendar.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>

#include "../controls/ControlPainting.h"
#include <QHeaderView>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

using Id = FluentIcons::Id;
const auto dayRole = Qt::UserRole;
const auto monthRole = Qt::UserRole + 1;
const auto selectedRole = Qt::UserRole + 2;
const auto todayRole = Qt::UserRole + 3;

QDate firstOfMonth(const QDate& date) { return QDate(date.year(), date.month(), 1); }

class DayDelegate final : public QStyledItemDelegate
{
public:
    DayDelegate(FluentControl* state, QObject* parent) : QStyledItemDelegate(parent), state_(state) {}

    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const auto date = index.data(dayRole).toDate();
        if (!date.isValid())
            return;
        const bool enabled = option.state.testFlag(QStyle::State_Enabled);
        const bool selected = index.data(selectedRole).toBool();
        const bool today = index.data(todayRole).toBool();
        const bool inMonth = index.data(monthRole).toBool();
        const bool hover = enabled && option.state.testFlag(QStyle::State_MouseOver);
        const auto ink = !enabled ? C::NeutralForegroundDisabled : selected ? C::NeutralForegroundOnBrand :
                         today ? C::BrandForeground1 : inMonth ? C::NeutralForeground1 : C::NeutralForeground3;
        const int edge = T::controlHeight(FluentSize::Small) + space(S::Xs);
        const auto cell = Draw::centered(option.rect, QSizeF(edge, edge));
        p->save();
        const int radius = T::radius(FluentRadius::Circular);
        const QColor fill = selected && enabled ? color(hover ? C::BrandBackgroundHover : C::BrandBackground) :
                            hover ? color(C::SubtleBackgroundHover) : QColor();
        Draw::roundedRect(*p, cell, radius, fill, today && !selected && enabled ? color(C::BrandStroke1) : QColor());
        p->setFont(T::font(today || selected ? FluentTextStyle::Body1Strong : FluentTextStyle::Body1));
        p->setPen(color(ink));
        p->drawText(cell, Qt::AlignCenter, index.data(Qt::DisplayRole).toString());
        if (state_->focusVisible() && option.state.testFlag(QStyle::State_HasFocus))
            Draw::focusRing(*p, cell, radius, tokens());
        p->restore();
    }

private:
    FluentControl* state_;
};

} // namespace

FluentCalendar::FluentCalendar(QWidget* parent)
    : QWidget(parent), heading_(new FluentLabel(this)), previous_(new FluentButton(this)),
      next_(new FluentButton(this)), grid_(new QTableWidget(6, 7, this)),
      month_(firstOfMonth(QDate::currentDate())), cursor_(QDate::currentDate())
{
    auto* layout = new QVBoxLayout(this);
    const int pad = space(S::Sn);
    const int cell = T::controlHeight(FluentSize::Medium);
    layout->setContentsMargins(pad, pad, pad, pad);
    layout->setSpacing(space(S::Xs));
    auto* header = new QHBoxLayout;
    heading_->setTextStyle(FluentTextStyle::Body1Strong);
    header->addWidget(heading_, 1);
    previous_->setAccessibleName(tr("Previous month"));
    next_->setAccessibleName(tr("Next month"));
    for (auto* button : {previous_, next_}) {
        button->setAppearance(FluentButton::Appearance::Subtle);
        button->setControlSize(FluentSize::Small);
        header->addWidget(button);
    }
    connect(previous_, &QPushButton::clicked, this, [this] { moveCursor(cursor_.addMonths(-1)); });
    connect(next_, &QPushButton::clicked, this, [this] { moveCursor(cursor_.addMonths(1)); });
    layout->addLayout(header);
    auto* weekdays = new QHBoxLayout;
    weekdays->setSpacing(0);
    for (auto*& label : weekdays_) {
        label = new FluentLabel(this);
        label->setTextStyle(FluentTextStyle::Caption1);
        label->setTone(FluentLabel::Tone::Secondary);
        label->setAlignment(Qt::AlignCenter);
        weekdays->addWidget(label, 1);
    }
    layout->addLayout(weekdays);
    grid_->setAccessibleName(tr("Dates"));
    grid_->setFrameShape(QFrame::NoFrame);
    grid_->setSelectionMode(QAbstractItemView::SingleSelection);
    grid_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid_->setShowGrid(false);
    grid_->horizontalHeader()->hide();
    grid_->verticalHeader()->hide();
    grid_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    grid_->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    grid_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    grid_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    grid_->setFixedHeight(6 * cell);
    grid_->setMinimumWidth(7 * cell);
    grid_->setMouseTracking(true);
    grid_->setAccessibleName(tr("Calendar days"));
    grid_->setAccessibleDescription(tr("Use the arrow keys to browse and Enter to select a date."));
    grid_->viewport()->setAutoFillBackground(false);
    grid_->installEventFilter(this);
    grid_->setItemDelegate(new DayDelegate(new FluentControl(grid_, grid_->viewport()), grid_));
    setFocusProxy(grid_);
    layout->addWidget(grid_);
    connect(grid_, &QTableWidget::cellClicked, this, [this](int row, int column) { choose(dateAt(row, column)); });
    connect(grid_, &QTableWidget::currentCellChanged, this, [this](int row, int column) {
        const auto date = dateAt(row, column);
        if (date.isValid() && date >= minimum_ && date <= maximum_)
            cursor_ = date;
    });
    const auto applyTheme = [this] {
        auto theme = tokens().widgetPalette();
        theme.setColor(QPalette::Highlight, color(C::SubtleBackground));
        grid_->setPalette(theme);
        update();
    };
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, applyTheme);
    applyTheme();
    updateGrid();
}

QDate FluentCalendar::dateAt(int row, int column) const
{
    const auto* item = grid_->item(row, column);
    return item ? item->data(dayRole).toDate() : QDate();
}

void FluentCalendar::updateGrid()
{
    const QSignalBlocker block(grid_);
    const auto local = locale();
    const int first = int(local.firstDayOfWeek());
    const int offset = (month_.dayOfWeek() - first + 7) % 7;
    const auto today = QDate::currentDate();
    heading_->setText(local.toString(month_, QStringLiteral("MMMM yyyy")));
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    previous_->setIconName(FluentIcons::name(rtl ? Id::ChevronRight : Id::ChevronLeft));
    next_->setIconName(FluentIcons::name(rtl ? Id::ChevronLeft : Id::ChevronRight));
    previous_->setEnabled(month_ > firstOfMonth(minimum_));
    next_->setEnabled(month_ < firstOfMonth(maximum_));
    for (int column = 0; column < 7; ++column) {
        const int day = (first + column - 1) % 7 + 1;
        weekdays_[column]->setText(local.standaloneDayName(day, QLocale::ShortFormat));
        weekdays_[column]->setAccessibleName(local.dayName(day, QLocale::LongFormat));
    }
    int selectionRow = -1;
    int selectionColumn = -1;
    for (int row = 0; row < 6; ++row) {
        for (int column = 0; column < 7; ++column) {
            const auto date = month_.addDays(row * 7 + column - offset);
            auto* item = grid_->item(row, column);
            if (!item) {
                item = new QTableWidgetItem;
                grid_->setItem(row, column, item);
            }
            const bool enabled = date.isValid() && date >= minimum_ && date <= maximum_;
            item->setFlags(enabled ? Qt::ItemIsEnabled | Qt::ItemIsSelectable : Qt::NoItemFlags);
            item->setData(dayRole, date);
            item->setData(monthRole, date.month() == month_.month());
            item->setData(selectedRole, date.isValid() && date == selected_);
            item->setData(todayRole, date == today);
            item->setText(date.isValid() ? local.toString(date.day()) : QString());
            item->setData(Qt::AccessibleTextRole, local.toString(date, QLocale::LongFormat));
            if (enabled && date == cursor_)
                grid_->setCurrentCell(row, column, QItemSelectionModel::NoUpdate);
            if (enabled && date == selected_) {
                selectionRow = row;
                selectionColumn = column;
            }
        }
    }
    grid_->clearSelection();
    if (selectionRow >= 0)
        grid_->item(selectionRow, selectionColumn)->setSelected(true);
    grid_->viewport()->update();
}

void FluentCalendar::setSelectedDate(const QDate& date)
{
    if (date.isValid() && (date < minimum_ || date > maximum_))
        return;
    const bool changed = selected_ != date;
    selected_ = date;
    if (date.isValid())
        moveCursor(date);
    else
        updateGrid();
    if (changed)
        emit selectedDateChanged(date);
}

void FluentCalendar::setDisplayedMonth(const QDate& date)
{
    const auto month = firstOfMonth(date);
    if (month.isValid() && month != month_)
        moveCursor(QDate(month.year(), month.month(), qMin(cursor_.day(), month.daysInMonth())));
}

void FluentCalendar::setDateRange(const QDate& first, const QDate& last)
{
    if (!first.isValid() || !last.isValid() || first > last || (first == minimum_ && last == maximum_))
        return;
    minimum_ = first;
    maximum_ = last;
    const bool clearSelection = selected_.isValid() && (selected_ < minimum_ || selected_ > maximum_);
    if (clearSelection)
        selected_ = QDate();
    moveCursor(cursor_);
    if (clearSelection)
        emit selectedDateChanged(QDate());
}

void FluentCalendar::moveCursor(const QDate& date)
{
    if (!date.isValid())
        return;
    cursor_ = qBound(minimum_, date, maximum_);
    const auto month = firstOfMonth(cursor_);
    const bool changed = month_ != month;
    month_ = month;
    updateGrid();
    if (changed)
        emit displayedMonthChanged(month_);
}

void FluentCalendar::choose(const QDate& date)
{
    if (!date.isValid() || date < minimum_ || date > maximum_)
        return;
    setSelectedDate(date);
    emit dateActivated(date);
}

bool FluentCalendar::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != grid_ || event->type() != QEvent::KeyPress)
        return QWidget::eventFilter(watched, event);
    const auto* key = static_cast<QKeyEvent*>(event);
    if (key->modifiers() & (Qt::AltModifier | Qt::MetaModifier))
        return false;
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    const int weekDay = (cursor_.dayOfWeek() - int(locale().firstDayOfWeek()) + 7) % 7;
    QDate target;
    switch (key->key()) {
    case Qt::Key_Left: target = cursor_.addDays(rtl ? 1 : -1); break;
    case Qt::Key_Right: target = cursor_.addDays(rtl ? -1 : 1); break;
    case Qt::Key_Up: target = cursor_.addDays(-7); break;
    case Qt::Key_Down: target = cursor_.addDays(7); break;
    case Qt::Key_Home: target = cursor_.addDays(-weekDay); break;
    case Qt::Key_End: target = cursor_.addDays(6 - weekDay); break;
    case Qt::Key_PageUp: target = cursor_.addMonths(key->modifiers() & Qt::ControlModifier ? -12 : -1); break;
    case Qt::Key_PageDown: target = cursor_.addMonths(key->modifiers() & Qt::ControlModifier ? 12 : 1); break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space: choose(cursor_); return true;
    default: return false;
    }
    moveCursor(target);
    return true;
}

void FluentCalendar::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::LocaleChange || event->type() == QEvent::LayoutDirectionChange)
        updateGrid();
}

void FluentCalendar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    Draw::roundedRect(p, rect(), T::radius(FluentRadius::XLarge),
                      color(C::NeutralBackground1), color(C::NeutralStroke2));
}

}} // namespace vizkit::fluent
