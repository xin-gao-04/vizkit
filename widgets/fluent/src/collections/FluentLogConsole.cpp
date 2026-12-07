#include <vizkit/fluent/FluentLogConsole.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentMenu.h>
#include <vizkit/fluent/FluentRingBuffer.h>
#include <vizkit/fluent/FluentSearchBox.h>
#include <vizkit/fluent/FluentToggleButton.h>

#include "CollectionPainting.h"
#include <QApplication>
#include <QClipboard>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMutex>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTableView>
#include <QTextLayout>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <deque>
#include <vector>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

using Level = FluentLogConsole::Level;
using Column = FluentLogConsole::Column;
using Id = FluentIcons::Id;

constexpr int levelKinds = 5;
constexpr int initialCapacity = 100000;
constexpr auto small = FluentSize::Small;
constexpr auto timestampFormat = "yyyy-MM-dd HH:mm:ss.zzz";

int number(Level level) { return static_cast<int>(level); }
int number(Column column) { return static_cast<int>(column); }

const QString& levelName(int level)
{
    static const QStringList names{QStringLiteral("Trace"), QStringLiteral("Debug"),
                                   QStringLiteral("Info"), QStringLiteral("Warn"), QStringLiteral("Error")};
    return names.at(level);
}

QString singleLine(QString text)
{
    for (const auto ch : {QChar('\r'), QChar('\n'), QChar('\t'), QChar(0x2028), QChar(0x2029)})
        text.replace(ch, QLatin1Char(' '));
    return text;
}

struct Entry {
    Level level = Level::Info;
    QString source;
    QString message;
    QDateTime timestamp;
};

struct Match {
    qint64 serial;
    int start;
    int length;
};

class LogModel final : public QAbstractTableModel
{
public:
    LogModel(const QStringList& columns, QObject* parent)
        : QAbstractTableModel(parent), columns_(columns)
    {
    }

    int rowCount(const QModelIndex& parent = {}) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(visible_.size());
    }

    int columnCount(const QModelIndex& parent = {}) const override
    {
        return parent.isValid() ? 0 : columns_.size();
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation == Qt::Horizontal && role == Qt::DisplayRole)
            return columns_.value(section);
        return QAbstractTableModel::headerData(section, orientation, role);
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || (role != Qt::DisplayRole && role != Qt::ToolTipRole))
            return {};
        const auto& entry = entryAt(index.row());
        switch (static_cast<Column>(index.column())) {
        case Column::Timestamp: return entry.timestamp.toString(QLatin1String(timestampFormat));
        case Column::Level: return levelName(number(entry.level));
        case Column::Source: return entry.source;
        case Column::Message: return entry.message;
        }
        return {};
    }

    const Entry& entryAt(int row) const { return entries.at(static_cast<int>(serialAt(row) - first_)); }
    qint64 serialAt(int row) const { return visible_[row]; }
    int rowFor(qint64 serial) const
    {
        return static_cast<int>(std::lower_bound(visible_.begin(), visible_.end(), serial) - visible_.begin());
    }

    void append(std::deque<Entry>& batch)
    {
        const int count = static_cast<int>(batch.size());
        discard(qMax(0, entries.size() - (entries.capacity() - count)));

        std::vector<qint64> added;
        added.reserve(batch.size());
        for (auto& entry : batch) {
            const qint64 serial = first_ + entries.size();
            ++counts[number(entry.level)];
            if (include(serial, entry))
                added.push_back(serial);
            entries.push(std::move(entry));
        }
        if (!added.empty()) {
            const int start = rowCount();
            beginInsertRows({}, start, start + static_cast<int>(added.size()) - 1);
            visible_.insert(visible_.end(), added.begin(), added.end());
            endInsertRows();
        }
    }

    void discard(int count)
    {
        if (count == 0)
            return;
        const auto first = first_ + count;
        const int removedRows = rowFor(first);
        if (removedRows)
            beginRemoveRows({}, 0, removedRows - 1);
        for (int i = 0; i < count; ++i)
            --counts[number(entries.at(i).level)];
        entries.discardOldest(count);
        first_ = first;
        visible_.erase(visible_.begin(), visible_.begin() + removedRows);
        while (!matches.empty() && matches.front().serial < first) {
            matches.pop_front();
            activeMatch = qMax(-1, activeMatch - 1);
        }
        if (removedRows)
            endRemoveRows();
    }

    void rebuild(bool updateRows)
    {
        if (updateRows)
            beginResetModel();
        matches.clear();
        activeMatch = -1;
        if (!updateRows) {
            for (const auto serial : visible_)
                include(serial, entries.at(static_cast<int>(serial - first_)));
            return;
        }
        visible_.clear();
        for (int row = 0; row < entries.size(); ++row) {
            if (include(first_ + row, entries.at(row)))
                visible_.push_back(first_ + row);
        }
        endResetModel();
    }

    void clear()
    {
        beginResetModel();
        entries.clear();
        visible_.clear();
        matches.clear();
        counts.fill(0);
        activeMatch = -1;
        first_ = 0;
        endResetModel();
    }

    FluentRingBuffer<Entry> entries{initialCapacity};
    std::array<int, levelKinds> counts{};
    std::array<bool, levelKinds> enabled{{true, true, true, true, true}};
    QString query;
    QRegularExpression expression;
    bool regex = false;
    bool onlyMatches = false;
    std::deque<Match> matches;
    int activeMatch = -1;

private:
    bool include(qint64 serial, const Entry& entry)
    {
        if (!enabled[number(entry.level)])
            return false;
        if (query.isEmpty() || (regex && !expression.isValid()))
            return true;

        const auto before = matches.size();
        if (regex) {
            auto results = expression.globalMatch(entry.message);
            while (results.hasNext()) {
                const auto match = results.next();
                matches.push_back({serial, match.capturedStart(), match.capturedLength()});
            }
        } else {
            int start = 0;
            while ((start = entry.message.indexOf(query, start, Qt::CaseInsensitive)) != -1) {
                matches.push_back({serial, start, query.size()});
                start += query.size();
            }
        }
        return !onlyMatches || before != matches.size();
    }

    QStringList columns_;
    // Keep serials independent of row numbers so prefix eviction leaves retained entries stable.
    std::deque<qint64> visible_;
    qint64 first_ = 0;
};

class LogHeader final : public QHeaderView
{
public:
    explicit LogHeader(QWidget* parent) : QHeaderView(Qt::Horizontal, parent)
    {
        setFont(T::font(FluentTextStyle::Body1Strong));
        setFixedHeight(T::controlHeight(FluentSize::Medium));
        setStretchLastSection(true);
    }

protected:
    void paintSection(QPainter* painter, const QRect& bounds, int section) const override
    {
        painter->save();
        painter->setClipRect(bounds, Qt::IntersectClip);
        painter->fillRect(bounds, color(C::NeutralBackground2));
        painter->setPen(color(C::NeutralStroke1));
        painter->drawLine(bounds.bottomLeft(), bounds.bottomRight());
        const int padding = space(S::S);
        const auto textBounds = bounds.adjusted(padding, 0, -padding, 0);
        painter->setPen(color(C::NeutralForeground2));
        painter->drawText(textBounds, Qt::AlignVCenter | Qt::AlignLeft,
                          Draw::elide(fontMetrics(), model()->headerData(section, orientation()).toString(),
                                      textBounds.width()));
        painter->restore();
    }
};

class LogDelegate final : public QStyledItemDelegate
{
public:
    LogDelegate(const LogModel* model, QObject* parent) : QStyledItemDelegate(parent), model_(model) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        static const C inks[] = {C::NeutralForeground3, C::BrandForeground1, C::SuccessForeground,
                                 C::WarningForeground, C::DangerForeground};
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
        painter->save();
        painter->setClipRect(option.rect, Qt::IntersectClip);
        painter->fillRect(option.rect, color(selected ? C::NeutralBackground1Selected
                                             : hovered ? C::NeutralBackground1Hover
                                             : index.row() % 2 ? C::NeutralBackground2 : C::NeutralBackground1));
        const int padding = space(S::S);
        const auto bounds = option.rect.adjusted(padding, 0, -padding, 0);
        const bool level = index.column() == number(Column::Level);
        const auto ink = level ? inks[number(model_->entryAt(index.row()).level)] : C::NeutralForeground1;
        const auto font = level ? T::font(FluentTextStyle::Body1Strong) : option.font;
        painter->setFont(font);
        painter->setPen(color(option.state.testFlag(QStyle::State_Enabled) ? ink : C::NeutralForegroundDisabled));
        const auto text = singleLine(index.data().toString());
        if (index.column() == number(Column::Message) && !model_->matches.empty())
            paintMessage(*painter, bounds, text, font, model_->serialAt(index.row()));
        else
            painter->drawText(bounds, Qt::AlignLeft | Qt::AlignVCenter,
                              Draw::elide(QFontMetrics(font), text, bounds.width()));
        if (option.state.testFlag(QStyle::State_HasFocus))
            Draw::focusRing(*painter, option.rect, T::radius(FluentRadius::Small), tokens());
        painter->restore();
    }

private:
    void paintMessage(QPainter& painter, const QRect& bounds, const QString& text,
                      const QFont& font, qint64 serial) const
    {
        if (bounds.width() <= 0)
            return;
        const auto& matches = model_->matches;
        const auto start = std::lower_bound(matches.begin(), matches.end(), serial,
            [](const Match& match, qint64 value) { return match.serial < value; });
        const QFontMetrics metrics(font);
        if (start == matches.end() || start->serial != serial) {
            painter.drawText(bounds, Qt::AlignVCenter | Qt::AlignLeft, Draw::elide(metrics, text, bounds.width()));
            return;
        }

        const Match* active = model_->activeMatch >= 0 ? &matches[model_->activeMatch] : nullptr;
        const QString ellipsis(QChar(0x2026));
        QString display = Draw::elide(metrics, text, bounds.width());
        int offset = 0;
        int prefix = 0;
        if (active && active->serial == serial && display != text && active->start >= display.size() - 1) {
            offset = active->start;
            prefix = 1;
            display = ellipsis + Draw::elide(metrics, text.mid(offset), bounds.width() - metrics.horizontalAdvance(ellipsis));
        }
        const int visibleEnd = offset + display.size() - prefix -
                               (display.size() - prefix < text.size() - offset ? 1 : 0);
        QVector<QTextLayout::FormatRange> ranges;
        QVector<QPair<int, QColor>> carets;
        for (auto it = start; it != matches.end() && it->serial == serial && it->start <= visibleEnd; ++it) {
            const bool current = &*it == active;
            if (it->length == 0 && it->start >= offset) {
                carets.append({it->start - offset + prefix, color(current ? C::BrandStroke1 : C::WarningStroke)});
                continue;
            }
            const int from = qMax(offset, it->start);
            const int to = qMin(visibleEnd, it->start + it->length);
            if (to <= from)
                continue;
            QTextLayout::FormatRange range;
            range.start = from - offset + prefix;
            range.length = to - from;
            range.format.setForeground(color(current ? C::NeutralForegroundOnBrand : C::WarningForeground));
            range.format.setBackground(color(current ? C::BrandBackground : C::WarningBackground));
            ranges.append(range);
        }
        QTextLayout layout(display, font);
        layout.setFormats(ranges);
        layout.beginLayout();
        auto line = layout.createLine();
        if (line.isValid())
            line.setLineWidth(bounds.width());
        layout.endLayout();
        if (line.isValid()) {
            const QPointF origin(bounds.left(), bounds.center().y() - line.height() / 2.0);
            layout.draw(&painter, origin);
            for (const auto& caret : carets) {
                const qreal x = origin.x() + line.cursorToX(caret.first);
                painter.setPen(caret.second);
                painter.drawLine(QPointF(x, origin.y()), QPointF(x, origin.y() + line.height()));
            }
        }
    }

    const LogModel* model_;
};

} // namespace

struct FluentLogConsole::Private
{
    QMutex mutex;
    std::deque<Entry> pending;
    int pendingCapacity = initialCapacity;
    LogModel* model;
    QTableView* view;
    FluentSearchBox* search;
    FluentToggleButton* regex;
    FluentToggleButton* matchesOnly;
    FluentLabel* matchLabel;
    FluentLabel* followLabel;
    FluentButton* previous;
    FluentButton* next;
    FluentButton* latest;
    std::array<FluentToggleButton*, levelKinds> levels;
    int lastMatch = 0;
    int lastTotal = 0;
    bool following = true;
    bool updatingView = false;
};

FluentLogConsole::FluentLogConsole(QWidget* parent) : QWidget(parent), d_(new Private)
{
    setAccessibleName(tr("Log console"));
    d_->model = new LogModel({tr("Timestamp"), tr("Level"), tr("Source"), tr("Message")}, this);
    d_->view = new QTableView(this);
    auto* view = d_->view;
    view->setAccessibleName(tr("Log entries"));
    prepareView(view);
    view->setModel(d_->model);
    view->setFont(T::font());
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerItem);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::ExtendedSelection);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setWordWrap(false);
    view->setShowGrid(false);
    view->setItemDelegate(new LogDelegate(d_->model, view));
    view->setHorizontalHeader(new LogHeader(view));
    view->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    view->verticalHeader()->setDefaultSectionSize(T::controlHeight(small));
    view->verticalHeader()->hide();
    const int padding = 2 * space(S::S);
    view->setColumnWidth(number(Column::Timestamp),
                         view->fontMetrics().horizontalAdvance(QStringLiteral("2000-11-22 12:34:56.789")) +
                         padding + space(S::Xl));
    view->setColumnWidth(number(Column::Level), T::minimumFieldWidth() / 2);
    view->setColumnWidth(number(Column::Source), T::minimumFieldWidth() - space(S::M));
    view->horizontalHeader()->setMinimumSectionSize(T::controlHeight(small));
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, view, [view] {
        view->horizontalHeader()->viewport()->update();
    });

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(space(S::S));
    auto* filters = new QHBoxLayout;
    filters->setSpacing(space(S::Xs));
    layout->addLayout(filters);
    for (int i = 0; i < static_cast<int>(d_->levels.size()); ++i) {
        auto* button = new FluentToggleButton(this);
        button->setControlSize(small);
        button->setChecked(true);
        d_->levels[i] = button;
        filters->addWidget(button);
        connect(button, &FluentToggleButton::toggled, this, [this, i](bool checked) {
            setLevelVisible(static_cast<Level>(i), checked);
        });
    }
    filters->addStretch();
    d_->followLabel = new FluentLabel(this);
    d_->followLabel->setTone(FluentLabel::Tone::Secondary);
    const auto button = [this](const QString& text) {
        auto* item = new FluentButton(text, this);
        item->setControlSize(small);
        return item;
    };
    d_->latest = button(tr("Jump to latest"));
    auto* clearButton = button(tr("Clear logs"));
    filters->addWidget(d_->followLabel);
    filters->addWidget(d_->latest);
    filters->addWidget(clearButton);

    auto* searchBar = new QHBoxLayout;
    searchBar->setSpacing(space(S::Xs));
    layout->addLayout(searchBar);
    d_->search = new FluentSearchBox(this);
    d_->search->setControlSize(small);
    d_->search->setAccessibleName(tr("Search log messages"));
    d_->search->setPlaceholderText(d_->search->accessibleName());
    d_->regex = new FluentToggleButton(tr("Regex"), this);
    d_->regex->setControlSize(small);
    d_->regex->setAccessibleName(tr("Use regular expression"));
    d_->matchesOnly = new FluentToggleButton(tr("Matches only"), this);
    d_->matchesOnly->setControlSize(small);
    d_->matchLabel = new FluentLabel(this);
    d_->matchLabel->setTextStyle(FluentTextStyle::Caption1);
    d_->matchLabel->setAccessibleName(tr("Search match position"));
    d_->previous = button({});
    d_->previous->setIconName(FluentIcons::name(Id::ChevronUp));
    d_->previous->setAccessibleName(tr("Previous match"));
    d_->previous->setToolTip(d_->previous->accessibleName());
    d_->next = button({});
    d_->next->setIconName(FluentIcons::name(Id::ChevronDown));
    d_->next->setAccessibleName(tr("Next match"));
    d_->next->setToolTip(d_->next->accessibleName());
    searchBar->addWidget(d_->search, 1);
    searchBar->addWidget(d_->regex);
    searchBar->addWidget(d_->matchesOnly);
    searchBar->addWidget(d_->matchLabel);
    searchBar->addWidget(d_->previous);
    searchBar->addWidget(d_->next);
    layout->addWidget(view, 1);

    d_->search->installEventFilter(this);
    view->installEventFilter(this);
    connect(d_->search, &FluentSearchBox::textChanged, this, [this] { updateSearch(); });
    connect(d_->search, &FluentSearchBox::searchRequested, this, &FluentLogConsole::nextMatch);
    connect(d_->regex, &FluentToggleButton::toggled, this, [this] { updateSearch(); });
    connect(d_->matchesOnly, &FluentToggleButton::toggled, this, [this] { updateSearch(); });
    connect(d_->previous, &FluentButton::clicked, this, &FluentLogConsole::previousMatch);
    connect(d_->next, &FluentButton::clicked, this, &FluentLogConsole::nextMatch);
    connect(d_->latest, &FluentButton::clicked, this, &FluentLogConsole::jumpToLatest);
    connect(clearButton, &FluentButton::clicked, this, &FluentLogConsole::clear);
    auto* nextShortcut = new QShortcut(QKeySequence(Qt::Key_F3), this);
    auto* previousShortcut = new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3), this);
    nextShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    previousShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(nextShortcut, &QShortcut::activated, this, &FluentLogConsole::nextMatch);
    connect(previousShortcut, &QShortcut::activated, this, &FluentLogConsole::previousMatch);
    connect(view->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        if (!d_->updatingView)
            setFollowingLatest(value == d_->view->verticalScrollBar()->maximum());
    });
    connect(view->verticalScrollBar(), &QScrollBar::rangeChanged, this, [this](int, int maximum) {
        if (d_->following && !d_->updatingView)
            d_->view->verticalScrollBar()->setValue(maximum);
    });

    auto* menu = new FluentMenu(view);
    auto* copy = menu->addAction(tr("Copy selection"), this, &FluentLogConsole::copySelection);
    menu->addAction(tr("Clear logs"), this, &FluentLogConsole::clear);
    view->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(view, &QTableView::customContextMenuRequested, this, [view, menu, copy](const QPoint& pos) {
        copy->setEnabled(view->selectionModel()->hasSelection());
        menu->popup(view->viewport()->mapToGlobal(pos));
    });

    auto* timer = new QTimer(this);
    timer->setTimerType(Qt::PreciseTimer);
    connect(timer, &QTimer::timeout, this, &FluentLogConsole::flushPending);
    timer->start(16);
    d_->followLabel->setText(tr("Following latest"));
    d_->latest->setEnabled(false);
    updateStatus();
}

FluentLogConsole::~FluentLogConsole() = default;

void FluentLogConsole::append(Level level, const QString& source, const QString& message, const QDateTime& timestamp)
{
    QMutexLocker lock(&d_->mutex);
    if (static_cast<int>(d_->pending.size()) == d_->pendingCapacity)
        d_->pending.pop_front();
    d_->pending.push_back({level, source, message, timestamp});
}

void FluentLogConsole::flushPending()
{
    std::deque<Entry> batch;
    {
        QMutexLocker lock(&d_->mutex);
        if (d_->pending.empty())
            return;
        batch.swap(d_->pending);
    }
    {
        QScopedValueRollback<bool> update(d_->updatingView, true);
        const QPersistentModelIndex anchor = d_->model->index(d_->view->rowAt(0), 0);
        d_->model->append(batch);
        if (d_->following)
            d_->view->scrollToBottom();
        else if (anchor.isValid())
            d_->view->verticalScrollBar()->setValue(anchor.row());
        else
            d_->view->scrollToTop();
    }
    updateStatus();
}

int FluentLogConsole::capacity() const { return d_->model->entries.capacity(); }
int FluentLogConsole::entryCount() const { return d_->model->entries.size(); }
int FluentLogConsole::levelCount(Level level) const { return d_->model->counts[number(level)]; }
bool FluentLogConsole::isLevelVisible(Level level) const { return d_->model->enabled[number(level)]; }
bool FluentLogConsole::isColumnVisible(Column column) const { return !d_->view->isColumnHidden(number(column)); }
const QAbstractItemModel* FluentLogConsole::model() const { return d_->model; }

void FluentLogConsole::setCapacity(int value)
{
    value = qMax(1, value);
    if (capacity() == value)
        return;
    {
        QMutexLocker lock(&d_->mutex);
        d_->pendingCapacity = value;
        const auto discard = static_cast<int>(d_->pending.size()) - value;
        if (discard > 0)
            d_->pending.erase(d_->pending.begin(), d_->pending.begin() + discard);
    }
    {
        QScopedValueRollback<bool> update(d_->updatingView, true);
        d_->model->discard(qMax(0, entryCount() - value));
        d_->model->entries.setCapacity(value);
        if (d_->following)
            d_->view->scrollToBottom();
    }
    updateStatus();
    emit capacityChanged(value);
}

void FluentLogConsole::setLevelVisible(Level level, bool visible)
{
    const int i = number(level);
    if (d_->model->enabled[i] == visible)
        return;
    d_->model->enabled[i] = visible;
    {
        const QSignalBlocker block(d_->levels[i]);
        d_->levels[i]->setChecked(visible);
    }
    updateSearch(true);
}

void FluentLogConsole::setColumnVisible(Column column, bool visible)
{
    d_->view->setColumnHidden(number(column), !visible);
}

void FluentLogConsole::setSearchText(const QString& text) { d_->search->setText(text); }
void FluentLogConsole::setRegexEnabled(bool enabled) { d_->regex->setChecked(enabled); }
void FluentLogConsole::setFilterToMatches(bool enabled) { d_->matchesOnly->setChecked(enabled); }
int FluentLogConsole::matchCount() const { return static_cast<int>(d_->model->matches.size()); }
int FluentLogConsole::currentMatch() const { return d_->model->activeMatch + 1; }
bool FluentLogConsole::isFollowingLatest() const { return d_->following; }

void FluentLogConsole::updateSearch(bool levelsChanged)
{
    auto* model = d_->model;
    const bool updateRows = levelsChanged || model->onlyMatches || d_->matchesOnly->isChecked();
    model->query = d_->search->text();
    model->regex = d_->regex->isChecked();
    model->onlyMatches = d_->matchesOnly->isChecked();
    model->expression = model->regex ? QRegularExpression(model->query, QRegularExpression::CaseInsensitiveOption)
                                    : QRegularExpression();
    const bool valid = model->expression.isValid();
    if (model->regex && valid)
        model->expression.optimize();
    d_->search->setValidation(valid ? FluentValidation::None : FluentValidation::Error);
    d_->search->setToolTip(valid ? QString() : tr("Invalid regular expression"));
    if (updateRows) {
        QScopedValueRollback<bool> update(d_->updatingView, true);
        const int top = d_->view->rowAt(0);
        const qint64 anchor = top < 0 ? 0 : model->serialAt(top);
        model->rebuild(true);
        if (d_->following)
            d_->view->scrollToBottom();
        else {
            d_->view->doItemsLayout();
            d_->view->verticalScrollBar()->setValue(model->rowFor(anchor));
        }
    } else {
        model->rebuild(false);
        d_->view->viewport()->update();
    }
    updateStatus();
}

void FluentLogConsole::updateStatus()
{
    for (int i = 0; i < static_cast<int>(d_->levels.size()); ++i) {
        auto* button = d_->levels[i];
        const auto label = QStringLiteral("%1 %2").arg(levelName(i)).arg(d_->model->counts[i]);
        if (button->text() != label) {
            button->setText(label);
            button->setAccessibleName(label);
        }
    }
    const int current = currentMatch();
    const int total = matchCount();
    d_->matchLabel->setText(QStringLiteral("%1 / %2").arg(current).arg(total));
    d_->previous->setEnabled(total > 0);
    d_->next->setEnabled(total > 0);
    if (d_->lastMatch != current || d_->lastTotal != total) {
        d_->lastMatch = current;
        d_->lastTotal = total;
        emit matchesChanged(current, total);
    }
}

void FluentLogConsole::navigateMatch(int direction)
{
    const int total = matchCount();
    if (total == 0)
        return;
    auto* model = d_->model;
    const int previous = model->activeMatch;
    model->activeMatch = previous < 0 ? (direction > 0 ? 0 : total - 1)
                                     : (previous + direction + total) % total;
    const int row = model->rowFor(model->matches[model->activeMatch].serial);
    const int column = d_->view->horizontalHeader()->logicalIndexAt(0);
    if (column >= 0)
        d_->view->scrollTo(model->index(row, column));
    d_->view->viewport()->update();
    updateStatus();
}

void FluentLogConsole::nextMatch() { navigateMatch(1); }
void FluentLogConsole::previousMatch() { navigateMatch(-1); }

void FluentLogConsole::setFollowingLatest(bool following)
{
    if (d_->following == following)
        return;
    d_->following = following;
    d_->followLabel->setText(following ? tr("Following latest") : tr("Auto-scroll paused"));
    d_->latest->setEnabled(!following);
    emit followingLatestChanged(following);
}

void FluentLogConsole::jumpToLatest()
{
    d_->view->scrollToBottom();
    setFollowingLatest(true);
}

QString FluentLogConsole::selectedText() const
{
    auto rows = d_->view->selectionModel()->selectedRows();
    std::sort(rows.begin(), rows.end(), [](const QModelIndex& a, const QModelIndex& b) { return a.row() < b.row(); });
    QStringList lines;
    lines.reserve(rows.size());
    for (const auto& index : rows) {
        const auto& entry = d_->model->entryAt(index.row());
        lines.append(QStringLiteral("%1\t%2\t%3\t%4").arg(entry.timestamp.toString(QLatin1String(timestampFormat)),
                     levelName(number(entry.level)), entry.source, entry.message));
    }
    return lines.join(QLatin1Char('\n'));
}

void FluentLogConsole::copySelection()
{
    const auto text = selectedText();
    if (!text.isEmpty())
        QApplication::clipboard()->setText(text);
}

void FluentLogConsole::clear()
{
    {
        QMutexLocker lock(&d_->mutex);
        d_->pending.clear();
    }
    {
        QScopedValueRollback<bool> update(d_->updatingView, true);
        d_->model->clear();
        d_->view->scrollToBottom();
    }
    setFollowingLatest(true);
    updateStatus();
}

bool FluentLogConsole::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (watched == d_->view && key->matches(QKeySequence::Copy)) {
            copySelection();
            return true;
        }
        if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) &&
            (watched == d_->search || (watched == d_->view && matchCount() > 0))) {
            if (key->modifiers().testFlag(Qt::ShiftModifier))
                previousMatch();
            else
                nextMatch();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

}} // namespace vizkit::fluent
