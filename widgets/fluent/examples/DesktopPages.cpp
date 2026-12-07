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
    menu->addSection("Lumen notebook");
    auto* rename = menu->addAction("Rename");
    rename->setShortcut(QKeySequence("Ctrl+R"));
    FluentMenu::setIconName(rename, named(Id::Text));
    auto* favorite = menu->addAction("Pin to favorites");
    favorite->setCheckable(true);
    favorite->setChecked(true);
    auto* display = menu->addMenu("Card density");
    auto* group = new QActionGroup(display);
    for (const auto* label : {"Comfortable", "Compact"}) {
        auto* action = display->addAction(label);
        action->setCheckable(true);
        group->addAction(action);
    }
    group->actions().first()->setChecked(true);
    menu->addSeparator();
    menu->addAction("Share with guests")->setEnabled(false);
    auto* remove = menu->addDangerAction("Remove draft");
    FluentMenu::setIconName(remove, named(Id::Remove));
    QObject::connect(menu, &QMenu::triggered, feedback,
                     [feedback](QAction* action) { feedback->setText(action->text()); });
}

void menus(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Notebook commands", "Use the button or right-click the sample. Arrow keys move through the menu.");
    auto* launch = button(panel, "Open menu", Id::More);
    auto* feedback = copy("No command chosen.");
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
    auto* panel = samplePanel(page, "Notebook menu bar", "Press Alt+F or open File with the pointer.");
    auto* bar = new FluentMenuBar;
    panel->addWidget(bar);
    auto* feedback = copy("Choose a command.");
    populateMenu(bar->addMenu("&File"), feedback);
    auto* help = bar->addMenu("&Help");
    QObject::connect(help->addAction("About Lumen"), &QAction::triggered, feedback,
                     [feedback] { feedback->setText("Lumen is a fictional notebook."); });
    panel->addWidget(feedback);
}

void commandBars(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Primary and secondary commands", "Open More for additional commands. The narrow toolbar also moves primary commands into More.");
    auto* feedback = copy("Choose a command.");
    for (bool compact : {false, true}) {
        auto* commands = new FluentCommandBar;
        auto* add = commands->addPrimaryAction("New entry", named(Id::Add));
        auto* pin = commands->addPrimaryAction("Pin", named(Id::Star));
        pin->setCheckable(true);
        commands->addPrimaryAction("Share", named(Id::Link))->setEnabled(false);
        auto* properties = commands->addOverflowAction("Properties", named(Id::Settings));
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
    auto* panel = samplePanel(page, "Notebook navigation", "Switch pane modes, then use Up and Down to move between entries and Enter to open one.");
    auto* sample = new FluentNavigationView;
    sample->setAccessibleName("Notebook navigation");
    auto* modes = new FluentComboBox;
    modes->setAccessibleName("Navigation display mode");
    modes->setItems({"Expanded", "Compact", "Minimal"});
    modes->setCurrentIndex(0);
    panel->addWidget(modes, 0, Qt::AlignLeading);
    QObject::connect(modes, &FluentComboBox::currentIndexChanged, sample,
                     [sample](int index) { sample->setDisplayMode(static_cast<FluentNavigationView::DisplayMode>(index)); });
    sample->setMinimumHeight(250);
    sample->addItem("Overview", named(Id::Home), copy("Lumen notebook overview", Text::Subtitle1));
    sample->addHeader("Notebook");
    sample->addItem("Entries", named(Id::File), copy("Recent entries", Text::Subtitle1));
    sample->setItemEnabled(sample->addItem("Archive", named(Id::Folder)), false);
    sample->addFooterItem("Settings", named(Id::Settings), copy("Notebook preferences", Text::Subtitle1));
    panel->addWidget(sample);
}

void tabViews(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Editable tabs and fixed tabs", "Add or close notebook tabs, or drag to reorder them. The second view keeps a fixed set.");
    auto* tabs = new FluentTabView;
    tabs->setAccessibleName("Editable notebook tabs");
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
    tabs->addTab(tabContent("A draft from the fictional Meridian notebook."), "Meridian");
    tabs->addTab(tabContent("Sketches for the Solace notebook."), "Solace");
    QObject::connect(tabs, &FluentTabView::addRequested, tabs, [tabs, tabContent] {
        tabs->setCurrentIndex(tabs->addTab(tabContent("An empty notebook entry."), "Untitled"));
    });
    QObject::connect(tabs, &QTabWidget::tabCloseRequested, tabs, [tabs](int index) {
        auto* old = tabs->widget(index);
        tabs->removeTab(index);
        old->deleteLater();
    });
    panel->addWidget(tabs);
    auto* pivot = new FluentPivot;
    pivot->setAccessibleName("Notebook filters");
    pivot->setMinimumHeight(112);
    pivot->addTab(tabContent("Four fictional notebooks."), "All");
    pivot->addTab(tabContent("Two pinned notebooks."), "Pinned");
    pivot->addTab(tabContent("Shared notebooks."), "Shared");
    pivot->setTabEnabled(2, false);
    panel->addWidget(pivot);
}

void breadcrumbs(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Folder path", "Choose an ancestor to move up the path. The last segment is the current location.");
    const QStringList full{"Lumen", "Notebooks", "Meridian", "Drafts"};
    auto* crumbs = new FluentBreadcrumb;
    crumbs->setItems(full);
    panel->addWidget(crumbs);
    QObject::connect(crumbs, &FluentBreadcrumb::itemActivated, crumbs, [crumbs](int index) {
        crumbs->setItems(crumbs->items().mid(0, index + 1));
    });
    auto* reset = button(panel, "Return to Drafts", Id::Folder);
    QObject::connect(reset, &QPushButton::clicked, crumbs, [crumbs, full] { crumbs->setItems(full); });
}

void expanders(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Accordion and standalone expander", "The accordion keeps one section open. Switch on multiple sections to compare them.");
    auto* accordion = new FluentAccordion;
    accordion->addSection("Meridian", copy("A fictional notebook for garden design."))->setExpanded(true);
    accordion->addSection("Solace", copy("A fictional notebook for weekend sketches."));
    auto* allow = new FluentSwitch("Allow multiple open sections");
    panel->addWidget(allow);
    panel->addWidget(accordion);
    QObject::connect(allow, &QAbstractButton::toggled, accordion, [accordion](bool on) { accordion->setExclusive(!on); });
    auto* locked = new FluentExpander;
    locked->setTitle("Archived notebook");
    locked->setEnabled(false);
    panel->addWidget(locked);
}

void cards(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Card elevation", "The same header and action slots with flat, low, and high elevations.");
    auto* row = new QHBoxLayout;
    for (const auto elevation : {FluentCard::Elevation::Flat, FluentCard::Elevation::Low, FluentCard::Elevation::High}) {
        auto* card = new FluentCard;
        card->setElevation(elevation);
        card->setTitle(elevation == FluentCard::Elevation::Flat ? "Solace" :
                       elevation == FluentCard::Elevation::Low ? "Meridian" : "Lumen");
        card->setSubtitle("Fictional notebook");
        auto* body = copy("Sketches and working notes.");
        card->setContentWidget(body);
        auto* pin = new FluentToggleButton("Pin");
        pin->setIconName(named(Id::Star));
        card->addActionWidget(pin);
        row->addWidget(card, 1);
    }
    panel->addLayout(row);
}

void splitters(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Resizable panes", "Drag the divider, or tab to it and use Left and Right.");
    auto* split = new FluentSplitter;
    for (const auto* title : {"Entry list", "Entry preview"}) {
        auto* card = new FluentCard;
        card->setTitle(title);
        card->setElevation(FluentCard::Elevation::Flat);
        card->setContentWidget(copy("Meridian notebook"));
        split->addWidget(card);
    }
    split->setMinimumHeight(150);
    split->setChildrenCollapsible(false);
    panel->addWidget(split);
}

void scrollAreas(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Scrollable catalog", "Use the wheel or drag the narrow thumb. The thumb grows on hover.");
    auto* area = new FluentScrollArea;
    area->setAccessibleName("Notebook catalog");
    area->setFixedHeight(168);
    auto* content = new QWidget;
    auto* layout = new QVBoxLayout(content);
    for (int i = 1; i <= 18; ++i)
        layout->addWidget(copy(QStringLiteral("Meridian entry %1").arg(i)));
    area->setWidget(content);
    panel->addWidget(area);
    auto* standalone = samplePanel(page, "Standalone scroll bar",
                                   "Tab to the thumb and use the arrow keys, Page Up, or Page Down.");
    auto* bar = new FluentScrollBar(Qt::Horizontal);
    bar->setRange(0, 69);
    bar->setPageStep(13);
    bar->setValue(24);
    standalone->addWidget(bar);
}

void dialogs(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Save a fictional draft", "Open the dialog, then use Enter to save or Escape to cancel.");
    auto* launch = button(panel, "Open dialog", Id::File);
    auto* feedback = copy("Waiting for a choice.");
    auto* dialog = new FluentContentDialog(launch);
    dialog->setTitle("Save notebook draft?");
    dialog->setContentWidget(copy("Keep your edits to the fictional Meridian notebook."));
    dialog->setPrimaryText("Save");
    dialog->setSecondaryText("Save a copy");
    dialog->setCloseText("Cancel");
    QObject::connect(launch, &QPushButton::clicked, dialog, &QDialog::open);
    QObject::connect(dialog, &QDialog::finished, feedback, [feedback](int result) {
        feedback->setText(result == QDialog::Accepted ? "Saved." :
                          result == FluentDialog::Secondary ? "Copy saved." : "Canceled.");
    });
    panel->addWidget(feedback);
    markSurface(launch, dialog);
}

void flyouts(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Anchored information", "Open a surface beside its button. Escape or an outside click dismisses it.");
    auto* launch = button(panel, "Entry details", Id::Info);
    auto* flyout = new FluentFlyout(launch);
    flyout->setContentWidget(copy("Meridian / Entry 07\nA fictional gardening note."));
    QObject::connect(launch, &QPushButton::clicked, flyout, [flyout, launch] { flyout->showFor(launch); });
    markSurface(launch, flyout);
}

void teachingTips(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Contextual guidance", "A teaching tip pairs a short instruction with an action.");
    auto* launch = button(panel, "Show tip", Id::Star);
    auto* tip = new FluentTeachingTip(launch);
    tip->setTitle("Pin an entry");
    tip->setMessage("Pinned entries appear first in the fictional Meridian notebook.");
    auto* done = new FluentButton("Got it");
    done->setAppearance(A::Primary);
    tip->addActionWidget(done);
    QObject::connect(done, &QPushButton::clicked, tip, &QWidget::hide);
    QObject::connect(launch, &QPushButton::clicked, tip, [tip, launch] { tip->showFor(launch); });
    markSurface(launch, tip);
}

void infoBars(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Inline messages", "Dismiss a message or use its action. Restore messages to try them again.");
    const char* titles[] = {"Sync scheduled", "Notebook saved", "Storage is getting full", "Draft could not load"};
    const char* messages[] = {"Meridian syncs at the end of the session.", "Your fictional draft is ready.",
                              "Archive older fictional entries to free space.", "Retry loading the fictional draft."};
    QVector<FluentInfoBar*> bars;
    for (int i = 0; i < 4; ++i) {
        auto* bar = new FluentInfoBar;
        bar->setSeverity(static_cast<Severity>(i));
        bar->setTitle(QLatin1String(titles[i]));
        bar->setMessage(QLatin1String(messages[i]));
        if (i == 0)
            bar->setClosable(false);
        if (i == 3) {
            auto* retry = new FluentButton("Retry");
            retry->setControlSize(FluentSize::Small);
            bar->addActionWidget(retry);
            QObject::connect(retry, &QPushButton::clicked, bar, [bar] {
                bar->setSeverity(Severity::Success);
                bar->setTitle("Draft loaded");
                bar->setMessage("Meridian is ready to open.");
            });
        }
        panel->addWidget(bar);
        bars.append(bar);
    }
    auto* reset = button(panel, "Restore messages", Id::Info);
    QObject::connect(reset, &QPushButton::clicked, reset, [bars] {
        for (auto* bar : bars)
            bar->setOpen(true);
        bars.last()->setSeverity(Severity::Error);
        bars.last()->setTitle("Draft could not load");
        bars.last()->setMessage("Retry loading the fictional draft.");
    });
}

void toasts(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Window notifications", "Post several messages to see them stack in the trailing corner. They close automatically.");
    auto* launch = button(panel, "Post notification", Id::Success);
    markSurface(launch, nullptr);
    QObject::connect(launch, &QPushButton::clicked, launch, [launch] {
        auto* window = launch->window();
        auto* manager = window->findChild<FluentToastManager*>();
        if (!manager)
            manager = new FluentToastManager(window);
        auto* toast = manager->post("Entry saved", "A fictional Meridian entry was saved.", Severity::Success);
        for (auto* item : window->findChildren<FluentToast*>())
            item->setObjectName(item == toast ? QStringLiteral("gallery-surface-capture") : QString());
    });
}

void datePickers(QVBoxLayout* page)
{
    auto* panel = samplePanel(page, "Type or choose a date", "Enter a local or ISO date, or press Alt+Down to use the calendar.");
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
    auto* panel = samplePanel(page, "Type or choose a time", "Enter a local time or use the 24-hour popup to choose hours and minutes.");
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
    auto* panel = samplePanel(page, "Month calendar", "Arrow keys move the date cursor. Page Up or Page Down changes month. Enter chooses the focused day.");
    auto* calendar = new FluentCalendar;
    calendar->setSelectedDate(QDate::currentDate().addDays(1));
    panel->addWidget(calendar, 0, Qt::AlignLeading);
    auto* feedback = copy("Choose a date.");
    panel->addWidget(feedback);
    QObject::connect(calendar, &FluentCalendar::dateActivated, feedback, [feedback, calendar](const QDate& date) {
        feedback->setText(calendar->locale().toString(date, QLocale::LongFormat));
    });
}

} // namespace

QVector<GalleryPage> desktopPages()
{
    return {
        {"menu", "Menus & Toolbars", "Menu / Context menu", "Group actions, choices and shortcuts in a popup.", Id::More, menus},
        {"menu-bar", "Menus & Toolbars", "MenuBar", "Organize application commands into menus.", Id::Text, menuBars},
        {"command-bar", "Menus & Toolbars", "CommandBar / ToolBar", "Keep primary commands visible and move others into overflow.", Id::More, commandBars},
        {"navigation-view", "Navigation", "NavigationView", "Switch destinations through a collapsible pane.", Id::Home, navigationViews},
        {"tab-view", "Navigation", "TabView / Pivot", "Switch, add, reorder, or close pages in place.", Id::Grid, tabViews},
        {"breadcrumb", "Navigation", "Breadcrumb", "Navigate up a hierarchy.", Id::ChevronRight, breadcrumbs},
        {"expander", "Layout", "Expander / Accordion", "Reveal content in one or more sections.", Id::ChevronDown, expanders},
        {"card", "Layout", "Card", "Combine a header, content and actions on a surface.", Id::File, cards},
        {"splitter", "Layout", "Splitter", "Resize neighboring panes.", Id::More, splitters},
        {"scroll-area", "Layout", "ScrollArea / ScrollBar", "Move within content that exceeds its viewport.", Id::ChevronDown, scrollAreas},
        {"dialog", "Dialogs & Flyouts", "Dialog / ContentDialog", "Ask for a decision before returning to the page.", Id::File, dialogs},
        {"flyout", "Dialogs & Flyouts", "Flyout", "Show a small surface anchored to a control.", Id::Info, flyouts},
        {"teaching-tip", "Dialogs & Flyouts", "TeachingTip", "Explain an action near the relevant control.", Id::Star, teachingTips},
        {"info-bar", "Status & Info", "InfoBar / MessageBar", "Report a status inline with optional actions.", Id::Warning, infoBars},
        {"toast", "Status & Info", "Toast", "Stack temporary notifications in a window corner.", Id::Success, toasts, "ToastManager"},
        {"date-picker", "Selection", "DatePicker", "Enter a date or select a day in a popup.", Id::Calendar, datePickers},
        {"time-picker", "Selection", "TimePicker", "Enter a time or choose hours and minutes.", Id::Clock, timePickers},
        {"calendar", "Selection", "Calendar", "Browse dates and choose a day.", Id::Calendar, calendars}
    };
}

} // namespace gallery
