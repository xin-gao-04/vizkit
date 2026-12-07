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
#include <QElapsedTimer>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMutex>
#include <QPointer>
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
#include <climits>
#include <deque>
#include <iterator>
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

struct MatchRange {
    int start;
    int length;
};

struct SearchQuery {
    QString text;
    QRegularExpression expression;
    bool regex = false;
    bool onlyMatches = false;

    template<class Visitor>
    void visit(const QString& message, Visitor visitor) const
    {
        if (text.isEmpty() || !expression.isValid())
            return;
        if (regex) {
            auto results = expression.globalMatch(message);
            while (results.hasNext()) {
                const auto match = results.next();
                if (!visitor(MatchRange{match.capturedStart(), match.capturedLength()}))
                    break;
            }
        } else {
            int start = 0;
            while ((start = message.indexOf(text, start, Qt::CaseInsensitive)) != -1) {
                if (!visitor(MatchRange{start, text.size()}))
                    break;
                start += text.size();
            }
        }
    }
};

struct MatchedRow {
    qint64 serial;
    qint64 end; // Cumulative occurrence count through the end of this row.
};

struct MatchIndex {
    std::deque<MatchedRow> rows;
    qint64 first = 0;
    qint64 active = -1;

    qint64 end() const { return rows.empty() ? first : rows.back().end; }
    qint64 count() const { return end() - first; }

    void discardBefore(qint64 serial)
    {
        while (!rows.empty() && rows.front().serial < serial) {
            first = rows.front().end;
            rows.pop_front();
        }
        if (active < first)
            active = -1;
    }

    std::deque<MatchedRow>::const_iterator find(qint64 serial) const
    {
        const auto row = std::lower_bound(rows.begin(), rows.end(), serial,
            [](const MatchedRow& item, qint64 value) { return item.serial < value; });
        return row != rows.end() && row->serial == serial ? row : rows.end();
    }

    int activeInRow(std::deque<MatchedRow>::const_iterator row) const
    {
        const qint64 start = row == rows.begin() ? first : std::prev(row)->end;
        return active >= start && active < row->end ? static_cast<int>(active - start) : -1;
    }

    qint64 activeSerial() const
    {
        return std::upper_bound(rows.begin(), rows.end(), active,
            [](qint64 value, const MatchedRow& row) { return value < row.end; })->serial;
    }
};

struct SearchJob {
    SearchQuery query;
    MatchIndex matches;
    std::deque<qint64> visible;
    qint64 next = 0;
    bool updateRows = false;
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

    qint64 firstSerial() const { return first_; }

    void append(std::deque<Entry>& batch)
    {
        const int count = static_cast<int>(batch.size());
        discard(qMax(0, entries.size() - (entries.capacity() - count)));

        std::vector<qint64> added;
        added.reserve(batch.size());
        for (auto& entry : batch) {
            const qint64 serial = first_ + entries.size();
            ++counts[number(entry.level)];
            if (include(serial, entry, query, matches))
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
        matches.discardBefore(first);
        if (removedRows)
            endRemoveRows();
    }

    bool scan(SearchJob& job, bool sliced) const
    {
        QElapsedTimer elapsed;
        if (sliced)
            elapsed.start();
        job.matches.discardBefore(first_);
        while (!job.visible.empty() && job.visible.front() < first_)
            job.visible.pop_front();
        job.next = qMax(job.next, first_);
        const auto end = first_ + entries.size();
        for (; job.next < end;) {
            const auto serial = job.next++;
            if (include(serial, entries.at(static_cast<int>(serial - first_)), job.query, job.matches) &&
                job.updateRows)
                job.visible.push_back(serial);
            if (sliced && elapsed.hasExpired(4))
                break;
        }
        return job.next == end;
    }

    void publish(SearchJob&& job)
    {
        if (job.updateRows)
            beginResetModel();
        query = std::move(job.query);
        matches = std::move(job.matches);
        if (job.updateRows) {
            visible_.swap(job.visible);
            endResetModel();
        }
    }

    void clear()
    {
        beginResetModel();
        first_ += entries.size();
        entries.clear();
        visible_.clear();
        matches = {};
        counts.fill(0);
        endResetModel();
    }

    FluentRingBuffer<Entry> entries{initialCapacity};
    std::array<int, levelKinds> counts{};
    std::array<bool, levelKinds> enabled{{true, true, true, true, true}};
    SearchQuery query;
    MatchIndex matches;

private:
    bool include(qint64 serial, const Entry& entry, const SearchQuery& search, MatchIndex& index) const
    {
        if (!enabled[number(entry.level)])
            return false;
        if (search.text.isEmpty() || !search.expression.isValid())
            return true;

        int count = 0;
        search.visit(entry.message, [&](MatchRange) {
            ++count;
            return true;
        });
        if (count)
            index.rows.push_back({serial, index.end() + count});
        return !search.onlyMatches || count > 0;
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
        if (index.column() == number(Column::Message) && !model_->matches.rows.empty())
            paintMessage(*painter, bounds, text, font, index.row());
        else
            painter->drawText(bounds, Qt::AlignLeft | Qt::AlignVCenter,
                              Draw::elide(QFontMetrics(font), text, bounds.width()));
        if (option.state.testFlag(QStyle::State_HasFocus))
            Draw::focusRing(*painter, option.rect, T::radius(FluentRadius::Small), tokens());
        painter->restore();
    }

private:
    void paintMessage(QPainter& painter, const QRect& bounds, const QString& text,
                      const QFont& font, int row) const
    {
        if (bounds.width() <= 0)
            return;
        const auto& matches = model_->matches;
        const auto matchedRow = matches.find(model_->serialAt(row));
        const QFontMetrics metrics(font);
        if (matchedRow == matches.rows.end()) {
            painter.drawText(bounds, Qt::AlignVCenter | Qt::AlignLeft, Draw::elide(metrics, text, bounds.width()));
            return;
        }

        const auto& message = model_->entryAt(row).message;
        const int active = matches.activeInRow(matchedRow);
        const QString ellipsis(QChar(0x2026));
        QString display = Draw::elide(metrics, text, bounds.width());
        int offset = 0;
        int prefix = 0;
        if (active >= 0 && display != text) {
            int occurrence = 0;
            model_->query.visit(message, [&](MatchRange match) {
                if (occurrence++ != active)
                    return true;
                if (match.start >= display.size() - 1) {
                    offset = match.start;
                    prefix = 1;
                    display = ellipsis + Draw::elide(metrics, text.mid(offset),
                                                    bounds.width() - metrics.horizontalAdvance(ellipsis));
                }
                return false;
            });
        }
        const int visibleEnd = offset + display.size() - prefix -
                               (display.size() - prefix < text.size() - offset ? 1 : 0);
        QVector<QTextLayout::FormatRange> ranges;
        QVector<QPair<int, QColor>> carets;
        int occurrence = 0;
        model_->query.visit(message, [&](MatchRange match) {
            if (match.start > visibleEnd)
                return false;
            const bool current = occurrence++ == active;
            if (match.length == 0 && match.start >= offset) {
                carets.append({match.start - offset + prefix, color(current ? C::BrandStroke1 : C::WarningStroke)});
                return true;
            }
            const int from = qMax(offset, match.start);
            const int to = qMin(visibleEnd, match.start + match.length);
            if (to <= from)
                return true;
            QTextLayout::FormatRange range;
            range.start = from - offset + prefix;
            range.length = to - from;
            range.format.setForeground(color(current ? C::NeutralForegroundOnBrand : C::WarningForeground));
            range.format.setBackground(color(current ? C::BrandBackground : C::WarningBackground));
            ranges.append(range);
            return true;
        });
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
    bool flushScheduled = false;
    QTimer* flushTimer;
    QTimer* searchTimer;
    std::unique_ptr<SearchJob> searchJob;
    int pendingNavigation = 0;
    int deferredCapacity = 0;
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
    setAutoFillBackground(true);
    const auto applyTheme = [this, view] {
        setPalette(tokens().widgetPalette());
        view->horizontalHeader()->viewport()->update();
    };
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, applyTheme);
    applyTheme();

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
    connect(d_->search, &FluentSearchBox::textChanged, this, [this] { scheduleSearch(120); });
    connect(d_->search, &FluentSearchBox::searchRequested, this, &FluentLogConsole::nextMatch);
    connect(d_->regex, &FluentToggleButton::toggled, this, [this] { scheduleSearch(0); });
    connect(d_->matchesOnly, &FluentToggleButton::toggled, this, [this] { scheduleSearch(0); });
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

    d_->flushTimer = new QTimer(this);
    d_->flushTimer->setSingleShot(true);
    d_->flushTimer->setTimerType(Qt::PreciseTimer);
    d_->flushTimer->setInterval(16);
    connect(d_->flushTimer, &QTimer::timeout, this, [this] { drainPending(true); });
    d_->searchTimer = new QTimer(this);
    d_->searchTimer->setSingleShot(true);
    connect(d_->searchTimer, &QTimer::timeout, this, &FluentLogConsole::processSearch);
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
    if (!d_->flushScheduled) {
        d_->flushScheduled = true;
        QMetaObject::invokeMethod(this, [this] { d_->flushTimer->start(); }, Qt::QueuedConnection);
    }
}

void FluentLogConsole::flushPending()
{
    drainPending(false);
}

void FluentLogConsole::drainPending(bool scheduled)
{
    if (d_->updatingView) {
        if (scheduled)
            d_->flushTimer->start();
        return;
    }
    std::deque<Entry> batch;
    {
        QMutexLocker lock(&d_->mutex);
        if (scheduled)
            d_->flushScheduled = false;
        if (d_->pending.empty())
            return;
        batch.swap(d_->pending);
    }
    {
        QScopedValueRollback<bool> update(d_->updatingView, true);
        const QPersistentModelIndex anchor = d_->model->index(d_->view->rowAt(0), 0);
        d_->model->append(batch);
        if (d_->following) {
            d_->view->scrollToBottom();
        } else {
            d_->view->doItemsLayout();
            d_->view->verticalScrollBar()->setValue(anchor.isValid() ? anchor.row() : 0);
        }
    }
    const QPointer<FluentLogConsole> alive(this);
    reconcileFollowing();
    if (alive)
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
    if (d_->updatingView) {
        if (!d_->deferredCapacity) {
            QMetaObject::invokeMethod(this, [this] {
                const int requested = d_->deferredCapacity;
                d_->deferredCapacity = 0;
                if (requested)
                    setCapacity(requested);
            }, Qt::QueuedConnection);
        }
        d_->deferredCapacity = value;
        return;
    }
    d_->deferredCapacity = 0;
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
        const QPersistentModelIndex anchor = d_->model->index(d_->view->rowAt(0), 0);
        d_->model->discard(qMax(0, entryCount() - value));
        d_->model->entries.setCapacity(value);
        if (d_->following) {
            d_->view->scrollToBottom();
        } else {
            d_->view->doItemsLayout();
            d_->view->verticalScrollBar()->setValue(anchor.isValid() ? anchor.row() : 0);
        }
    }
    const QPointer<FluentLogConsole> alive(this);
    reconcileFollowing();
    if (alive)
        updateStatus();
    if (alive && capacity() == value)
        emit capacityChanged(value);
}

void FluentLogConsole::setLevelVisible(Level level, bool visible)
{
    if (d_->updatingView) {
        QMetaObject::invokeMethod(this, [this, level, visible] { setLevelVisible(level, visible); },
                                  Qt::QueuedConnection);
        return;
    }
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

void FluentLogConsole::setSearchText(const QString& text)
{
    if (d_->search->text() == text)
        return;
    const QPointer<FluentLogConsole> alive(this);
    d_->search->setText(text);
    if (alive)
        updateSearch();
}

void FluentLogConsole::setRegexEnabled(bool enabled)
{
    if (d_->regex->isChecked() == enabled)
        return;
    const QPointer<FluentLogConsole> alive(this);
    d_->regex->setChecked(enabled);
    if (alive)
        updateSearch();
}

void FluentLogConsole::setFilterToMatches(bool enabled)
{
    if (d_->matchesOnly->isChecked() == enabled)
        return;
    const QPointer<FluentLogConsole> alive(this);
    d_->matchesOnly->setChecked(enabled);
    if (alive)
        updateSearch();
}

int FluentLogConsole::matchCount() const
{
    return static_cast<int>(qMin<qint64>(d_->model->matches.count(), INT_MAX));
}

int FluentLogConsole::currentMatch() const
{
    const auto& matches = d_->model->matches;
    return matches.active < 0 ? 0 :
        static_cast<int>(qMin<qint64>(matches.active - matches.first + 1, INT_MAX));
}

bool FluentLogConsole::isFollowingLatest() const { return d_->following; }

void FluentLogConsole::scheduleSearch(int delay)
{
    d_->searchJob.reset();
    d_->pendingNavigation = 0;
    d_->searchTimer->start(delay);
}

void FluentLogConsole::startSearch(bool levelsChanged)
{
    d_->searchJob.reset(new SearchJob);
    auto& job = *d_->searchJob;
    job.next = d_->model->firstSerial();
    job.query.text = d_->search->text();
    job.query.regex = d_->regex->isChecked();
    job.query.onlyMatches = d_->matchesOnly->isChecked();
    job.updateRows = levelsChanged || d_->model->query.onlyMatches || job.query.onlyMatches;
    if (job.query.regex) {
        job.query.expression = QRegularExpression(job.query.text, QRegularExpression::CaseInsensitiveOption);
        if (job.query.expression.isValid())
            job.query.expression.optimize();
    }
}

void FluentLogConsole::updateSearch(bool levelsChanged)
{
    if (d_->updatingView) {
        scheduleSearch(0);
        return;
    }
    d_->searchTimer->stop();
    startSearch(levelsChanged);
    d_->model->scan(*d_->searchJob, false);
    publishSearch();
}

void FluentLogConsole::processSearch()
{
    if (d_->updatingView) {
        d_->searchTimer->start(16);
        return;
    }
    if (!d_->searchJob)
        startSearch(false);
    if (d_->model->scan(*d_->searchJob, true))
        publishSearch();
    else
        d_->searchTimer->start(0);
}

void FluentLogConsole::publishSearch()
{
    auto job = std::move(d_->searchJob);
    auto* model = d_->model;
    const bool valid = job->query.expression.isValid();
    const int navigation = d_->pendingNavigation;
    d_->pendingNavigation = 0;
    if (job->updateRows) {
        QScopedValueRollback<bool> update(d_->updatingView, true);
        const int top = d_->view->rowAt(0);
        const qint64 anchor = top < 0 ? 0 : model->serialAt(top);
        model->publish(std::move(*job));
        if (d_->following)
            d_->view->scrollToBottom();
        else {
            d_->view->doItemsLayout();
            d_->view->verticalScrollBar()->setValue(model->rowFor(anchor));
        }
    } else {
        model->publish(std::move(*job));
        d_->view->viewport()->update();
    }
    const QPointer<FluentLogConsole> alive(this);
    d_->search->setToolTip(valid ? QString() : tr("Invalid regular expression"));
    d_->search->setValidation(valid ? FluentValidation::None : FluentValidation::Error);
    if (!alive)
        return;
    reconcileFollowing();
    if (!alive)
        return;
    if (navigation && matchCount())
        navigateMatch(navigation);
    else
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
    if (d_->updatingView) {
        QMetaObject::invokeMethod(this, [this, direction] { navigateMatch(direction); }, Qt::QueuedConnection);
        return;
    }
    if (d_->searchTimer->isActive() || d_->searchJob) {
        d_->pendingNavigation = direction;
        d_->searchTimer->start(0);
        return;
    }
    auto& matches = d_->model->matches;
    if (!matches.count())
        return;
    const auto first = matches.first;
    const auto last = matches.end() - 1;
    matches.active = direction > 0
        ? (matches.active < first || matches.active == last ? first : matches.active + 1)
        : (matches.active <= first ? last : matches.active - 1);
    const int row = d_->model->rowFor(matches.activeSerial());
    int column = number(Column::Message);
    if (!isColumnVisible(Column::Message)) {
        const auto* header = d_->view->horizontalHeader();
        column = -1;
        for (int i = 0; i < header->count(); ++i) {
            const int candidate = header->logicalIndex(i);
            if (!header->isSectionHidden(candidate)) {
                column = candidate;
                break;
            }
        }
    }
    if (column >= 0) {
        QScopedValueRollback<bool> update(d_->updatingView, true);
        d_->view->scrollTo(d_->model->index(row, column));
    }
    d_->view->viewport()->update();
    const QPointer<FluentLogConsole> alive(this);
    reconcileFollowing();
    if (alive)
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

void FluentLogConsole::reconcileFollowing()
{
    const auto* bar = d_->view->verticalScrollBar();
    setFollowingLatest(bar->value() == bar->maximum());
}

void FluentLogConsole::jumpToLatest()
{
    {
        QScopedValueRollback<bool> update(d_->updatingView, true);
        d_->view->scrollToBottom();
    }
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
                     levelName(number(entry.level)), singleLine(entry.source), singleLine(entry.message)));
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
    if (d_->updatingView) {
        QMetaObject::invokeMethod(this, &FluentLogConsole::clear, Qt::QueuedConnection);
        return;
    }
    {
        QMutexLocker lock(&d_->mutex);
        d_->pending.clear();
    }
    {
        QScopedValueRollback<bool> update(d_->updatingView, true);
        d_->model->clear();
        d_->view->scrollToBottom();
    }
    const QPointer<FluentLogConsole> alive(this);
    setFollowingLatest(true);
    if (alive)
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
