#include "GalleryPages.h"

#include <vizkit/fluent/Fluent.h>
#include <QActionGroup>
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace gallery {
namespace {

using namespace vizkit::fluent;
using Id = FluentIcons::Id;
using A = FluentButton::Appearance;
using Severity = FluentInfoBar::Severity;
using Text = FluentTextStyle;

QString named(Id id) { return FluentIcons::name(id); }

FluentLabel* copy(const QString& text, Text style = Text::Body1)
{
    auto* label = new FluentLabel(text);
    label->setTextStyle(style);
    label->setWordWrap(true);
    return label;
}

FluentButton* button(QVBoxLayout* layout, const QString& text, Id id)
{
    auto* result = new FluentButton(text);
    result->setIconName(named(id));
    layout->addWidget(result, 0, Qt::AlignLeading);
    return result;
}

void markSurface(QAbstractButton* trigger, QWidget* surface)
{
    trigger->setObjectName(QStringLiteral("gallery-surface-trigger"));
    if (surface)
        surface->setObjectName(QStringLiteral("gallery-surface-capture"));
}

void populateMenu(FluentMenu* menu, FluentLabel* feedback)
{
    menu->addSection(QStringLiteral("Lumen 笔记本"));
    auto* rename = menu->addAction(QStringLiteral("重命名"));
    rename->setShortcut(QKeySequence("Ctrl+R"));
    FluentMenu::setIconName(rename, named(Id::Text));
    auto* favorite = menu->addAction(QStringLiteral("置顶到收藏夹"));
    favorite->setCheckable(true);
    favorite->setChecked(true);
    auto* display = menu->addMenu(QStringLiteral("卡片密度"));
    auto* group = new QActionGroup(display);
    for (const auto& label : {QStringLiteral("宽松"), QStringLiteral("紧凑")}) {
        auto* action = display->addAction(label);
        action->setCheckable(true);
        group->addAction(action);
    }
    group->actions().first()->setChecked(true);
    menu->addSeparator();
    menu->addAction(QStringLiteral("与访客共享"))->setEnabled(false);
    auto* remove = menu->addDangerAction(QStringLiteral("删除草稿"));
    FluentMenu::setIconName(remove, named(Id::Remove));
    QObject::connect(menu, &QMenu::triggered, feedback,
                     [feedback](QAction* action) { feedback->setText(action->text()); });
}

void menus(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("笔记本命令"), QStringLiteral("点击按钮或右键点击示例打开菜单，再用方向键选择。"));
    auto* launch = button(panel, QStringLiteral("打开菜单"), Id::More);
    auto* feedback = copy(QStringLiteral("尚未选择命令。"));
    auto* menu = new FluentMenu(launch);
    populateMenu(menu, feedback);
    QObject::connect(launch, &QPushButton::clicked, menu, [menu, launch] { menu->openBelow(launch); });
    feedback->setContextMenuPolicy(Qt::CustomContextMenu);
    panel->addWidget(feedback);
    QObject::connect(feedback, &QWidget::customContextMenuRequested, menu,
                     [menu, feedback](const QPoint& point) { menu->popup(feedback->mapToGlobal(point)); });
    markSurface(launch, menu);
}

void menuBars(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("笔记本菜单栏"), QStringLiteral("按 Alt+F 或用鼠标打开「文件」菜单。"));
    auto* bar = new FluentMenuBar;
    panel->addWidget(bar);
    auto* feedback = copy(QStringLiteral("请选择命令。"));
    populateMenu(bar->addMenu(QStringLiteral("文件(&F)")), feedback);
    auto* help = bar->addMenu(QStringLiteral("帮助(&H)"));
    QObject::connect(help->addAction(QStringLiteral("关于 Lumen")), &QAction::triggered, feedback,
                     [feedback] { feedback->setText(QStringLiteral("Lumen 是一个示例笔记本。")); });
    panel->addWidget(feedback);
}

void commandBars(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("主要和次要命令"), QStringLiteral("打开「更多」查看其他命令。工具栏较窄时，部分主要命令也会移入「更多」。"));
    auto* feedback = copy(QStringLiteral("请选择命令。"));
    for (bool compact : {false, true}) {
        auto* commands = new FluentCommandBar;
        auto* add = commands->addPrimaryAction(QStringLiteral("新建条目"), named(Id::Add));
        auto* pin = commands->addPrimaryAction(QStringLiteral("置顶"), named(Id::Star));
        pin->setCheckable(true);
        commands->addPrimaryAction(QStringLiteral("共享"), named(Id::Link))->setEnabled(false);
        auto* properties = commands->addOverflowAction(QStringLiteral("属性"), named(Id::Settings));
        for (auto* action : {add, pin, properties}) {
            QObject::connect(action, &QAction::triggered, feedback,
                             [feedback, action] { feedback->setText(action->text()); });
        }
        if (compact) {
            commands->setFixedWidth(188);
            commands->setControlSize(FluentSize::Small);
        }
        panel->addWidget(commands);
    }
    panel->addWidget(feedback);
}

void navigationViews(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("笔记本导航"), QStringLiteral("切换导航面板的显示模式。按 ↑ 或 ↓ 浏览条目，按 Enter 打开。"));
    auto* sample = new FluentNavigationView;
    sample->setAccessibleName(QStringLiteral("笔记本导航"));
    auto* modes = new FluentComboBox;
    modes->setAccessibleName(QStringLiteral("导航显示模式"));
    modes->setItems({QStringLiteral("展开"), QStringLiteral("紧凑"), QStringLiteral("极简")});
    modes->setCurrentIndex(0);
    panel->addWidget(modes, 0, Qt::AlignLeading);
    QObject::connect(modes, &FluentComboBox::currentIndexChanged, sample,
                     [sample](int index) { sample->setDisplayMode(static_cast<FluentNavigationView::DisplayMode>(index)); });
    sample->setMinimumHeight(250);
    sample->addItem(QStringLiteral("概览"), named(Id::Home), copy(QStringLiteral("Lumen 笔记本概览"), Text::Subtitle1));
    sample->addHeader(QStringLiteral("笔记本"));
    sample->addItem(QStringLiteral("条目"), named(Id::File), copy(QStringLiteral("最近条目"), Text::Subtitle1));
    sample->setItemEnabled(sample->addItem(QStringLiteral("归档"), named(Id::Folder)), false);
    sample->addFooterItem(QStringLiteral("设置"), named(Id::Settings), copy(QStringLiteral("笔记本偏好设置"), Text::Subtitle1));
    panel->addWidget(sample);
}

void tabViews(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("可编辑标签页与固定标签页"), QStringLiteral("添加、关闭或拖动笔记本标签页。第二组标签页为固定选项。"));
    auto* tabs = new FluentTabView;
    tabs->setAccessibleName(QStringLiteral("可编辑的笔记本标签页"));
    tabs->setTabsClosable(true);
    tabs->setMovable(true);
    tabs->setAddButtonVisible(true);
    tabs->setMinimumHeight(144);
    const auto tabContent = [](const QString& text) {
        auto* label = copy(text);
        const int inset = FluentTokens::space(FluentSpace::L);
        label->setContentsMargins(inset, inset, inset, inset);
        return label;
    };
    tabs->addTab(tabContent(QStringLiteral("Meridian 示例笔记本中的一份草稿。")), "Meridian");
    tabs->addTab(tabContent(QStringLiteral("Solace 笔记本中的速写。")), "Solace");
    QObject::connect(tabs, &FluentTabView::addRequested, tabs, [tabs, tabContent] {
        tabs->setCurrentIndex(tabs->addTab(tabContent(QStringLiteral("一条空白笔记。")), QStringLiteral("未命名")));
    });
    QObject::connect(tabs, &QTabWidget::tabCloseRequested, tabs, [tabs](int index) {
        auto* old = tabs->widget(index);
        tabs->removeTab(index);
        old->deleteLater();
    });
    panel->addWidget(tabs);
    auto* pivot = new FluentPivot;
    pivot->setAccessibleName(QStringLiteral("笔记本筛选"));
    pivot->setMinimumHeight(112);
    pivot->addTab(tabContent(QStringLiteral("四本示例笔记本。")), QStringLiteral("全部"));
    pivot->addTab(tabContent(QStringLiteral("两本已置顶的笔记本。")), QStringLiteral("已置顶"));
    pivot->addTab(tabContent(QStringLiteral("已共享的笔记本。")), QStringLiteral("已共享"));
    pivot->setTabEnabled(2, false);
    panel->addWidget(pivot);
}

void breadcrumbs(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("文件夹路径"), QStringLiteral("点击上级目录可向上跳转。最后一项是当前位置。"));
    const QStringList full{"Lumen", QStringLiteral("笔记本"), "Meridian", QStringLiteral("草稿")};
    auto* crumbs = new FluentBreadcrumb;
    crumbs->setItems(full);
    panel->addWidget(crumbs);
    QObject::connect(crumbs, &FluentBreadcrumb::itemActivated, crumbs, [crumbs](int index) {
        crumbs->setItems(crumbs->items().mid(0, index + 1));
    });
    auto* reset = button(panel, QStringLiteral("返回草稿"), Id::Folder);
    QObject::connect(reset, &QPushButton::clicked, crumbs, [crumbs, full] { crumbs->setItems(full); });
}

void expanders(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("手风琴和独立展开面板"), QStringLiteral("手风琴默认同时只展开一节。开启后可同时查看多节内容。"));
    auto* accordion = new FluentAccordion;
    accordion->addSection("Meridian", copy(QStringLiteral("用于花园设计的示例笔记本。")))->setExpanded(true);
    accordion->addSection("Solace", copy(QStringLiteral("用于周末速写的示例笔记本。")));
    auto* allow = new FluentSwitch(QStringLiteral("允许同时展开多节"));
    panel->addWidget(allow);
    panel->addWidget(accordion);
    QObject::connect(allow, &QAbstractButton::toggled, accordion, [accordion](bool on) { accordion->setExclusive(!on); });
    auto* locked = new FluentExpander;
    locked->setTitle(QStringLiteral("已归档的笔记本"));
    locked->setEnabled(false);
    panel->addWidget(locked);
}

void cards(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("卡片层级"), QStringLiteral("对比平面、低层和高层卡片，三者使用相同的标题和操作区。"));
    auto* row = new QHBoxLayout;
    for (const auto elevation : {FluentCard::Elevation::Flat, FluentCard::Elevation::Low, FluentCard::Elevation::High}) {
        auto* card = new FluentCard;
        card->setElevation(elevation);
        card->setTitle(elevation == FluentCard::Elevation::Flat ? "Solace" :
                       elevation == FluentCard::Elevation::Low ? "Meridian" : "Lumen");
        card->setSubtitle(QStringLiteral("示例笔记本"));
        auto* body = copy(QStringLiteral("速写与工作笔记。"));
        card->setContentWidget(body);
        auto* pin = new FluentToggleButton(QStringLiteral("置顶"));
        pin->setIconName(named(Id::Star));
        card->addActionWidget(pin);
        row->addWidget(card, 1);
    }
    panel->addLayout(row);
}

void splitters(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("可调整大小的窗格"), QStringLiteral("拖动分隔条，或按 Tab 聚焦分隔条后按 ← 或 →。"));
    auto* split = new FluentSplitter;
    for (const auto* title : {"条目列表", "条目预览"}) {
        auto* card = new FluentCard;
        card->setTitle(QString::fromUtf8(title));
        card->setElevation(FluentCard::Elevation::Flat);
        card->setContentWidget(copy(QStringLiteral("Meridian 笔记本")));
        split->addWidget(card);
    }
    split->setMinimumHeight(150);
    split->setChildrenCollapsible(false);
    panel->addWidget(split);
}

void scrollAreas(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("可滚动的目录"), QStringLiteral("滚动滚轮或拖动细滚动条。悬停时滚动条会变宽。"));
    auto* area = new FluentScrollArea;
    area->setAccessibleName(QStringLiteral("笔记本目录"));
    area->setFixedHeight(168);
    auto* content = new QWidget;
    auto* layout = new QVBoxLayout(content);
    for (int i = 1; i <= 18; ++i)
        layout->addWidget(copy(QStringLiteral("Meridian 条目 %1").arg(i)));
    area->setWidget(content);
    panel->addWidget(area);
    auto* standalone = samplePanel(page, QStringLiteral("独立滚动条"),
                                   QStringLiteral("按 Tab 聚焦滑块，然后用方向键、Page Up 或 Page Down 滚动。"));
    auto* bar = new FluentScrollBar(Qt::Horizontal);
    bar->setRange(0, 69);
    bar->setPageStep(13);
    bar->setValue(24);
    standalone->addWidget(bar);
}

void dialogs(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("保存示例草稿"), QStringLiteral("打开对话框后，按 Enter 保存，按 Esc 取消。"));
    auto* launch = button(panel, QStringLiteral("打开对话框"), Id::File);
    auto* feedback = copy(QStringLiteral("等待选择。"));
    auto* dialog = new FluentContentDialog(launch);
    dialog->setTitle(QStringLiteral("保存笔记本草稿？"));
    dialog->setContentWidget(copy(QStringLiteral("保留对 Meridian 示例笔记本的修改。")));
    dialog->setPrimaryText(QStringLiteral("保存"));
    dialog->setSecondaryText(QStringLiteral("保存副本"));
    dialog->setCloseText(QStringLiteral("取消"));
    QObject::connect(launch, &QPushButton::clicked, dialog, &QDialog::open);
    QObject::connect(dialog, &QDialog::finished, feedback, [feedback](int result) {
        feedback->setText(result == QDialog::Accepted ? QStringLiteral("已保存。") :
                          result == FluentDialog::Secondary ? QStringLiteral("副本已保存。") : QStringLiteral("已取消。"));
    });
    panel->addWidget(feedback);
    markSurface(launch, dialog);
}

void flyouts(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("依附控件的信息"), QStringLiteral("在按钮旁打开浮层。按 Esc 或点击浮层外部关闭。"));
    auto* launch = button(panel, QStringLiteral("条目详情"), Id::Info);
    auto* flyout = new FluentFlyout(launch);
    flyout->setContentWidget(copy(QStringLiteral("Meridian / 条目 07\n一条园艺示例笔记。")));
    QObject::connect(launch, &QPushButton::clicked, flyout, [flyout, launch] { flyout->showFor(launch); });
    markSurface(launch, flyout);
}

void teachingTips(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("情境提示"), QStringLiteral("TeachingTip 将简短说明与相关操作放在一起。"));
    auto* launch = button(panel, QStringLiteral("显示提示"), Id::Star);
    auto* tip = new FluentTeachingTip(launch);
    tip->setTitle(QStringLiteral("置顶条目"));
    tip->setMessage(QStringLiteral("置顶条目会显示在 Meridian 示例笔记本的最前面。"));
    auto* done = new FluentButton(QStringLiteral("知道了"));
    done->setAppearance(A::Primary);
    tip->addActionWidget(done);
    QObject::connect(done, &QPushButton::clicked, tip, &QWidget::hide);
    QObject::connect(launch, &QPushButton::clicked, tip, [tip, launch] { tip->showFor(launch); });
    markSurface(launch, tip);
}

void infoBars(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("行内消息"), QStringLiteral("关闭消息或执行其中的操作。可恢复消息重新体验。"));
    const QString titles[] = {QStringLiteral("已安排同步"), QStringLiteral("笔记本已保存"), QStringLiteral("存储空间即将用尽"), QStringLiteral("草稿加载失败")};
    const QString messages[] = {QStringLiteral("本次会话结束时将同步 Meridian。"), QStringLiteral("示例草稿已就绪。"),
                              QStringLiteral("归档较早的示例条目以释放空间。"), QStringLiteral("请重试加载示例草稿。")};
    QVector<FluentInfoBar*> bars;
    for (int i = 0; i < 4; ++i) {
        auto* bar = new FluentInfoBar;
        bar->setSeverity(static_cast<Severity>(i));
        bar->setTitle(titles[i]);
        bar->setMessage(messages[i]);
        if (i == 0)
            bar->setClosable(false);
        if (i == 3) {
            auto* retry = new FluentButton(QStringLiteral("重试"));
            retry->setControlSize(FluentSize::Small);
            bar->addActionWidget(retry);
            QObject::connect(retry, &QPushButton::clicked, bar, [bar] {
                bar->setSeverity(Severity::Success);
                bar->setTitle(QStringLiteral("草稿已加载"));
                bar->setMessage(QStringLiteral("现在可以打开 Meridian。"));
            });
        }
        panel->addWidget(bar);
        bars.append(bar);
    }
    auto* reset = button(panel, QStringLiteral("恢复消息"), Id::Info);
    QObject::connect(reset, &QPushButton::clicked, reset, [bars] {
        for (auto* bar : bars)
            bar->setOpen(true);
        bars.last()->setSeverity(Severity::Error);
        bars.last()->setTitle(QStringLiteral("草稿加载失败"));
        bars.last()->setMessage(QStringLiteral("请重试加载示例草稿。"));
    });
}

void toasts(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("窗口通知"), QStringLiteral("连续发送几条通知，观察它们在窗口角落堆叠并自动关闭。"));
    auto* launch = button(panel, QStringLiteral("发送通知"), Id::Success);
    markSurface(launch, nullptr);
    QObject::connect(launch, &QPushButton::clicked, launch, [launch] {
        auto* window = launch->window();
        auto* manager = window->findChild<FluentToastManager*>();
        if (!manager)
            manager = new FluentToastManager(window);
        auto* toast = manager->post(QStringLiteral("条目已保存"), QStringLiteral("已保存一条 Meridian 示例笔记。"), Severity::Success);
        for (auto* item : window->findChildren<FluentToast*>())
            item->setObjectName(item == toast ? QStringLiteral("gallery-surface-capture") : QString());
    });
}

void datePickers(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("输入或选择日期"), QStringLiteral("输入本地格式或 ISO 格式的日期，或按 Alt+↓ 打开日历。"));
    auto* date = new FluentDatePicker;
    date->setDate(QDate(2027, 6, 15));
    panel->addWidget(date, 0, Qt::AlignLeading);
    auto* empty = new FluentDatePicker;
    empty->setControlSize(FluentSize::Large);
    panel->addWidget(empty, 0, Qt::AlignLeading);
    auto* disabled = new FluentDatePicker;
    disabled->setControlSize(FluentSize::Small);
    disabled->setEnabled(false);
    panel->addWidget(disabled, 0, Qt::AlignLeading);
    markSurface(qobject_cast<QAbstractButton*>(date->contentAfter()), date->findChild<FluentPopupSurface*>());
}

void timePickers(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("输入或选择时间"), QStringLiteral("输入本地时间，或在 24 小时制弹出面板中选择小时和分钟。"));
    auto* time = new FluentTimePicker;
    time->setTime(QTime(14, 30));
    panel->addWidget(time, 0, Qt::AlignLeading);
    auto* empty = new FluentTimePicker;
    empty->setControlSize(FluentSize::Large);
    panel->addWidget(empty, 0, Qt::AlignLeading);
    auto* disabled = new FluentTimePicker;
    disabled->setControlSize(FluentSize::Small);
    disabled->setEnabled(false);
    panel->addWidget(disabled, 0, Qt::AlignLeading);
    markSurface(qobject_cast<QAbstractButton*>(time->contentAfter()), time->findChild<FluentPopupSurface*>());
}

void calendars(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, QStringLiteral("月历"), QStringLiteral("按方向键浏览日期，按 Page Up 或 Page Down 切换月份，按 Enter 选中当前日期。"));
    auto* calendar = new FluentCalendar;
    calendar->setSelectedDate(QDate::currentDate().addDays(1));
    panel->addWidget(calendar, 0, Qt::AlignLeading);
    auto* feedback = copy(QStringLiteral("请选择日期。"));
    panel->addWidget(feedback);
    QObject::connect(calendar, &FluentCalendar::dateActivated, feedback, [feedback, calendar](const QDate& date) {
        feedback->setText(calendar->locale().toString(date, QLocale::LongFormat));
    });
}

} // namespace

QVector<GalleryPage> desktopPages()
{
    return {
        {"menu", "Menus & Toolbars", "Menu / Context menu", "在弹出菜单中组织操作、选项和快捷键。", Id::More, menus},
        {"menu-bar", "Menus & Toolbars", "MenuBar", "将应用命令整理到多个菜单中。", Id::Text, menuBars},
        {"command-bar", "Menus & Toolbars", "CommandBar / ToolBar", "将主要命令保留在工具栏上，其余命令收进「更多」菜单。", Id::More, commandBars},
        {"navigation-view", "Navigation", "NavigationView", "通过可折叠的导航面板切换页面。", Id::Home, navigationViews},
        {"tab-view", "Navigation", "TabView / Pivot", "在同一区域切换、添加、排序或关闭标签页。", Id::Grid, tabViews},
        {"breadcrumb", "Navigation", "Breadcrumb", "沿层级路径返回上级位置。", Id::ChevronRight, breadcrumbs},
        {"expander", "Layout", "Expander / Accordion", "展开一个或多个区块以显示内容。", Id::ChevronDown, expanders},
        {"card", "Layout", "Card", "在同一卡片上放置标题、内容和操作。", Id::File, cards},
        {"splitter", "Layout", "Splitter", "调整相邻窗格的大小。", Id::More, splitters},
        {"scroll-area", "Layout", "ScrollArea / ScrollBar", "滚动查看超出可视区域的内容。", Id::ChevronDown, scrollAreas},
        {"dialog", "Dialogs & Flyouts", "Dialog / ContentDialog", "先请用户作出选择，再回到页面。", Id::File, dialogs},
        {"flyout", "Dialogs & Flyouts", "Flyout", "在控件旁显示小型浮层。", Id::Info, flyouts},
        {"teaching-tip", "Dialogs & Flyouts", "TeachingTip", "在相关控件旁说明如何操作。", Id::Star, teachingTips},
        {"info-bar", "Status & Info", "InfoBar / MessageBar", "在页面内显示状态，并按需提供操作。", Id::Warning, infoBars},
        {"toast", "Status & Info", "Toast", "在窗口角落堆叠短时通知。", Id::Success, toasts, "ToastManager"},
        {"date-picker", "Selection", "DatePicker", "输入日期，或在弹出日历中选择一天。", Id::Calendar, datePickers},
        {"time-picker", "Selection", "TimePicker", "输入时间，或选择小时和分钟。", Id::Clock, timePickers},
        {"calendar", "Selection", "Calendar", "浏览日期并选择一天。", Id::Calendar, calendars}
    };
}

} // namespace gallery
