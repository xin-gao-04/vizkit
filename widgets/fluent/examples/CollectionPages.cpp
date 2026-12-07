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
        {"Lumen Garden", "温室和种子档案室", "花园", Id::Home},
        {"Juniper Terrace", "屋顶花圃和清静小径", "花园", Id::Star},
        {"Mosslight Court", "蕨类植物展区和阅览室", "花园", Id::Folder},
        {"Amber Workshop", "模型制作与纸艺", "工作室", Id::Settings},
        {"Paper Lantern Studio", "版画工作区", "工作室", Id::File},
        {"Silver Loom", "织造室，仅限会员", "工作室", Id::Info}
    };
    auto* model = new QStandardItemModel(parent);
    for (const auto& choice : choices) {
        auto* item = new QStandardItem(QString::fromLatin1(choice.title));
        item->setData(QString::fromUtf8(choice.detail), SecondaryTextRole);
        item->setData(QString::fromUtf8(choice.group), GroupRole);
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
        garden->setData(QStringLiteral("收藏"), AsideTextRole);
        garden->appendRow(new QStandardItem(QStringLiteral("温室平面图")));
        auto* seeds = new QStandardItem(QStringLiteral("种子清单"));
        seeds->setCheckable(true);
        seeds->setCheckState(Qt::Checked);
        garden->appendRow(seeds);
        appendRow(garden);
        auto* archive = new QStandardItem(QStringLiteral("Juniper archive"));
        archive->setData(QStringLiteral("按需加载"), AsideTextRole);
        appendRow(archive);
        archive_ = archive->index();
        auto* file = new QStandardItem(QStringLiteral("Mosslight Court 阅览室的四季笔记"));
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
        auto* loading = new QStandardItem(QStringLiteral("正在加载档案…"));
        loading->setData(true, LoadingRole);
        loading->setSelectable(false);
        folder->appendRow(loading);
        QTimer::singleShot(850, this, [this] {
            if (auto* item = itemFromIndex(archive_)) {
                item->removeRow(0);
                item->appendRow(new QStandardItem(QStringLiteral("灯笼速写")));
                item->appendRow(new QStandardItem(QStringLiteral("露台种植笔记")));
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
        const char* headers[] = {"负责人", "目录条目", "件数", "状态", "更新时间", "进度"};
        if (direction == Qt::Horizontal && role == Qt::DisplayRole && section >= 0 && section < 6)
            return QString::fromUtf8(headers[section]);
        return QAbstractTableModel::headerData(section, direction, role);
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid())
            return {};
        const char* people[] = {"Ari Vale", "Iona Fable", "Nia Reed", "Milo Haze"};
        const char* initials[] = {"AV", "IF", "NR", "MH"};
        const char* states[] = {"就绪", "待审核", "草稿"};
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
        case 1: return QStringLiteral("灯笼习作 %1").arg(r + 1, 4, 10, QLatin1Char('0'));
        case 2: return ((r + 9) * 31) % 340;
        case 3: return QString::fromUtf8(states[r % 3]);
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
        const char* details[] = {"温室志愿者", "版画工作室成员", "种子档案管理员", "露台管理员"};
        const int person = index.row() % 4;
        if (role == Qt::DisplayRole)
            return QStringLiteral("%1 · %2").arg(QString::fromLatin1(names[person])).arg(index.row() + 1, 4, 10, QLatin1Char('0'));
        if (role == SecondaryTextRole)
            return QString::fromUtf8(details[person]);
        if (role == AvatarTextRole)
            return QString::fromLatin1(initials[person]);
        return {};
    }
};

FluentDataGrid* gridSample(QVBoxLayout* body, int rows, Size size)
{
    auto* grid = new FluentDataGrid;
    grid->setControlSize(size);
    grid->setAccessibleName(QStringLiteral("工作室示例目录"));
    grid->setModel(new StudioGridModel(rows, grid));
    grid->setFixedHeight(128);
    body->addWidget(grid);
    return grid;
}

} // namespace

void comboBoxes(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("选择工作室或花园"),
                             QStringLiteral("展开列表，查看分组、图标和选项说明。"));
    auto* single = variant<FluentComboBox>(body, QStringLiteral("描边 · 中"), Size::Medium, Field::Outline);
    single->setModel(optionModel(single));
    single->setCurrentIndex(0);
    single->setObjectName(QStringLiteral("gallery-picker-sample"));
    auto* multi = variant<FluentComboBox>(body, QStringLiteral("填充 · 小 · 多选"), Size::Small, Field::Filled);
    multi->setModel(optionModel(multi));
    multi->setMultiSelect(true);
    multi->setSelectedIndexes({multi->model()->index(1, 0), multi->model()->index(3, 0)});
    auto* invalid = variant<FluentComboBox>(body, QStringLiteral("下划线 · 大 · 必填"), Size::Large, Field::Underline);
    invalid->setModel(optionModel(invalid));
    invalid->setPlaceholderText(QStringLiteral("选择会面地点"));
    invalid->setValidation(FluentValidation::Error);
    auto* disabled = variant<FluentComboBox>(body, QStringLiteral("已禁用"), Size::Medium, Field::Outline);
    disabled->setPlaceholderText(QStringLiteral("场地分配已结束"));
    disabled->setEnabled(false);
}

void autoCompletes(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("搜索并选择地点"),
                             QStringLiteral("试试输入 garden 或 paper，再用方向键和 Enter 选择。"));
    auto* single = variant<FluentAutoComplete>(body, QStringLiteral("描边 · 中"), Size::Medium, Field::Outline);
    single->setModel(optionModel(single));
    single->setText(QStringLiteral("paper"));
    single->setObjectName(QStringLiteral("gallery-picker-sample"));
    auto* multi = variant<FluentAutoComplete>(body, QStringLiteral("填充 · 大 · 可移除标签"), Size::Large, Field::Filled);
    multi->setModel(optionModel(multi));
    multi->setMultiSelect(true);
    multi->setSelectedIndexes({multi->model()->index(0, 0), multi->model()->index(3, 0)});
    auto* invalid = variant<FluentAutoComplete>(body, QStringLiteral("下划线 · 小 · 无匹配结果"), Size::Small, Field::Underline);
    invalid->setModel(optionModel(invalid));
    invalid->setText(QStringLiteral("Cloudbridge"));
    invalid->setValidation(FluentValidation::Error);
    auto* loading = variant<FluentAutoComplete>(body, QStringLiteral("展开查看加载状态"), Size::Medium, Field::Outline);
    loading->setLoading(true);
    auto* disabled = variant<FluentAutoComplete>(body, QStringLiteral("已禁用"), Size::Medium, Field::Filled);
    disabled->setItems({QStringLiteral("Mosslight Court")});
    disabled->setCurrentIndex(0);
    disabled->setEnabled(false);
}

void treeViews(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("花园文件"),
                             QStringLiteral("展开 Juniper archive 加载文件。选中一行后，可用方向键浏览。"));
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
    auto* expand = new FluentButton(QStringLiteral("全部展开"));
    auto* collapse = new FluentButton(QStringLiteral("全部折叠"));
    tools->addWidget(expand);
    tools->addWidget(collapse);
    tools->addStretch();
    body->addLayout(tools);
    QObject::connect(expand, &FluentButton::clicked, primary, &FluentTreeView::expandAll);
    QObject::connect(collapse, &FluentButton::clicked, primary, &FluentTreeView::collapseAll);
}

void dataGrids(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("工作室目录 · 5,000 行演示数据"),
                             QStringLiteral("点击列标题排序，拖动标题边缘调整列宽。用第一列勾选行。"));
    auto* grid = gridSample(body, largeDataset, Size::Medium);
    grid->setFixedHeight(312);
    grid->setSelectionColumnVisible(true);
    const int widths[] = {133, 148, 70, 95, 110, 113};
    for (int column = 0; column < 6; ++column)
        grid->setColumnWidth(column, widths[column]);
    grid->sortByColumn(1, Qt::AscendingOrder);
    grid->selectRow(1);
    auto* small = samplePanel(page, QStringLiteral("小尺寸 · 空表格"));
    auto* empty = gridSample(small, 0, Size::Small);
    empty->emptyState()->setTitle(QStringLiteral("暂无目录条目"));
    auto* large = samplePanel(page, QStringLiteral("大尺寸 · 加载中"));
    gridSample(large, 12, Size::Large)->setLoading(true);
}

void listViews(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("工作室名录 · 5,000 行演示数据"),
                             QStringLiteral("按住 Shift 连选，或按住 Ctrl 切换单项的选中状态。"));
    auto* list = new FluentListView;
    list->setAccessibleName(QStringLiteral("工作室名录"));
    list->setModel(new ParticipantModel(list));
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setDividersVisible(true);
    list->setCurrentIndex(list->model()->index(1, 0));
    list->setFixedHeight(248);
    body->addWidget(list);
    auto* variants = samplePanel(page, QStringLiteral("单选和空列表"));
    auto* row = new QHBoxLayout;
    variants->addLayout(row);
    auto* small = new FluentListView;
    small->setAccessibleName(QStringLiteral("单选名录"));
    small->setControlSize(Size::Small);
    small->setModel(optionModel(small));
    small->setFixedHeight(152);
    row->addWidget(small);
    auto* empty = new FluentListView;
    empty->setAccessibleName(QStringLiteral("暂无人员资料"));
    empty->setControlSize(Size::Large);
    empty->emptyState()->setDescription(QStringLiteral("新增资料将在此显示。"));
    empty->setFixedHeight(152);
    row->addWidget(empty);
}

void pagination(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("分页目录"),
                             QStringLiteral("排序覆盖全部 5,000 行数据，每页显示 8 行。"));
    auto* grid = new FluentDataGrid;
    grid->setAccessibleName(QStringLiteral("分页工作室目录"));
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
    auto* variants = samplePanel(page, QStringLiteral("大尺寸首页和禁用控件"));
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
    auto* body = samplePanel(page, QStringLiteral("空文件夹与无搜索结果"));
    auto* row = new QHBoxLayout;
    body->addLayout(row);
    auto* folder = new FluentEmptyState;
    folder->setTitle(QStringLiteral("暂无已保存的速写"));
    folder->setDescription(QStringLiteral("Lantern Studio 的速写会显示在这里。"));
    folder->setActionText(QStringLiteral("显示示例"));
    folder->setMinimumHeight(190);
    QObject::connect(folder, &FluentEmptyState::actionTriggered, folder, [folder] {
        const bool showing = folder->actionText() == QStringLiteral("清除示例");
        folder->setTitle(showing ? QStringLiteral("暂无已保存的速写") : QStringLiteral("纸灯笼速写"));
        folder->setIconName(icon(showing ? Id::Folder : Id::File));
        folder->setActionText(showing ? QStringLiteral("显示示例") : QStringLiteral("清除示例"));
    });
    row->addWidget(folder, 1);
    auto* search = new FluentEmptyState;
    search->setIconName(icon(Id::Search));
    search->setTitle(QStringLiteral("找不到匹配的工作室"));
    search->setDescription(QStringLiteral("试试缩短名称，或搜索花园。"));
    row->addWidget(search, 1);
}

void skeletons(QVBoxLayout* page)
{
    auto* body = samplePanel(page, QStringLiteral("人员资料占位"),
                             QStringLiteral("开启「减少动画」后，流光效果会自动暂停。"));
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
    auto* still = samplePanel(page, QStringLiteral("静态媒体占位"));
    auto* block = new FluentSkeleton;
    block->setFixedSize(264, 92);
    block->setAnimated(false);
    still->addWidget(block);
}

} // namespace gallery
