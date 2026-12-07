#include <vizkit/fluent/Fluent.h>
#include "OffscreenPlatform.h"

#include <QActionGroup>
#include <QApplication>
#include <QAccessible>
#include <QImage>
#include <QMouseEvent>
#include <QSignalSpy>
#include <QStackedWidget>
#include <QStyleOptionSlider>
#include <QTabBar>
#include <QTest>
#include <QVBoxLayout>

using namespace vizkit::fluent;
using C = FluentColor;
using Mode = FluentTheme::Mode;
using Id = FluentIcons::Id;

namespace {

QString icon(Id id) { return FluentIcons::name(id); }

QColor pixel(const QImage& image, const QPoint& point)
{
    return image.pixelColor(qRound(point.x() * image.devicePixelRatio()),
                            qRound(point.y() * image.devicePixelRatio()));
}

bool hasDetail(const QImage& image)
{
    if (image.isNull())
        return false;
    const auto initial = image.pixel(0, 0);
    for (int y = 0; y < image.height(); y += 2) {
        for (int x = 0; x < image.width(); x += 2) {
            if (image.pixel(x, y) != initial)
                return true;
        }
    }
    return false;
}

bool themedGrab(QWidget* widget)
{
    QVector<QImage> renders;
    for (const auto mode : {Mode::Light, Mode::Dark}) {
        FluentTheme::instance().setMode(mode);
        QApplication::processEvents();
        renders.append(widget->grab().toImage());
    }
    return renders.at(0).size() == renders.at(1).size() &&
           hasDetail(renders.at(0)) && hasDetail(renders.at(1)) && renders.at(0) != renders.at(1);
}

QAbstractButton* namedButton(QWidget& widget, const QString& title)
{
    for (auto* button : widget.findChildren<QAbstractButton*>()) {
        if (button->accessibleName() == title || button->text() == title)
            return button;
    }
    return nullptr;
}

const FluentTokens& tokens() { return FluentTheme::instance().tokens(); }

} // namespace

class DesktopTests final : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void menusAndCommands();
    void navigationAndTabs();
    void layoutControls();
    void modalAndAnchoredSurfaces();
    void messagesAndToasts();
    void dateAndTimeControls();
};

void DesktopTests::init()
{
    FluentTheme::instance().setMode(Mode::Light);
    FluentTheme::instance().setReduceMotion(true);
}

void DesktopTests::menusAndCommands()
{
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* menuBar = new FluentMenuBar(&window);
    layout->addWidget(menuBar);
    auto* menu = menuBar->addMenu("&Notebook");
    QCOMPARE(menuBar->actions().first()->menu(), menu);
    menu->addSection("Draft commands");
    auto* ignored = menu->addAction("Unavailable");
    ignored->setEnabled(false);
    auto* pin = menu->addAction("Pin entry");
    pin->setCheckable(true);
    pin->setShortcut(QKeySequence("Ctrl+P"));
    auto* submenu = menu->addMenu("Sort");
    auto* group = new QActionGroup(submenu);
    for (const auto* name : {"Name", "Date"}) {
        auto* action = submenu->addAction(name);
        action->setCheckable(true);
        group->addAction(action);
    }
    group->actions().first()->setChecked(true);
    auto* danger = menu->addDangerAction("Remove draft");
    FluentMenu::setIconName(danger, icon(Id::Remove));

    auto* split = new FluentSplitButton("Save", &window);
    split->setMenu(menu);
    layout->addWidget(split);
    auto* commands = new FluentCommandBar(&window);
    layout->addWidget(commands);
    auto* create = commands->addPrimaryAction("New entry", icon(Id::Add));
    commands->addPrimaryAction("Open a notebook", icon(Id::Folder));
    auto* extra = commands->addOverflowAction("Properties", icon(Id::Settings));

    window.resize(480, 180);
    window.show();
    QApplication::processEvents();
    QVERIFY(themedGrab(menuBar));
    QTest::keyClick(split->primaryButton(), Qt::Key_Down, Qt::AltModifier);
    QTRY_VERIFY(menu->isVisible());
    QVERIFY(themedGrab(menu));
    const auto menuImage = menu->grab().toImage();
    QCOMPARE(pixel(menuImage, QPoint(menu->width() / 2, menu->height() - 15)), tokens().color(C::NeutralBackground1));
    QCOMPARE(pixel(menuImage, QPoint(0, 0)).alpha(), 0);
    menu->setActiveAction(submenu->menuAction());
    QTest::keyClick(menu, Qt::Key_Right);
    QTRY_VERIFY(submenu->isVisible());
    submenu->setActiveAction(group->actions().last());
    QTest::keyClick(submenu, Qt::Key_Return);
    QVERIFY(group->actions().last()->isChecked());
    QVERIFY(!group->actions().first()->isChecked());
    QTRY_VERIFY(!menu->isVisible());

    QSignalSpy toggled(pin, &QAction::toggled);
    split->showMenu();
    menu->setActiveAction(pin);
    QTest::keyClick(menu, Qt::Key_Return);
    QCOMPARE(toggled.count(), 1);
    QVERIFY(pin->isChecked());
    split->showMenu();
    QTest::keyClick(menu, Qt::Key_Escape);
    QTRY_VERIFY(!menu->isVisible());

    QSignalSpy created(create, &QAction::triggered);
    auto* primary = namedButton(*commands, "New entry");
    QVERIFY(primary && primary->isVisible());
    QTest::keyClick(primary, Qt::Key_Space);
    QCOMPARE(created.count(), 1);
    QCOMPARE(commands->overflowMenu()->actions().size(), 1);
    QCOMPARE(commands->overflowMenu()->actions().first(), extra);
    commands->setFixedWidth(100);
    QApplication::processEvents();
    QVERIFY(commands->overflowMenu()->actions().contains(create));
    auto* more = namedButton(*commands, "More commands");
    QVERIFY(more && more->isVisible());
    QTest::mouseClick(more, Qt::LeftButton);
    QTRY_VERIFY(commands->overflowMenu()->isVisible());
    commands->overflowMenu()->setActiveAction(create);
    QTest::keyClick(commands->overflowMenu(), Qt::Key_Return);
    QCOMPARE(created.count(), 2);
    delete create;
    QVERIFY(themedGrab(commands));
}

void DesktopTests::navigationAndTabs()
{
    FluentNavigationView view;
    auto* home = new FluentLabel("Meridian overview");
    auto* notes = new FluentLabel("Meridian notes");
    view.addItem("Home", icon(Id::Home), home);
    view.addHeader("Notebook");
    view.setItemEnabled(view.addItem("Locked", icon(Id::Folder)), false);
    const int notesIndex = view.addItem("Notes", icon(Id::File), notes);
    view.addFooterItem("Settings", icon(Id::Settings), new FluentLabel("Notebook settings"));
    view.resize(520, 310);
    view.show();
    QApplication::processEvents();
    QCOMPARE(view.contentStack()->currentWidget(), home);
    auto* homeButton = namedButton(view, "Home");
    auto* notesButton = namedButton(view, "Notes");
    QVERIFY(homeButton && notesButton);
    QVERIFY(themedGrab(&view));
    view.activateWindow();
    homeButton->setFocus(Qt::TabFocusReason);
    QTest::keyClick(homeButton, Qt::Key_Down);
    QTRY_VERIFY(notesButton->hasFocus());
    QSignalSpy opened(&view, &FluentNavigationView::itemInvoked);
    QTest::keyClick(notesButton, Qt::Key_Return);
    QCOMPARE(opened.count(), 1);
    QCOMPARE(view.currentIndex(), notesIndex);
    QCOMPARE(view.contentStack()->currentWidget(), notes);
    const int expanded = notesButton->width();
    view.setDisplayMode(FluentNavigationView::DisplayMode::Compact);
    QApplication::processEvents();
    QVERIFY(notesButton->isVisible());
    QVERIFY(notesButton->width() < expanded);
    view.setDisplayMode(FluentNavigationView::DisplayMode::Minimal);
    QVERIFY(!notesButton->isVisible());
    auto* toggle = namedButton(view, "Expand navigation");
    QVERIFY(toggle);
    QTest::mouseClick(toggle, Qt::LeftButton);
    QVERIFY(notesButton->isVisible());
    QTest::mouseClick(notesButton, Qt::LeftButton);
    QVERIFY(!view.isPaneOpen());
    QCOMPARE(opened.count(), 2);

    FluentTabView tabs;
    tabs.setAddButtonVisible(true);
    tabs.setTabsClosable(true);
    auto* first = new FluentLabel("Sketches");
    auto* second = new FluentLabel("Notes");
    tabs.addTab(first, "First");
    tabs.addTab(second, "Second");
    tabs.resize(460, 185);
    tabs.show();
    QVERIFY(themedGrab(&tabs));
    auto* bar = tabs.tabBar();
    QTest::keyClick(bar, Qt::Key_Right);
    QCOMPARE(tabs.currentWidget(), second);
    QSignalSpy add(&tabs, &FluentTabView::addRequested);
    auto* addButton = namedButton(tabs, "Add tab");
    QVERIFY(addButton && addButton->isVisible());
    QTest::keyClick(addButton, Qt::Key_Space);
    QCOMPARE(add.count(), 1);
    QSignalSpy close(&tabs, &QTabWidget::tabCloseRequested);
    auto* closer = bar->tabButton(1, QTabBar::RightSide);
    if (!closer)
        closer = bar->tabButton(1, QTabBar::LeftSide);
    QVERIFY(closer && closer->isVisible());
    QCOMPARE(closer->accessibleName(), QStringLiteral("Close tab"));
    QTest::keyClick(closer, Qt::Key_Space);
    QCOMPARE(close.count(), 1);
    QCOMPARE(close.first().first().toInt(), 1);

    FluentBreadcrumb crumbs;
    crumbs.setItems({"Lumen", "Meridian", "Drafts"});
    crumbs.show();
    QVERIFY(themedGrab(&crumbs));
    QSignalSpy used(&crumbs, &FluentBreadcrumb::itemActivated);
    auto* ancestor = namedButton(crumbs, "Meridian");
    QVERIFY(ancestor);
    QTest::keyClick(ancestor, Qt::Key_Space);
    QCOMPARE(used.count(), 1);
    QCOMPARE(used.first().first().toInt(), 1);
    QVERIFY(!namedButton(crumbs, "Drafts"));
}

void DesktopTests::layoutControls()
{
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* card = new FluentCard(&window);
    card->setElevation(FluentCard::Elevation::Flat);
    card->setTitle("Meridian");
    layout->addWidget(card);
    auto* accordion = new FluentAccordion(&window);
    auto* first = accordion->addSection("First", new FluentLabel("First body"));
    auto* second = accordion->addSection("Second", new FluentLabel("Second body"));
    first->setExpanded(true);
    layout->addWidget(accordion);
    auto* split = new FluentSplitter(&window);
    split->addWidget(new FluentLabel("List"));
    split->addWidget(new FluentLabel("Preview"));
    layout->addWidget(split);
    auto* area = new FluentScrollArea(&window);
    auto* content = new FluentLabel("Long view");
    content->setMinimumHeight(420);
    area->setWidget(content);
    area->setFixedHeight(130);
    layout->addWidget(area);

    window.resize(500, 560);
    window.show();
    QApplication::processEvents();
    QVERIFY(themedGrab(card));
    QCOMPARE(pixel(card->grab().toImage(), QPoint(card->width() / 2, 4)), tokens().color(C::NeutralBackground1));
    QVERIFY(first->contentWidget()->isVisible());
    auto* toggle = namedButton(*second, "Second");
    QVERIFY(toggle);
    QSignalSpy expanded(second, &FluentExpander::expandedChanged);
    QTest::keyClick(toggle, Qt::Key_Space);
    QCOMPARE(expanded.count(), 1);
    QVERIFY(!first->isExpanded());
    QVERIFY(second->contentWidget()->isVisible());
    accordion->setExclusive(false);
    first->setExpanded(true);
    QVERIFY(second->isExpanded());
    FluentTheme::instance().setReduceMotion(false);
    second->setExpanded(false);
    QTRY_VERIFY(!second->contentWidget()->isVisible());
    QVERIFY(themedGrab(accordion));

    auto* handle = split->handle(1);
    QVERIFY(handle->isVisible());
    QVERIFY(themedGrab(handle));
    const int before = split->sizes().first();
    const QPoint at = handle->rect().center();
    QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, at);
    const QPoint moved = at + QPoint(40, 0);
    QMouseEvent drag(QEvent::MouseMove, QPointF(moved), QPointF(handle->mapToGlobal(moved)),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(handle, &drag);
    QTest::mouseRelease(handle, Qt::LeftButton, Qt::NoModifier, at);
    QVERIFY(split->sizes().first() > before);
    const int resized = split->sizes().first();
    handle->setFocus(Qt::TabFocusReason);
    QVERIFY(handle->hasFocus());
    QTest::keyClick(handle, Qt::Key_Left);
    QVERIFY(split->sizes().first() < resized);
    const auto* accessibleHandle = QAccessible::queryAccessibleInterface(handle);
    QVERIFY(accessibleHandle);
    QCOMPARE(accessibleHandle->text(QAccessible::Name), QStringLiteral("Pane divider"));
    QVERIFY(!accessibleHandle->text(QAccessible::Description).isEmpty());

    auto* bar = qobject_cast<FluentScrollBar*>(area->verticalScrollBar());
    QVERIFY(bar && bar->maximum() > 0);
    QVERIFY(themedGrab(area));
    QVERIFY(themedGrab(bar));
    QStyleOptionSlider slider;
    slider.initFrom(bar);
    slider.orientation = Qt::Vertical;
    slider.minimum = bar->minimum();
    slider.maximum = bar->maximum();
    slider.pageStep = bar->pageStep();
    const auto thumb = bar->style()->subControlRect(QStyle::CC_ScrollBar, &slider, QStyle::SC_ScrollBarSlider, bar);
    QVERIFY(thumb.height() > 0 && thumb.height() < bar->height());
    QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, QPoint(bar->width() / 2, bar->height() - 8));
    QVERIFY(bar->value() > 0);
    QTest::keyClick(bar, Qt::Key_Home);
    QCOMPARE(bar->value(), bar->minimum());
}

void DesktopTests::modalAndAnchoredSurfaces()
{
    QWidget window;
    window.setAutoFillBackground(true);
    auto* layout = new QVBoxLayout(&window);
    auto* anchor = new FluentButton("Open", &window);
    layout->addWidget(anchor, 0, Qt::AlignLeft);
    layout->addStretch();
    window.resize(440, 410);
    window.show();
    window.activateWindow();
    anchor->setFocus(Qt::TabFocusReason);
    QApplication::processEvents();

    FluentDialog dialog(anchor);
    dialog.setTitle("Save entry?");
    dialog.setContentWidget(new FluentLabel("Meridian draft"));
    dialog.setPrimaryText("Save");
    dialog.setSecondaryText("Copy");
    QSignalSpy finished(&dialog, &QDialog::finished);
    const auto clearBackground = pixel(window.grab().toImage(), QPoint(15, window.height() - 20));
    dialog.open();
    QVERIFY(dialog.isVisible());
    QVERIFY(themedGrab(&dialog));
    QVERIFY(pixel(window.grab().toImage(), QPoint(15, window.height() - 20)) != clearBackground);
    QTest::keyClick(&dialog, Qt::Key_Return);
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.last().first().toInt(), int(QDialog::Accepted));
    QCOMPARE(pixel(window.grab().toImage(), QPoint(15, window.height() - 20)), clearBackground);
    dialog.open();
    QTest::mouseClick(dialog.secondaryButton(), Qt::LeftButton);
    QTRY_COMPARE(finished.count(), 2);
    QCOMPARE(finished.last().first().toInt(), int(FluentDialog::Secondary));
    dialog.open();
    QTest::keyClick(&dialog, Qt::Key_Escape);
    QTRY_COMPARE(finished.count(), 3);
    QCOMPARE(finished.last().first().toInt(), int(QDialog::Rejected));

    FluentFlyout flyout(anchor);
    flyout.setContentWidget(new FluentButton("Open entry"));
    QSignalSpy dismissed(&flyout, &FluentPopupSurface::dismissed);
    flyout.showFor(anchor);
    QTRY_VERIFY(flyout.isVisible());
    QVERIFY(themedGrab(&flyout));
    auto* child = namedButton(flyout, "Open entry");
    QVERIFY(child);
    QTest::keyClick(child, Qt::Key_Escape);
    QCOMPARE(dismissed.count(), 1);
    QVERIFY(!flyout.isVisible());
    flyout.showFor(anchor);
    QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, QPoint(10, window.height() - 10));
    QCOMPARE(dismissed.count(), 2);

    FluentTeachingTip tip(anchor);
    tip.setTitle("Pin entry");
    tip.setMessage("Keep Meridian at the top.");
    tip.addActionWidget(new FluentButton("Understood"));
    tip.showFor(anchor);
    QVERIFY(themedGrab(&tip));
    QTest::keyClick(namedButton(tip, "Dismiss tip"), Qt::Key_Space);
    QVERIFY(!tip.isVisible());
}

void DesktopTests::messagesAndToasts()
{
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* information = new FluentInfoBar;
    information->setTitle("Storage");
    information->setMessage("Archive older entries.");
    information->setSeverity(FluentInfoBar::Severity::Warning);
    auto* archive = new FluentButton("Archive");
    information->addActionWidget(archive);
    layout->addWidget(information);
    layout->addStretch();
    window.resize(580, 370);
    window.show();
    QVERIFY(themedGrab(information));
    const auto sample = pixel(information->grab().toImage(), QPoint(information->width() / 2, 3));
    QCOMPARE(sample, tokens().color(C::WarningBackground));
    QSignalSpy action(archive, &QPushButton::clicked);
    QTest::keyClick(archive, Qt::Key_Space);
    QCOMPARE(action.count(), 1);
    QSignalSpy dismissed(information, &FluentInfoBar::dismissed);
    auto* close = namedButton(*information, "Dismiss message");
    QVERIFY(close);
    QTest::mouseClick(close, Qt::LeftButton);
    QCOMPARE(dismissed.count(), 1);
    QVERIFY(!information->isOpen());
    information->setOpen(true);
    QVERIFY(information->isVisible());

    FluentToastManager manager(&window);
    auto* first = manager.post("Entry saved", "Meridian catalog", FluentInfoBar::Severity::Success, 0);
    auto* second = manager.post("Draft saved", "Lumen catalog", FluentInfoBar::Severity::Info, 0);
    QCOMPARE(manager.count(), 2);
    QVERIFY(first->geometry().bottom() < second->geometry().top());
    const int oldX = second->x();
    window.resize(700, window.height());
    QApplication::processEvents();
    QVERIFY(second->x() > oldX);
    QVERIFY(themedGrab(second));
    manager.post("Finished", "Fictional export", FluentInfoBar::Severity::Success, 80);
    QTRY_COMPARE(manager.count(), 2);
    second->dismiss();
    QCOMPARE(manager.count(), 1);
    QVERIFY(first->isVisible());
}

void DesktopTests::dateAndTimeControls()
{
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* calendar = new FluentCalendar(&window);
    auto* date = new FluentDatePicker(&window);
    auto* time = new FluentTimePicker(&window);
    date->setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
    time->setLocale(date->locale());
    layout->addWidget(calendar);
    layout->addWidget(date);
    layout->addWidget(time);
    window.resize(470, 530);
    window.show();
    calendar->setSelectedDate(QDate(2027, 5, 31));
    QSignalSpy selected(calendar, &FluentCalendar::dateActivated);
    QTest::keyClick(calendar->focusProxy(), Qt::Key_Right);
    QCOMPARE(calendar->displayedMonth(), QDate(2027, 6, 1));
    QCOMPARE(calendar->selectedDate(), QDate(2027, 5, 31));
    QTest::keyClick(calendar->focusProxy(), Qt::Key_Return);
    QCOMPARE(selected.count(), 1);
    QCOMPARE(calendar->selectedDate(), QDate(2027, 6, 1));
    calendar->setDateRange(QDate(2027, 6, 3), QDate(2027, 6, 8));
    QVERIFY(!calendar->selectedDate().isValid());
    QTest::keyClick(calendar->focusProxy(), Qt::Key_PageDown);
    QTest::keyClick(calendar->focusProxy(), Qt::Key_Return);
    QCOMPARE(calendar->selectedDate(), QDate(2027, 6, 8));
    QVERIFY(themedGrab(calendar));

    QSignalSpy dateChanged(date, &FluentDatePicker::dateChanged);
    date->setText("2027-06-15");
    QTest::keyClick(date, Qt::Key_Return);
    QCOMPARE(date->date(), QDate(2027, 6, 15));
    date->setText("2027-02-30");
    QTest::keyClick(date, Qt::Key_Return);
    QCOMPARE(date->validation(), FluentValidation::Error);
    QCOMPARE(dateChanged.count(), 1);
    QTest::keyClick(date, Qt::Key_F4);
    auto* datePopup = date->findChild<FluentPopupSurface*>();
    QVERIFY(datePopup && datePopup->isVisible());
    QVERIFY(themedGrab(datePopup));
    QTest::keyClick(date->calendar()->focusProxy(), Qt::Key_Right);
    QTest::keyClick(date->calendar()->focusProxy(), Qt::Key_Return);
    QCOMPARE(date->date(), QDate(2027, 6, 16));
    QVERIFY(!datePopup->isVisible());
    QCOMPARE(dateChanged.count(), 2);
    QVERIFY(themedGrab(date));

    time->setText("14:30");
    QTest::keyClick(time, Qt::Key_Return);
    QCOMPARE(time->time(), QTime(14, 30));
    QTest::keyClick(time, Qt::Key_F4);
    auto* timePopup = time->findChild<FluentPopupSurface*>();
    QVERIFY(timePopup && timePopup->isVisible());
    QVERIFY(themedGrab(timePopup));
    auto* minutes = timePopup->findChildren<FluentSpinBox*>().last();
    QTest::keyClick(minutes, Qt::Key_Up);
    QTest::keyClick(minutes, Qt::Key_Return);
    QCOMPARE(time->time(), QTime(14, 31));
    QVERIFY(!timePopup->isVisible());
    time->showPopup();
    QTest::keyClick(minutes, Qt::Key_Escape);
    QVERIFY(!timePopup->isVisible());
    QCOMPARE(time->time(), QTime(14, 31));
    QVERIFY(themedGrab(time));
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    DesktopTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "DesktopTests.moc"
