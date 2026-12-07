#include <vizkit/fluent/Fluent.h>
#include "OffscreenPlatform.h"

#include <QApplication>
#include <QHeaderView>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTest>
#include <QVBoxLayout>

using namespace vizkit::fluent;

namespace {

const FluentTokens& tokens() { return FluentTheme::instance().tokens(); }

QColor pixel(const QImage& image, const QPoint& logical)
{
    return image.pixelColor(qRound(logical.x() * image.devicePixelRatio()), qRound(logical.y() * image.devicePixelRatio()));
}

bool nonBlank(const QImage& image)
{
    if (image.isNull())
        return false;
    const auto first = image.pixel(0, 0);
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixel(x, y) != first)
                return true;
        }
    }
    return false;
}

QListView* options(QWidget& picker)
{
    return picker.findChild<QListView*>(QStringLiteral("fluent-picker-options"));
}

QString optionText(QWidget& picker, int row)
{
    auto* model = options(picker)->model();
    return model->index(row, 0).data().toString();
}

QStandardItem* addOption(QStandardItemModel& model, const QString& title, const QString& group,
                         const QString& secondary = QString())
{
    auto* item = new QStandardItem(title);
    item->setData(group, GroupRole);
    item->setData(secondary, SecondaryTextRole);
    model.appendRow(item);
    return item;
}

class LazyModel final : public QStandardItemModel
{
public:
    LazyModel()
    {
        auto* folder = new QStandardItem(QStringLiteral("Archive"));
        appendRow(folder);
        root_ = folder->index();
        appendRow(new QStandardItem(QStringLiteral("Second folder")));
    }

    bool hasChildren(const QModelIndex& parent = QModelIndex()) const override
    {
        return (parent.isValid() && parent == root_) || QStandardItemModel::hasChildren(parent);
    }

    bool canFetchMore(const QModelIndex& parent) const override
    {
        return parent.isValid() && parent == root_ && !requested_;
    }

    void fetchMore(const QModelIndex& parent) override
    {
        if (!canFetchMore(parent))
            return;
        requested_ = true;
        auto* loading = new QStandardItem(QStringLiteral("Loading archive"));
        loading->setData(true, LoadingRole);
        loading->setSelectable(false);
        itemFromIndex(parent)->appendRow(loading);
    }

    void complete()
    {
        auto* folder = itemFromIndex(root_);
        folder->removeRow(0);
        auto* notes = new QStandardItem(QStringLiteral("Lantern notebook"));
        notes->setCheckable(true);
        folder->appendRow(notes);
    }

private:
    QPersistentModelIndex root_;
    bool requested_ = false;
};

} // namespace

class CollectionTests final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void dropdownKeyboardAndModel();
    void filterAndCommit();
    void tagsAndMouseSelection();
    void treeKeyboardAndFetch();
    void gridSortAndSelection();
    void gridHoverAndSelectionRanges();
    void pagingAndNavigation();
    void listSelectionAndEmptyState();
    void themedGrabs_data();
    void themedGrabs();
};

void CollectionTests::init()
{
    auto& theme = FluentTheme::instance();
    theme.setMode(FluentTheme::Mode::Light);
    theme.setReduceMotion(true);
}

void CollectionTests::dropdownKeyboardAndModel()
{
    QStandardItemModel model;
    addOption(model, QStringLiteral("Aster"), QStringLiteral("Gardens"));
    addOption(model, QStringLiteral("Elm"), QStringLiteral("Gardens"))->setEnabled(false);
    addOption(model, QStringLiteral("Ink"), QStringLiteral("Studios"));
    addOption(model, QStringLiteral("Sable"), QStringLiteral("Studios"));
    QWidget host;
    auto* layout = new QVBoxLayout(&host);
    auto* combo = new FluentComboBox;
    combo->setModel(&model);
    combo->setCurrentIndex(0);
    layout->addWidget(combo);
    auto* other = new FluentButton(QStringLiteral("Outside"));
    layout->addSpacing(280);
    layout->addWidget(other);
    host.resize(330, 380);
    host.show();
    combo->setFocus(Qt::TabFocusReason);
    QApplication::processEvents();

    QSignalSpy activated(combo, &FluentComboBox::activated);
    QTest::keyClick(combo, Qt::Key_Down, Qt::AltModifier);
    QVERIFY(combo->isPopupVisible());
    QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(combo));
    auto* popup = combo->findChild<FluentPopupSurface*>();
    QVERIFY(popup->testAttribute(Qt::WA_ShowWithoutActivating));
    QVERIFY(popup->windowFlags() & Qt::WindowDoesNotAcceptFocus);
    QCOMPARE(optionText(*combo, 0), QStringLiteral("Gardens"));
    QCOMPARE(optionText(*combo, 3), QStringLiteral("Studios"));
    QTest::keyClick(combo, Qt::Key_Down);
    QTest::keyClick(combo, Qt::Key_Return);
    QVERIFY(!combo->isPopupVisible());
    QCOMPARE(combo->currentIndex(), 2);
    QCOMPARE(activated.count(), 1);
    QCOMPARE(combo->currentText(), QStringLiteral("Ink"));

    QTest::keyClicks(combo, "sa");
    QTest::keyClick(combo, Qt::Key_Return);
    QCOMPARE(combo->currentText(), QStringLiteral("Sable"));
    QTest::keyClick(combo, Qt::Key_Home);
    QTest::keyClick(combo, Qt::Key_Escape);
    QVERIFY(!combo->isPopupVisible());
    QCOMPARE(combo->currentText(), QStringLiteral("Sable"));
    combo->showPopup();
    QTest::mouseClick(other, Qt::LeftButton);
    QVERIFY(!combo->isPopupVisible());

    model.insertRow(0, new QStandardItem(QStringLiteral("Birch")));
    QCOMPARE(combo->currentIndex(), 4);
    QCOMPARE(combo->currentText(), QStringLiteral("Sable"));
    model.removeRow(4);
    QCOMPARE(combo->currentIndex(), -1);
    QVERIFY(combo->selectedIndexes().isEmpty());
}

void CollectionTests::filterAndCommit()
{
    const auto matches = FluentAutoComplete::matchRanges(QStringLiteral("Lantern LANTERN light"), QStringLiteral("lan"));
    QCOMPARE(matches.size(), 2);
    QCOMPARE(matches.at(0).first, 0);
    QCOMPARE(matches.at(1).first, 8);
    QCOMPARE(matches.at(1).second, 3);
    QVERIFY(FluentAutoComplete::matchRanges(QStringLiteral("Aster"), {}).isEmpty());
    const auto afterEmoji = FluentAutoComplete::matchRanges(QString::fromUtf8("🌿Paper"), QStringLiteral("pap"));
    QCOMPARE(afterEmoji.first().first, 2);

    QStandardItemModel model;
    addOption(model, QStringLiteral("Lantern studio"), QStringLiteral("Studios"), QStringLiteral("Ink and paper"));
    addOption(model, QStringLiteral("Paper workshop"), QStringLiteral("Studios"));
    addOption(model, QStringLiteral("Aster garden"), QStringLiteral("Gardens"));
    QWidget host;
    auto* layout = new QVBoxLayout(&host);
    auto* edit = new FluentAutoComplete;
    edit->setModel(&model);
    layout->addWidget(edit);
    auto* next = new FluentTextInput;
    layout->addWidget(next);
    QWidget::setTabOrder(edit, next);
    host.resize(360, 140);
    host.show();
    edit->setFocus(Qt::TabFocusReason);
    QApplication::processEvents();
    QSignalSpy activated(edit, &FluentAutoComplete::activated);

    QTest::keyClicks(edit, "paper");
    QVERIFY(edit->isPopupVisible());
    QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(edit));
    QCOMPARE(options(*edit)->model()->rowCount(), 3);
    QCOMPARE(optionText(*edit, 1), QStringLiteral("Lantern studio"));
    QTest::keyClick(edit, Qt::Key_End);
    QTest::keyClick(edit, Qt::Key_Home);
    QTest::keyClick(edit, Qt::Key_Down);
    QTest::keyClick(edit, Qt::Key_Tab);
    QCOMPARE(edit->text(), QStringLiteral("Paper workshop"));
    QCOMPARE(edit->currentIndex(), 1);
    QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(next));
    QCOMPARE(activated.count(), 1);
    QVERIFY(!edit->isPopupVisible());

    edit->setFocus();
    edit->selectAll();
    QTest::keyClicks(edit, "ghost");
    QCOMPARE(edit->currentIndex(), -1);
    QCOMPARE(optionText(*edit, 0), QStringLiteral("No matches"));
    edit->setLoading(true);
    QVERIFY(optionText(*edit, 0).startsWith(QStringLiteral("Loading")));
    edit->setLoading(false);
    QCOMPARE(optionText(*edit, 0), QStringLiteral("No matches"));
    QTest::keyClick(edit, Qt::Key_Escape);
    QCOMPARE(edit->text(), QStringLiteral("ghost"));
    QVERIFY(!edit->isPopupVisible());
    for (auto* button : edit->findChildren<FluentButton*>()) {
        if (button->accessibleName() == QStringLiteral("Clear text"))
            QTest::mouseClick(button, Qt::LeftButton);
    }
    QVERIFY(edit->text().isEmpty());
}

void CollectionTests::tagsAndMouseSelection()
{
    FluentAutoComplete edit;
    edit.setItems({QStringLiteral("Lumen"), QStringLiteral("Juniper"), QStringLiteral("Amber")});
    edit.setMultiSelect(true);
    edit.resize(440, 40);
    edit.show();
    edit.setFocus(Qt::TabFocusReason);
    QApplication::processEvents();
    QSignalSpy selected(&edit, &FluentAutoComplete::selectionChanged);
    QTest::keyClick(&edit, Qt::Key_Down, Qt::AltModifier);
    auto* list = options(edit);
    QVERIFY(list->isVisible());
    const auto first = list->model()->index(0, 0);
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualRect(first).center());
    QVERIFY(edit.isPopupVisible());
    QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(&edit));
    QTest::keyClick(&edit, Qt::Key_Down);
    QTest::keyClick(&edit, Qt::Key_Return);
    QCOMPARE(edit.selectedIndexes().size(), 2);
    QCOMPARE(selected.count(), 2);
    QTest::keyClick(&edit, Qt::Key_Escape);
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    auto tags = edit.findChildren<FluentTag*>();
    QCOMPARE(tags.size(), 2);
    FluentButton* remove = nullptr;
    for (auto* tag : tags) {
        if (tag->text() == QStringLiteral("Lumen"))
            remove = tag->findChild<FluentButton*>();
    }
    QVERIFY(remove);
    QVERIFY(remove->isVisible());
    QTest::mouseClick(remove, Qt::LeftButton);
    QCOMPARE(edit.selectedIndexes().size(), 1);
    QCOMPARE(edit.selectedIndexes().first().data().toString(), QStringLiteral("Juniper"));
    QTest::keyClick(&edit, Qt::Key_Backspace);
    QVERIFY(edit.selectedIndexes().isEmpty());
    QCOMPARE(selected.count(), 4);
}

void CollectionTests::treeKeyboardAndFetch()
{
    LazyModel model;
    FluentTreeView tree;
    tree.setModel(&model);
    tree.resize(340, 190);
    tree.show();
    tree.setFocus(Qt::TabFocusReason);
    const auto root = model.index(0, 0);
    tree.setCurrentIndex(root);
    QTest::keyClick(&tree, Qt::Key_Right);
    QVERIFY(tree.isExpanded(root));
    QTRY_COMPARE(model.rowCount(root), 1);
    QVERIFY(model.index(0, 0, root).data(LoadingRole).toBool());
    model.complete();
    QTest::keyClick(&tree, Qt::Key_Down);
    QCOMPARE(tree.currentIndex().data().toString(), QStringLiteral("Lantern notebook"));
    QTest::keyClick(&tree, Qt::Key_Space);
    QCOMPARE(tree.currentIndex().data(Qt::CheckStateRole).toInt(), static_cast<int>(Qt::Checked));
    QTest::keyClick(&tree, Qt::Key_Left);
    QCOMPARE(tree.currentIndex(), root);
    QTest::keyClick(&tree, Qt::Key_Left);
    QVERIFY(!tree.isExpanded(root));
    QTest::keyClick(&tree, Qt::Key_End);
    QCOMPARE(tree.currentIndex(), model.index(1, 0));
    QTest::keyClick(&tree, Qt::Key_Home);
    QCOMPARE(tree.currentIndex(), root);
    QTest::keyClicks(&tree, "sec");
    QCOMPARE(tree.currentIndex(), model.index(1, 0));
    QSignalSpy activated(&tree, &FluentTreeView::activated);
    QTest::keyClick(&tree, Qt::Key_Return);
    QCOMPARE(activated.count(), 1);
    tree.expandAll();
    QVERIFY(tree.isExpanded(root));
    tree.collapseAll();
    QVERIFY(!tree.isExpanded(root));
    model.setData(model.index(1, 0), QStringLiteral("Lantern sketches for the greenhouse with frames and paper samples"));
    const auto point = tree.visualRect(model.index(1, 0)).center();
    QHelpEvent tooltip(QEvent::ToolTip, point, tree.viewport()->mapToGlobal(point));
    QApplication::sendEvent(tree.viewport(), &tooltip);
    auto* surface = tree.findChild<FluentPopupSurface*>();
    QVERIFY(surface && surface->isVisible() && surface->isPassive());
}

void CollectionTests::gridSortAndSelection()
{
    QStandardItemModel model(4, 2);
    const int numbers[] = {14, 2, 31, 8};
    for (int i = 0; i < 4; ++i) {
        model.setItem(i, 0, new QStandardItem(QStringLiteral("Sketch %1").arg(i)));
        model.setData(model.index(i, 1), numbers[i]);
    }
    model.item(2, 0)->setEnabled(false);
    model.item(2, 1)->setEnabled(false);
    FluentDataGrid grid;
    grid.setModel(&model);
    grid.setSelectionColumnVisible(true);
    grid.resize(390, 220);
    grid.show();
    QApplication::processEvents();
    grid.sortByColumn(1, Qt::AscendingOrder);
    QCOMPARE(grid.model()->index(0, 1).data().toInt(), 2);
    QCOMPARE(grid.toSourceIndex(grid.model()->index(0, 1)), model.index(1, 1));
    QCOMPARE(grid.fromSourceIndex(model.index(3, 1)).row(), 1);
    auto* gutter = grid.verticalHeader();
    QTest::mouseClick(gutter->viewport(), Qt::LeftButton, Qt::NoModifier,
                      QPoint(gutter->width() / 2, gutter->sectionViewportPosition(0) + gutter->sectionSize(0) / 2));
    QCOMPARE(grid.selectionCheckState(), Qt::PartiallyChecked);
    auto* all = grid.findChild<FluentCheckBox*>(QStringLiteral("fluent-grid-select-all"));
    QVERIFY(all && all->isVisible());
    QCOMPARE(all->checkState(), Qt::PartiallyChecked);
    QTest::mouseClick(all, Qt::LeftButton);
    QCOMPARE(grid.selectionCheckState(), Qt::Checked);
    QCOMPARE(grid.selectionModel()->selectedRows().size(), 3);
    QTest::mouseClick(all, Qt::LeftButton);
    QCOMPARE(grid.selectionCheckState(), Qt::Unchecked);
    grid.setFocus(Qt::TabFocusReason);
    grid.setCurrentIndex(grid.model()->index(0, 0));
    QTest::keyClick(&grid, Qt::Key_Down);
    QCOMPARE(grid.currentIndex().row(), 1);
}

void CollectionTests::gridHoverAndSelectionRanges()
{
    QStandardItemModel model(8, 3);
    for (int row = 0; row < model.rowCount(); ++row) {
        for (int column = 0; column < model.columnCount(); ++column)
            model.setItem(row, column, new QStandardItem(QStringLiteral("Sketch %1").arg(row)));
    }
    model.item(1, 0)->setEnabled(false);
    model.item(3, 1)->setSelectable(false);
    FluentDataGrid grid;
    grid.setModel(&model);
    grid.setSelectionColumnVisible(true);
    grid.resize(430, 300);
    grid.show();
    QApplication::processEvents();

    class ViewportPaints final : public QObject {
    public:
        QRegion region;
    protected:
        bool eventFilter(QObject*, QEvent* event) override
        {
            if (event->type() == QEvent::Paint)
                region += static_cast<QPaintEvent*>(event)->region();
            return false;
        }
    } paints;
    grid.viewport()->installEventFilter(&paints);
    const auto center = [&grid](int row, int column) {
        return grid.visualRect(grid.model()->index(row, column)).center();
    };
    const auto move = [&grid](const QPoint& pos) {
        QMouseEvent event(QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(grid.viewport(), &event);
        QApplication::processEvents();
    };
    move(center(0, 0));
    paints.region = {};
    move(center(2, 0));
    QVERIFY(paints.region.contains(center(0, 1)));
    QVERIFY(paints.region.contains(center(2, 1)));
    QVERIFY(!paints.region.contains(center(4, 1)));

    const auto qtState = [&grid] {
        bool any = false, missing = false;
        for (int row = 0; row < grid.model()->rowCount(); ++row) {
            const auto flags = grid.model()->index(row, 0).flags();
            if ((flags & Qt::ItemIsEnabled) && (flags & Qt::ItemIsSelectable)) {
                if (grid.selectionModel()->isRowSelected(row, {}))
                    any = true;
                else
                    missing = true;
            }
        }
        return any ? (missing ? Qt::PartiallyChecked : Qt::Checked) : Qt::Unchecked;
    };
    grid.setAllRowsSelected(true);
    QCOMPARE(grid.selectionCheckState(), qtState());
    QCOMPARE(grid.selectionCheckState(), Qt::Checked);
    model.item(1, 0)->setEnabled(true);
    QCOMPARE(grid.selectionCheckState(), qtState());
    QCOMPARE(grid.selectionCheckState(), Qt::PartiallyChecked);
    grid.setAllRowsSelected(true);
    QCOMPARE(grid.selectionCheckState(), Qt::Checked);

    QItemSelection partial;
    partial.select(grid.fromSourceIndex(model.index(3, 0)), grid.fromSourceIndex(model.index(3, 0)));
    partial.select(grid.fromSourceIndex(model.index(3, 2)), grid.fromSourceIndex(model.index(3, 2)));
    grid.selectionModel()->select(partial, QItemSelectionModel::ClearAndSelect);
    QCOMPARE(grid.selectionCheckState(), qtState());
    QCOMPARE(grid.selectionCheckState(), Qt::PartiallyChecked);
    model.removeRow(3);
    QCOMPARE(grid.selectionCheckState(), Qt::Unchecked);
}

void CollectionTests::pagingAndNavigation()
{
    QStandardItemModel records;
    for (int i = 0; i < 53; ++i) {
        auto* item = new QStandardItem;
        item->setData(i, Qt::DisplayRole);
        records.appendRow(item);
    }
    QSortFilterProxyModel sorted;
    sorted.setSourceModel(&records);
    FluentPagingProxyModel window;
    window.setSourceModel(&sorted);
    window.setPageSize(10);
    QCOMPARE(window.pageCount(), 6);
    window.setPage(6);
    QCOMPARE(window.rowCount(), 3);
    QCOMPARE(window.index(0, 0).data().toInt(), 50);
    window.sort(0, Qt::DescendingOrder);
    QCOMPARE(window.index(0, 0).data().toInt(), 2);
    window.setPageSize(20);
    QCOMPARE(window.page(), 3);
    QCOMPARE(window.rowCount(), 13);
    records.removeRows(18, 35);
    QCOMPARE(window.totalRows(), 18);
    QCOMPARE(window.page(), 1);
    QCOMPARE(window.pageCount(), 1);
    QCOMPARE(window.rowCount(), 18);
    records.clear();
    QCOMPARE(window.rowCount(), 0);
    QCOMPARE(window.pageCount(), 0);

    FluentPagination pager;
    pager.setPageCount(37);
    pager.setPage(18);
    pager.show();
    QSignalSpy pages(&pager, &FluentPagination::pageChanged);
    auto* nineteen = pager.findChild<FluentButton*>(QStringLiteral("fluent-page-19"));
    QVERIFY(nineteen);
    QTest::mouseClick(nineteen, Qt::LeftButton);
    QCOMPARE(pager.page(), 19);
    QCOMPARE(pages.count(), 1);
    pager.setPageCount(5);
    QCOMPARE(pager.page(), 5);
    QCOMPARE(pages.count(), 2);
}

void CollectionTests::listSelectionAndEmptyState()
{
    QStandardItemModel model;
    for (const QString& name : {QStringLiteral("Ari"), QStringLiteral("Milo"), QStringLiteral("Nia")})
        model.appendRow(new QStandardItem(name));
    FluentListView list;
    list.setModel(&model);
    list.resize(340, 180);
    list.show();
    list.setFocus(Qt::TabFocusReason);
    QApplication::processEvents();
    QVERIFY(!list.emptyState()->isVisible());
    list.setCurrentIndex(model.index(0, 0));
    QTest::keyClick(&list, Qt::Key_Down);
    QCOMPARE(list.selectionModel()->selectedRows().size(), 1);
    QCOMPARE(list.currentIndex(), model.index(1, 0));
    list.setSelectionMode(QAbstractItemView::ExtendedSelection);
    QTest::keyClick(&list, Qt::Key_Down, Qt::ShiftModifier);
    QCOMPARE(list.selectionModel()->selectedRows().size(), 2);
    model.clear();
    QTRY_VERIFY(list.emptyState()->isVisible());
    list.emptyState()->setActionText(QStringLiteral("Add an entry"));
    QSignalSpy action(list.emptyState(), &FluentEmptyState::actionTriggered);
    auto* button = list.emptyState()->findChild<FluentButton*>();
    QVERIFY(button && button->isVisible());
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(action.count(), 1);
}

void CollectionTests::themedGrabs_data()
{
    QTest::addColumn<bool>("dark");
    QTest::newRow("light") << false;
    QTest::newRow("dark") << true;
}

void CollectionTests::themedGrabs()
{
    QFETCH(bool, dark);
    FluentTheme::instance().setMode(dark ? FluentTheme::Mode::Dark : FluentTheme::Mode::Light);
    const auto background = tokens().color(FluentColor::NeutralBackground1);
    const auto foreground = tokens().color(FluentColor::BrandForeground1);
    QStandardItemModel model;
    model.appendRow(new QStandardItem(QStringLiteral("Amber studio")));
    model.appendRow(new QStandardItem(QStringLiteral("Paper studio")));
    QWidget host;
    host.setPalette(tokens().widgetPalette());
    auto* layout = new QVBoxLayout(&host);
    auto* combo = new FluentComboBox;
    combo->setModel(&model);
    combo->setCurrentIndex(0);
    auto* edit = new FluentAutoComplete;
    edit->setModel(&model);
    edit->setText(QStringLiteral("Paper"));
    auto* tree = new FluentTreeView;
    tree->setModel(&model);
    tree->setFixedHeight(88);
    auto* list = new FluentListView;
    list->setModel(&model);
    list->setFixedHeight(88);
    auto* grid = new FluentDataGrid;
    grid->setModel(&model);
    grid->setFixedHeight(114);
    auto* pages = new FluentPagination;
    pages->setPageCount(42);
    pages->setPage(12);
    auto* empty = new FluentEmptyState;
    empty->setDescription(QStringLiteral("Add a drawing to see it here."));
    auto* skeleton = new FluentSkeleton;
    skeleton->setShape(FluentSkeleton::Shape::Circle);
    skeleton->setFixedSize(32, 32);
    QWidget* controls[] = {combo, edit, tree, list, grid, pages, empty, skeleton};
    for (auto* control : controls)
        layout->addWidget(control);
    host.resize(420, 560);
    host.show();
    tree->setCurrentIndex(model.index(0, 0));
    list->setCurrentIndex(model.index(0, 0));
    grid->setLoading(true);
    QApplication::processEvents();
    for (auto* control : controls)
        QVERIFY2(nonBlank(control->grab().toImage()), control->metaObject()->className());
    QCOMPARE(combo->height(), 32);
    QCOMPARE(edit->height(), 32);
    QCOMPARE(tree->visualRect(model.index(0, 0)).height(), 32);
    QCOMPARE(list->visualRect(model.index(0, 0)).height(), 32);
    QCOMPARE(grid->rowHeight(0), 32);
    QCOMPARE(pixel(list->viewport()->grab().toImage(), QPoint(3, 77)), background);
    QCOMPARE(pixel(tree->viewport()->grab().toImage(), QPoint(5, 15)), foreground);
    QCOMPARE(pixel(grid->viewport()->grab().toImage(), QPoint(2, 8)), background);
    QCOMPARE(pixel(skeleton->grab().toImage(), QPoint(16, 16)), tokens().color(FluentColor::NeutralBackground3));

    edit->setFocus(Qt::TabFocusReason);
    edit->showPopup();
    auto* popup = edit->findChild<FluentPopupSurface*>();
    QVERIFY(popup->isVisible());
    QVERIFY(nonBlank(popup->grab().toImage()));
    QCOMPARE(optionText(*edit, 0), QStringLiteral("Paper studio"));
    edit->hidePopup();
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    CollectionTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "CollectionTests.moc"
