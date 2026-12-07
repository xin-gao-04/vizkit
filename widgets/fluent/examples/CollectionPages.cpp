#include "GalleryPages.h"
#include <vizkit/fluent/Fluent.h>

#include <QDateTime>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>

namespace gallery {
namespace {

using namespace vizkit::fluent;
using Id = FluentIcons::Id;
using Size = FluentSize;
using Field = FluentFieldAppearance;

constexpr int largeDataset = 5000;

QString icon(Id id) { return FluentIcons::name(id); }

QStandardItemModel* optionModel(QObject* parent)
{
    const struct { const char* title; const char* detail; const char* group; Id id; } choices[] = {
        {"Lumen Garden", "Glasshouse and seed archive", "Gardens", Id::Home},
        {"Juniper Terrace", "Roof planters and quiet paths", "Gardens", Id::Star},
        {"Mosslight Court", "Fern collection and reading room", "Gardens", Id::Folder},
        {"Amber Workshop", "Model making and paper craft", "Studios", Id::Settings},
        {"Paper Lantern Studio", "Printmaking workspace", "Studios", Id::File},
        {"Silver Loom", "Weaving room, members only", "Studios", Id::Info}
    };
    auto* model = new QStandardItemModel(parent);
    for (const auto& choice : choices) {
        auto* item = new QStandardItem(QString::fromLatin1(choice.title));
        item->setData(QString::fromLatin1(choice.detail), SecondaryTextRole);
        item->setData(QString::fromLatin1(choice.group), GroupRole);
        item->setData(icon(choice.id), IconNameRole);
        if (choice.id == Id::Info)
            item->setEnabled(false);
        model->appendRow(item);
    }
    return model;
}

template<class Picker>
Picker* variant(QVBoxLayout* body, const QString& label, Size size, Field appearance)
{
    auto* text = new FluentLabel(label);
    text->setTextStyle(FluentTextStyle::Caption1);
    text->setTone(FluentLabel::Tone::Secondary);
    auto* picker = new Picker;
    picker->setAccessibleName(label);
    picker->setControlSize(size);
    picker->setAppearance(appearance);
    body->addWidget(text);
    body->addWidget(picker);
    return picker;
}

class GardenTreeModel final : public QStandardItemModel
{
public:
    explicit GardenTreeModel(QObject* parent) : QStandardItemModel(parent)
    {
        auto* garden = new QStandardItem(QStringLiteral("Lumen Garden"));
        garden->setData(2, CountRole);
        garden->setData(QStringLiteral("Collection"), AsideTextRole);
        garden->appendRow(new QStandardItem(QStringLiteral("Glasshouse plan")));
        auto* seeds = new QStandardItem(QStringLiteral("Seed manifest"));
        seeds->setCheckable(true);
        seeds->setCheckState(Qt::Checked);
        garden->appendRow(seeds);
        appendRow(garden);
        auto* archive = new QStandardItem(QStringLiteral("Juniper archive"));
        archive->setData(QStringLiteral("On demand"), AsideTextRole);
        appendRow(archive);
        archive_ = archive->index();
        auto* file = new QStandardItem(QStringLiteral("Seasonal notes for the Mosslight Court reading room"));
        file->setCheckable(true);
        appendRow(file);
    }

    bool hasChildren(const QModelIndex& parent = QModelIndex()) const override
    {
        return (parent.isValid() && parent == archive_) || QStandardItemModel::hasChildren(parent);
    }

    bool canFetchMore(const QModelIndex& parent) const override
    {
        return parent.isValid() && parent == archive_ && !requested_;
    }

    void fetchMore(const QModelIndex& parent) override
    {
        if (!canFetchMore(parent))
            return;
        requested_ = true;
        auto* folder = itemFromIndex(parent);
        auto* loading = new QStandardItem(QStringLiteral("Loading archive…"));
        loading->setData(true, LoadingRole);
        loading->setSelectable(false);
        folder->appendRow(loading);
        QTimer::singleShot(850, this, [this] {
            if (auto* item = itemFromIndex(archive_)) {
                item->removeRow(0);
                item->appendRow(new QStandardItem(QStringLiteral("Lantern sketches")));
                item->appendRow(new QStandardItem(QStringLiteral("Terrace planting notes")));
                item->setData(2, CountRole);
            }
        });
    }

private:
    QPersistentModelIndex archive_;
    bool requested_ = false;
};

class StudioGridModel final : public QAbstractTableModel
{
public:
    explicit StudioGridModel(int rows, QObject* parent = nullptr)
        : QAbstractTableModel(parent), rows_(rows), now_(QDateTime::currentDateTime())
    {
    }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : rows_; }
    int columnCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : 6; }

    QVariant headerData(int section, Qt::Orientation direction, int role) const override
    {
        const char* headers[] = {"Coordinator", "Catalog item", "Pieces", "State", "Updated", "Progress"};
        if (direction == Qt::Horizontal && role == Qt::DisplayRole && section >= 0 && section < 6)
            return QString::fromLatin1(headers[section]);
        return QAbstractTableModel::headerData(section, direction, role);
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid())
            return {};
        const char* people[] = {"Ari Vale", "Iona Fable", "Nia Reed", "Milo Haze"};
        const char* initials[] = {"AV", "IF", "NR", "MH"};
        const char* states[] = {"Ready", "Review", "Draft"};
        const FluentStatus tones[] = {FluentStatus::Success, FluentStatus::Warning, FluentStatus::Neutral};
        const FluentCellKind kinds[] = {FluentCellKind::Avatar, FluentCellKind::Text, FluentCellKind::Number,
            FluentCellKind::Status, FluentCellKind::RelativeTime, FluentCellKind::Progress};
        const int r = index.row();
        const int c = index.column();
        if (role == CellKindRole)
            return static_cast<int>(kinds[c]);
        if (role == AvatarTextRole && c == 0)
            return QString::fromLatin1(initials[r % 4]);
        if (role == StatusRole && c == 3)
            return static_cast<int>(tones[r % 3]);
        if (role != Qt::DisplayRole && role != SortValueRole && role != CellValueRole)
            return {};
        switch (c) {
        case 0: return QString::fromLatin1(people[r % 4]);
        case 1: return QStringLiteral("Lantern study %1").arg(r + 1, 4, 10, QLatin1Char('0'));
        case 2: return ((r + 9) * 31) % 340;
        case 3: return QString::fromLatin1(states[r % 3]);
        case 4: return now_.addSecs(-420LL - r * 190LL);
        case 5: return (r * 29 + 38) % 101;
        default: return {};
        }
    }

private:
    int rows_;
    QDateTime now_;
};

class ParticipantModel final : public QAbstractListModel
{
public:
    explicit ParticipantModel(QObject* parent) : QAbstractListModel(parent) {}
    int rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : largeDataset; }
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid())
            return {};
        const char* names[] = {"Iona Fable", "Nia Reed", "Ari Vale", "Milo Haze"};
        const char* initials[] = {"IF", "NR", "AV", "MH"};
        const char* details[] = {"Glasshouse volunteer", "Print studio member", "Seed archive curator", "Terrace caretaker"};
        const int person = index.row() % 4;
        if (role == Qt::DisplayRole)
            return QStringLiteral("%1 · %2").arg(QString::fromLatin1(names[person])).arg(index.row() + 1, 4, 10, QLatin1Char('0'));
        if (role == SecondaryTextRole)
            return QString::fromLatin1(details[person]);
        if (role == AvatarTextRole)
            return QString::fromLatin1(initials[person]);
        return {};
    }
};

FluentDataGrid* gridSample(QVBoxLayout* body, int rows, Size size)
{
    auto* grid = new FluentDataGrid;
    grid->setControlSize(size);
    grid->setAccessibleName(QStringLiteral("Fictional studio catalog"));
    grid->setModel(new StudioGridModel(rows, grid));
    grid->setFixedHeight(128);
    body->addWidget(grid);
    return grid;
}

} // namespace

void comboBoxes(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("Choose a studio or garden"),
                             QStringLiteral("Open the list to see groups, icons and a second line of text."));
    auto* single = variant<FluentComboBox>(body, QStringLiteral("Outline · medium"), Size::Medium, Field::Outline);
    single->setModel(optionModel(single));
    single->setCurrentIndex(0);
    single->setObjectName(QStringLiteral("gallery-picker-sample"));
    auto* multi = variant<FluentComboBox>(body, QStringLiteral("Filled · small · multiple"), Size::Small, Field::Filled);
    multi->setModel(optionModel(multi));
    multi->setMultiSelect(true);
    multi->setSelectedIndexes({multi->model()->index(1, 0), multi->model()->index(3, 0)});
    auto* invalid = variant<FluentComboBox>(body, QStringLiteral("Underline · large · required"), Size::Large, Field::Underline);
    invalid->setModel(optionModel(invalid));
    invalid->setPlaceholderText(QStringLiteral("Select a meeting place"));
    invalid->setValidation(FluentValidation::Error);
    auto* disabled = variant<FluentComboBox>(body, QStringLiteral("Disabled"), Size::Medium, Field::Outline);
    disabled->setPlaceholderText(QStringLiteral("Room assignments are closed"));
    disabled->setEnabled(false);
}

void autoCompletes(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("Find and select a place"),
                             QStringLiteral("Try “garden” or “paper”, then use the arrow keys and Enter."));
    auto* single = variant<FluentAutoComplete>(body, QStringLiteral("Outline · medium"), Size::Medium, Field::Outline);
    single->setModel(optionModel(single));
    single->setText(QStringLiteral("paper"));
    single->setObjectName(QStringLiteral("gallery-picker-sample"));
    auto* multi = variant<FluentAutoComplete>(body, QStringLiteral("Filled · large · removable tags"), Size::Large, Field::Filled);
    multi->setModel(optionModel(multi));
    multi->setMultiSelect(true);
    multi->setSelectedIndexes({multi->model()->index(0, 0), multi->model()->index(3, 0)});
    auto* invalid = variant<FluentAutoComplete>(body, QStringLiteral("Underline · small · no matches"), Size::Small, Field::Underline);
    invalid->setModel(optionModel(invalid));
    invalid->setText(QStringLiteral("Cloudbridge"));
    invalid->setValidation(FluentValidation::Error);
    auto* loading = variant<FluentAutoComplete>(body, QStringLiteral("Open to see loading"), Size::Medium, Field::Outline);
    loading->setLoading(true);
    auto* disabled = variant<FluentAutoComplete>(body, QStringLiteral("Disabled"), Size::Medium, Field::Filled);
    disabled->setItems({QStringLiteral("Mosslight Court")});
    disabled->setCurrentIndex(0);
    disabled->setEnabled(false);
}

void treeViews(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("Garden files"),
                             QStringLiteral("Expand Juniper archive to fetch its files. Select a row and use arrow keys to browse."));
    auto* views = new QHBoxLayout;
    body->addLayout(views);
    const FluentTreeView::Appearance appearances[] = {FluentTreeView::Appearance::Subtle,
        FluentTreeView::Appearance::SubtleAlpha, FluentTreeView::Appearance::Transparent};
    const Size sizes[] = {Size::Medium, Size::Small, Size::Large};
    const char* names[] = {"Subtle", "Subtle alpha", "Transparent"};
    FluentTreeView* primary = nullptr;
    for (int i = 0; i < 3; ++i) {
        auto* column = new QVBoxLayout;
        column->addWidget(new FluentLabel(QString::fromLatin1(names[i])));
        auto* tree = new FluentTreeView;
        tree->setAccessibleName(QString::fromLatin1(names[i]));
        tree->setModel(new GardenTreeModel(tree));
        tree->setControlSize(sizes[i]);
        tree->setAppearance(appearances[i]);
        tree->setIndentGuidesVisible(i != 2);
        tree->setCheckBoxesVisible(i != 2);
        tree->setFixedHeight(206);
        const auto garden = tree->model()->index(0, 0);
        tree->expand(garden);
        tree->setCurrentIndex(tree->model()->index(0, 0, garden));
        column->addWidget(tree);
        views->addLayout(column, 1);
        if (i == 0)
            primary = tree;
    }
    auto* tools = new QHBoxLayout;
    auto* expand = new FluentButton(QStringLiteral("Expand all"));
    auto* collapse = new FluentButton(QStringLiteral("Collapse all"));
    tools->addWidget(expand);
    tools->addWidget(collapse);
    tools->addStretch();
    body->addLayout(tools);
    QObject::connect(expand, &FluentButton::clicked, primary, &FluentTreeView::expandAll);
    QObject::connect(collapse, &FluentButton::clicked, primary, &FluentTreeView::collapseAll);
}

void dataGrids(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("Studio catalog · 5,000 fictional rows"),
                             QStringLiteral("Click a heading to sort. Drag its edge to resize. Use the first column to select rows."));
    auto* grid = gridSample(body, largeDataset, Size::Medium);
    grid->setFixedHeight(312);
    grid->setSelectionColumnVisible(true);
    const int widths[] = {133, 148, 70, 95, 110, 113};
    for (int column = 0; column < 6; ++column)
        grid->setColumnWidth(column, widths[column]);
    grid->sortByColumn(1, Qt::AscendingOrder);
    grid->selectRow(1);
    auto* small = samplePanel(page, QStringLiteral("Small · empty"));
    auto* empty = gridSample(small, 0, Size::Small);
    empty->emptyState()->setTitle(QStringLiteral("No catalog entries"));
    auto* large = samplePanel(page, QStringLiteral("Large · loading"));
    gridSample(large, 12, Size::Large)->setLoading(true);
}

void listViews(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("Studio directory · 5,000 fictional rows"),
                             QStringLiteral("Use Shift for a range or Ctrl to toggle individual entries."));
    auto* list = new FluentListView;
    list->setAccessibleName(QStringLiteral("Studio directory"));
    list->setModel(new ParticipantModel(list));
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setDividersVisible(true);
    list->setCurrentIndex(list->model()->index(1, 0));
    list->setFixedHeight(248);
    body->addWidget(list);
    auto* variants = samplePanel(page, QStringLiteral("Single selection and empty views"));
    auto* row = new QHBoxLayout;
    variants->addLayout(row);
    auto* small = new FluentListView;
    small->setAccessibleName(QStringLiteral("Single selection directory"));
    small->setControlSize(Size::Small);
    small->setModel(optionModel(small));
    small->setFixedHeight(152);
    row->addWidget(small);
    auto* empty = new FluentListView;
    empty->setAccessibleName(QStringLiteral("Empty profile list"));
    empty->setControlSize(Size::Large);
    empty->emptyState()->setDescription(QStringLiteral("New profiles will appear here."));
    empty->setFixedHeight(152);
    row->addWidget(empty);
}

void pagination(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("Paged catalog"),
                             QStringLiteral("Sorting applies to the full 5,000-row model. Each page shows eight rows."));
    auto* grid = new FluentDataGrid;
    grid->setAccessibleName(QStringLiteral("Paged studio catalog"));
    auto* records = new StudioGridModel(largeDataset, grid);
    auto* sorted = new QSortFilterProxyModel(grid);
    sorted->setSortRole(SortValueRole);
    sorted->setSourceModel(records);
    auto* proxy = new FluentPagingProxyModel(grid);
    proxy->setSourceModel(sorted);
    proxy->setPageSize(8);
    proxy->setPage(42);
    grid->setModel(proxy);
    grid->setFixedHeight(232);
    grid->setControlSize(Size::Small);
    body->addWidget(grid);
    auto* pages = new FluentPagination;
    pages->setControlSize(Size::Small);
    pages->setPageCount(proxy->pageCount());
    pages->setPage(proxy->page());
    QObject::connect(pages, &FluentPagination::pageChanged, proxy, &FluentPagingProxyModel::setPage);
    QObject::connect(proxy, &FluentPagingProxyModel::pageChanged, pages, &FluentPagination::setPage);
    QObject::connect(proxy, &FluentPagingProxyModel::pageCountChanged, pages, &FluentPagination::setPageCount);
    body->addWidget(pages);
    auto* variants = samplePanel(page, QStringLiteral("Large first page and disabled controls"));
    auto* first = new FluentPagination;
    first->setControlSize(Size::Large);
    first->setPageCount(4);
    variants->addWidget(first);
    auto* disabled = new FluentPagination;
    disabled->setPageCount(3);
    disabled->setPage(2);
    disabled->setEnabled(false);
    variants->addWidget(disabled);
}

void emptyStates(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("Empty folder and no results"));
    auto* row = new QHBoxLayout;
    body->addLayout(row);
    auto* folder = new FluentEmptyState;
    folder->setTitle(QStringLiteral("No saved sketches"));
    folder->setDescription(QStringLiteral("Sketches from Lantern Studio will appear here."));
    folder->setActionText(QStringLiteral("Show sample"));
    folder->setMinimumHeight(190);
    QObject::connect(folder, &FluentEmptyState::actionTriggered, folder, [folder] {
        const bool showing = folder->actionText() == QStringLiteral("Clear sample");
        folder->setTitle(showing ? QStringLiteral("No saved sketches") : QStringLiteral("Paper lantern sketch"));
        folder->setIconName(icon(showing ? Id::Folder : Id::File));
        folder->setActionText(showing ? QStringLiteral("Show sample") : QStringLiteral("Clear sample"));
    });
    row->addWidget(folder, 1);
    auto* search = new FluentEmptyState;
    search->setIconName(icon(Id::Search));
    search->setTitle(QStringLiteral("No matching studios"));
    search->setDescription(QStringLiteral("Try a shorter name or search for a garden."));
    row->addWidget(search, 1);
}

void skeletons(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("Profile placeholder"),
                             QStringLiteral("Shimmer pauses automatically when reduced motion is enabled."));
    auto* row = new QHBoxLayout;
    auto* circle = new FluentSkeleton;
    circle->setShape(FluentSkeleton::Shape::Circle);
    circle->setFixedSize(48, 48);
    row->addWidget(circle);
    auto* text = new QVBoxLayout;
    for (int width : {144, 224}) {
        auto* line = new FluentSkeleton;
        line->setShape(FluentSkeleton::Shape::TextLine);
        line->setFixedSize(width, 18);
        text->addWidget(line);
    }
    row->addLayout(text);
    row->addStretch();
    body->addLayout(row);
    auto* still = samplePanel(page, QStringLiteral("Static media placeholder"));
    auto* block = new FluentSkeleton;
    block->setFixedSize(264, 92);
    block->setAnimated(false);
    still->addWidget(block);
}

} // namespace gallery
