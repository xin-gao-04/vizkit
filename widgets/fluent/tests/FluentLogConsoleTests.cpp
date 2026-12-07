#include <vizkit/fluent/FluentLogConsole.h>
#include <vizkit/fluent/FluentSearchBox.h>
#include <vizkit/fluent/FluentTheme.h>
#include <vizkit/fluent/FluentToggleButton.h>

#include "OffscreenPlatform.h"

#include <QApplication>
#include <QClipboard>
#include <QElapsedTimer>
#include <QPointer>
#include <QScrollBar>
#include <QSemaphore>
#include <QSet>
#include <QSignalSpy>
#include <QTableView>
#include <QTest>
#include <QThread>
#include <algorithm>
#include <array>
#include <memory>

using namespace vizkit::fluent;

namespace {

using Level = FluentLogConsole::Level;
using Column = FluentLogConsole::Column;

const QString source = QStringLiteral("storage");

QTableView* table(FluentLogConsole& console)
{
    return console.findChild<QTableView*>();
}

QString message(const FluentLogConsole& console, int row)
{
    return console.model()->index(row, static_cast<int>(Column::Message)).data().toString();
}

void showConsole(FluentLogConsole& console)
{
    console.resize(900, 420);
    console.show();
    QApplication::processEvents();
}

} // namespace

class FluentLogConsoleTests : public QObject
{
    Q_OBJECT

private slots:
    void levelFilterAndColumns();
    void searchAndNavigation();
    void replaceInteractiveSearch();
    void ringBuffer();
    void resizeDuringEviction();
    void followLatest();
    void destructionFromNotifications();
    void copyAndClear();
    void threadedAppend();
    void themePainting();
    void performance_data();
    void performance();
};

void FluentLogConsoleTests::levelFilterAndColumns()
{
    FluentLogConsole console;
    console.append(Level::Info, source, QStringLiteral("Opened"));
    console.append(Level::Warn, source, QStringLiteral("Retry"));
    console.append(Level::Warn, source, QStringLiteral("Timeout"));
    console.flushPending();

    QCOMPARE(console.entryCount(), 3);
    QCOMPARE(console.levelCount(Level::Warn), 2);
    const auto toggles = console.findChildren<FluentToggleButton*>();
    auto warn = std::find_if(toggles.cbegin(), toggles.cend(), [](FluentToggleButton* button) {
        return button->text() == QStringLiteral("Warn 2");
    });
    QVERIFY(warn != toggles.cend());
    (*warn)->click();
    QVERIFY(!console.isLevelVisible(Level::Warn));
    QCOMPARE(console.model()->rowCount(), 1);
    QCOMPARE(message(console, 0), QStringLiteral("Opened"));
    console.setLevelVisible(Level::Warn, true);
    QVERIFY((*warn)->isChecked());
    QCOMPARE(console.model()->rowCount(), 3);
    console.setColumnVisible(Column::Source, false);
    QVERIFY(!console.isColumnVisible(Column::Source));
    QVERIFY(table(console)->isColumnHidden(static_cast<int>(Column::Source)));
    console.setColumnVisible(Column::Source, true);
    QVERIFY(console.isColumnVisible(Column::Source));
}

void FluentLogConsoleTests::searchAndNavigation()
{
    FluentLogConsole console;
    console.append(Level::Info, source, QStringLiteral("Read id=42; read complete"));
    console.append(Level::Warn, source, QStringLiteral("Read id=17"));
    console.append(Level::Error, source, QStringLiteral("Write failed"));
    console.flushPending();
    showConsole(console);

    auto* search = console.findChild<FluentSearchBox*>();
    search->setFocus();
    table(console)->selectRow(2);
    QSignalSpy changed(&console, &FluentLogConsole::matchesChanged);
    console.setSearchText(QStringLiteral("read"));
    QCOMPARE(console.matchCount(), 3);
    QCOMPARE(console.model()->rowCount(), 3);
    QVERIFY(table(console)->selectionModel()->isRowSelected(2, {}));
    QCOMPARE(console.currentMatch(), 0);
    QTest::keyClick(search, Qt::Key_Return);
    QCOMPARE(console.currentMatch(), 1);
    QTest::keyClick(search, Qt::Key_F3);
    QCOMPARE(console.currentMatch(), 2);
    QTest::keyClick(search, Qt::Key_Return, Qt::ShiftModifier);
    QCOMPARE(console.currentMatch(), 1);
    QTest::keyClick(search, Qt::Key_F3, Qt::ShiftModifier);
    QCOMPARE(console.currentMatch(), 3);
    console.nextMatch();
    QCOMPARE(console.currentMatch(), 1);
    QCOMPARE(changed.last(), QVariantList({1, 3}));

    console.setFilterToMatches(true);
    QCOMPARE(console.model()->rowCount(), 2);
    console.setRegexEnabled(true);
    console.setSearchText(QStringLiteral("id=[0-9]+"));
    QCOMPARE(console.model()->rowCount(), 2);
    QCOMPARE(console.matchCount(), 2);
    console.setLevelVisible(Level::Warn, false);
    QCOMPARE(console.matchCount(), 1);
    QCOMPARE(console.model()->rowCount(), 1);
    console.append(Level::Info, source, QStringLiteral("Read id=99"));
    console.append(Level::Info, source, QStringLiteral("Opened"));
    console.flushPending();
    QCOMPARE(console.matchCount(), 2);
    QCOMPARE(console.model()->rowCount(), 2);
    console.setSearchText(QStringLiteral("["));
    QCOMPARE(search->validation(), FluentValidation::Error);
    QCOMPARE(console.matchCount(), 0);
    QCOMPARE(console.model()->rowCount(), 4);

    table(console)->setFixedWidth(180);
    QApplication::processEvents();
    auto* view = table(console);
    view->horizontalScrollBar()->setValue(0);
    const auto messageIndex = console.model()->index(0, static_cast<int>(Column::Message));
    QVERIFY(!view->viewport()->rect().intersects(view->visualRect(messageIndex)));
    console.setRegexEnabled(false);
    console.setSearchText(QStringLiteral("read"));
    QTest::keyClick(search, Qt::Key_F3);
    QCOMPARE(console.currentMatch(), 1);
    QVERIFY(view->viewport()->rect().intersects(view->visualRect(messageIndex)));
    console.setColumnVisible(Column::Message, false);
    QTest::keyClick(search, Qt::Key_F3, Qt::ShiftModifier);
    QCOMPARE(console.currentMatch(), 3);
    QVERIFY(view->viewport()->rect().intersects(view->visualRect(console.model()->index(1, 0))));
}

void FluentLogConsoleTests::replaceInteractiveSearch()
{
    FluentLogConsole console;
    constexpr int count = 100000;
    const QString repeated(256, QLatin1Char('a'));
    const auto time = QDateTime::currentDateTime();
    for (int i = 0; i < count; ++i)
        console.append(Level::Info, source, repeated, time);
    console.flushPending();
    console.setRegexEnabled(true);
    console.setFilterToMatches(true);
    auto* search = console.findChild<FluentSearchBox*>();
    QSignalSpy changed(&console, &FluentLogConsole::matchesChanged);

    QTest::keyClicks(search, ".");
    QCOMPARE(console.matchCount(), 0);
    QTest::qWait(180);
    QCOMPARE(console.matchCount(), 0);
    search->selectAll();
    QTest::keyClicks(search, "needle");
    console.append(Level::Warn, source, QStringLiteral("needle needle"), time);
    QTRY_COMPARE(console.matchCount(), 2);
    QCOMPARE(console.model()->rowCount(), 1);
    QCOMPARE(message(console, 0), QStringLiteral("needle needle"));
    QCOMPARE(changed.size(), 1);

    search->selectAll();
    QTest::keyClicks(search, ".");
    console.append(Level::Info, source, repeated, time);
    QTRY_COMPARE_WITH_TIMEOUT(console.matchCount(), (count - 1) * repeated.size() + 13, 15000);
    console.previousMatch();
    QCOMPARE(console.currentMatch(), console.matchCount());
    console.nextMatch();
    QCOMPARE(console.currentMatch(), 1);
}

void FluentLogConsoleTests::ringBuffer()
{
    FluentLogConsole console;
    QCOMPARE(console.capacity(), 100000);
    console.setCapacity(5);
    QSignalSpy inserted(console.model(), &QAbstractItemModel::rowsInserted);
    QSignalSpy removed(console.model(), &QAbstractItemModel::rowsRemoved);
    const auto feed = [&](int first, int last) {
        for (int i = first; i <= last; ++i)
            console.append(i % 2 ? Level::Warn : Level::Info, source, QString::number(i));
        console.flushPending();
    };
    console.setRegexEnabled(true);
    console.setSearchText(QStringLiteral("[0-9]+"));
    feed(0, 3);
    console.previousMatch();
    QCOMPARE(console.currentMatch(), 4);
    feed(4, 6);
    QCOMPARE(console.currentMatch(), 2);
    QCOMPARE(console.matchCount(), 5);
    QCOMPARE(inserted.size(), 2);
    QCOMPARE(removed.size(), 1);
    QCOMPARE(removed.first().at(1).toInt(), 0);
    QCOMPARE(removed.first().at(2).toInt(), 1);
    QCOMPARE(console.entryCount(), 5);
    QCOMPARE(message(console, 0), QStringLiteral("2"));
    QCOMPARE(message(console, 4), QStringLiteral("6"));
    QCOMPARE(console.levelCount(Level::Warn), 2);

    console.setCapacity(3);
    QCOMPARE(message(console, 0), QStringLiteral("4"));
    QCOMPARE(console.currentMatch(), 0);
    feed(7, 12);
    QCOMPARE(console.entryCount(), 3);
    QCOMPARE(message(console, 0), QStringLiteral("10"));
    QCOMPARE(message(console, 2), QStringLiteral("12"));
}

void FluentLogConsoleTests::resizeDuringEviction()
{
    FluentLogConsole console;
    console.setCapacity(5);
    for (int i = 0; i < 5; ++i)
        console.append(Level::Info, source, QString::number(i));
    console.flushPending();
    bool requested = false;
    connect(console.model(), &QAbstractItemModel::rowsRemoved, &console, [&] {
        if (!requested) {
            requested = true;
            console.setCapacity(2);
            QCOMPARE(console.capacity(), 5);
        }
    });
    for (int i = 5; i < 9; ++i)
        console.append(Level::Info, source, QString::number(i));
    console.flushPending();
    QVERIFY(requested);
    QTRY_COMPARE(console.capacity(), 2);
    QCOMPARE(console.entryCount(), 2);
    QCOMPARE(console.model()->rowCount(), 2);
    QCOMPARE(message(console, 0), QStringLiteral("7"));
    QCOMPARE(message(console, 1), QStringLiteral("8"));
}

void FluentLogConsoleTests::followLatest()
{
    FluentLogConsole console;
    console.setCapacity(100);
    showConsole(console);
    auto* view = table(console);
    auto* bar = view->verticalScrollBar();
    for (int i = 0; i < 100; ++i)
        console.append(Level::Info, source, QString::number(i));
    console.flushPending();
    QVERIFY(bar->maximum() > 0);
    QCOMPARE(bar->value(), bar->maximum());
    QVERIFY(console.isFollowingLatest());
    console.resize(console.width(), console.height() - 50);
    QApplication::processEvents();
    QCOMPARE(bar->value(), bar->maximum());
    QVERIFY(console.isFollowingLatest());

    QTest::keyClick(view, Qt::Key_Home, Qt::ControlModifier);
    QVERIFY(!console.isFollowingLatest());
    bar->setValue(25);
    const QString anchor = message(console, view->rowAt(0));
    console.append(Level::Info, source, QStringLiteral("100"));
    console.flushPending();
    QCOMPARE(message(console, view->rowAt(0)), anchor);
    QVERIFY(!console.isFollowingLatest());

    bar->setValue(bar->maximum());
    QVERIFY(console.isFollowingLatest());
    console.append(Level::Info, source, QStringLiteral("101"));
    console.flushPending();
    QCOMPARE(bar->value(), bar->maximum());
    view->scrollToTop();
    QVERIFY(!console.isFollowingLatest());
    console.jumpToLatest();
    QVERIFY(console.isFollowingLatest());
    QCOMPARE(bar->value(), bar->maximum());

    view->scrollToTop();
    QVERIFY(!console.isFollowingLatest());
    console.setSearchText(QStringLiteral("101"));
    console.setFilterToMatches(true);
    QCOMPARE(console.model()->rowCount(), 1);
    QVERIFY(console.isFollowingLatest());
    for (int i = 0; i < 40; ++i)
        console.append(Level::Info, source, QStringLiteral("101"));
    console.flushPending();
    QVERIFY(bar->maximum() > 0);
    QCOMPARE(bar->value(), bar->maximum());

    view->scrollToTop();
    QVERIFY(!console.isFollowingLatest());
    console.setCapacity(1);
    QCOMPARE(console.model()->rowCount(), 1);
    QVERIFY(console.isFollowingLatest());
    console.setCapacity(100);
    for (int i = 0; i < 40; ++i)
        console.append(Level::Info, source, QStringLiteral("101"));
    console.flushPending();
    QVERIFY(bar->maximum() > 0);
    QCOMPARE(bar->value(), bar->maximum());
}

void FluentLogConsoleTests::destructionFromNotifications()
{
    QPointer<FluentLogConsole> clearing = new FluentLogConsole;
    for (int i = 0; i < 100; ++i)
        clearing->append(Level::Info, source, QStringLiteral("Ready"));
    clearing->flushPending();
    showConsole(*clearing);
    table(*clearing)->scrollToTop();
    QVERIFY(!clearing->isFollowingLatest());
    connect(clearing.data(), &FluentLogConsole::followingLatestChanged, this, [clearing] {
        delete clearing.data();
    });
    clearing->clear();
    QVERIFY(clearing.isNull());

    QPointer<FluentLogConsole> resizing = new FluentLogConsole;
    resizing->append(Level::Info, source, QStringLiteral("Match"));
    resizing->append(Level::Info, source, QStringLiteral("Other"));
    resizing->flushPending();
    resizing->setSearchText(QStringLiteral("match"));
    QCOMPARE(resizing->matchCount(), 1);
    connect(resizing.data(), &FluentLogConsole::matchesChanged, this, [resizing] {
        delete resizing.data();
    });
    resizing->setCapacity(1);
    QVERIFY(resizing.isNull());
}

void FluentLogConsoleTests::copyAndClear()
{
    FluentLogConsole console;
    const QDateTime time(QDate(2026, 3, 18), QTime(12, 34, 56, 789), Qt::UTC);
    console.append(Level::Info, QStringLiteral("local\tstorage\n"), QStringLiteral("Opened\r\nnew\tfile"), time);
    console.append(Level::Debug, source, QStringLiteral("Read"), time);
    console.append(Level::Error, source, QStringLiteral("Closed"), time);
    console.flushPending();
    auto* view = table(console);
    auto* selection = view->selectionModel();
    selection->select(console.model()->index(2, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    selection->select(console.model()->index(0, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    console.setColumnVisible(Column::Source, false);
    const auto expected = QStringLiteral("2026-03-18 12:34:56.789\tInfo\tlocal storage \tOpened  new file\n"
                                         "2026-03-18 12:34:56.789\tError\tstorage\tClosed");
    QCOMPARE(console.selectedText(), expected);
    QTest::keyClick(view, Qt::Key_C, Qt::ControlModifier);
    QCOMPARE(QApplication::clipboard()->text(), expected);

    console.append(Level::Info, source, QStringLiteral("Pending"));
    console.clear();
    console.flushPending();
    QCOMPARE(console.entryCount(), 0);
    QCOMPARE(console.levelCount(Level::Info), 0);
    QCOMPARE(console.model()->rowCount(), 0);
    QVERIFY(console.selectedText().isEmpty());
}

void FluentLogConsoleTests::threadedAppend()
{
    FluentLogConsole console;
    QSignalSpy inserted(console.model(), &QAbstractItemModel::rowsInserted);
    constexpr int workerCount = 4;
    static constexpr int entriesPerWorker = 1000;
    QSemaphore stoppedAtMidpoint;
    QSemaphore resume;
    const auto append = [&](int worker, int begin, int end) {
        for (int i = begin; i < end; ++i)
            console.append(Level::Info, source, QString::number(worker * entriesPerWorker + i));
    };
    std::array<std::unique_ptr<QThread>, workerCount> workers;
    for (int worker = 0; worker < workerCount; ++worker) {
        workers[worker].reset(QThread::create([&, worker] {
            append(worker, 0, entriesPerWorker / 2);
            stoppedAtMidpoint.release();
            resume.acquire();
            append(worker, entriesPerWorker / 2, entriesPerWorker);
        }));
        workers[worker]->start();
    }
    const bool allStarted = stoppedAtMidpoint.tryAcquire(workerCount, 2000);
    const bool flushedWhileProducing = inserted.wait(2000);
    resume.release(workerCount);
    inserted.wait(2000);
    for (const auto& worker : workers)
        worker->wait();
    QTRY_COMPARE(console.entryCount(), workerCount * entriesPerWorker);
    QVERIFY(allStarted);
    QVERIFY(flushedWhileProducing);
    QVERIFY(inserted.size() >= 2);
    QSet<int> messages;
    for (int row = 0; row < console.entryCount(); ++row) {
        bool valid = false;
        const int id = message(console, row).toInt(&valid);
        QVERIFY(valid && id >= 0 && id < workerCount * entriesPerWorker);
        messages.insert(id);
    }
    QCOMPARE(messages.size(), workerCount * entriesPerWorker);
}

void FluentLogConsoleTests::themePainting()
{
    auto& theme = FluentTheme::instance();
    const auto mode = theme.mode();
    QWidget host;
    QPalette fixed = host.palette();
    fixed.setColor(QPalette::Window, Qt::white);
    host.setPalette(fixed);
    host.setAutoFillBackground(true);
    FluentLogConsole console(&host);
    console.append(Level::Warn, source, QStringLiteral("Retry to sync"));
    console.flushPending();
    console.setSearchText(QStringLiteral("sync"));
    console.nextMatch();
    host.resize(900, 420);
    console.resize(host.size());
    host.show();
    QApplication::processEvents();
    theme.setMode(FluentTheme::Mode::Light);
    const auto light = console.grab().toImage();
    theme.setMode(FluentTheme::Mode::Dark);
    const auto dark = console.grab().toImage();
    const auto darkBackground = theme.tokens().widgetPalette().color(QPalette::Window);
    const auto hostBackground = host.palette().color(QPalette::Window);
    const int toolbarY = table(console)->geometry().top() - 1;
    theme.setMode(mode);
    QVERIFY(!light.isNull());
    QVERIFY(!dark.isNull());
    QVERIFY(light != dark);
    QCOMPARE(hostBackground, QColor(Qt::white));
    QCOMPARE(dark.pixelColor(0, qRound(toolbarY * dark.devicePixelRatio())), darkBackground);
}

void FluentLogConsoleTests::performance_data()
{
    QTest::addColumn<bool>("worker");
    QTest::newRow("direct") << false;
    QTest::newRow("worker") << true;
}

void FluentLogConsoleTests::performance()
{
    QFETCH(bool, worker);
    constexpr int count = 200000;
    FluentLogConsole console;
    console.setCapacity(count);
    showConsole(console);
    const auto time = QDateTime::currentDateTime();
    const auto append = [&] {
        const auto completed = QStringLiteral("Update completed");
        const auto retry = QStringLiteral("Update queued for retry");
        for (int i = 0; i < count; ++i) {
            const auto level = i % 3 == 0 ? Level::Debug : Level::Info;
            console.append(level, source, i % 2 == 0 ? completed : retry, time);
        }
    };
    QElapsedTimer elapsed;
    elapsed.start();
    if (worker) {
        std::unique_ptr<QThread> thread(QThread::create(append));
        thread->start();
        thread->wait();
    } else {
        append();
    }
    const auto appendMs = elapsed.nsecsElapsed() / 1.e6;

    elapsed.restart();
    console.flushPending();
    const auto flushMs = elapsed.nsecsElapsed() / 1.e6;
    QCOMPARE(console.entryCount(), count);
    QCOMPARE(console.model()->rowCount(), count);

    elapsed.restart();
    console.setLevelVisible(Level::Debug, false);
    const auto levelMs = elapsed.nsecsElapsed() / 1.e6;
    QCOMPARE(console.model()->rowCount(), 133333);

    console.setFilterToMatches(true);
    elapsed.restart();
    console.setSearchText(QStringLiteral("completed"));
    const auto searchMs = elapsed.nsecsElapsed() / 1.e6;
    QCOMPARE(console.model()->rowCount(), 66666);

    elapsed.restart();
    table(console)->scrollToTop();
    const auto top = console.grab();
    console.jumpToLatest();
    const auto bottom = console.grab();
    const auto scrollMs = elapsed.nsecsElapsed() / 1.e6;
    QVERIFY(!top.isNull() && !bottom.isNull());
    QCOMPARE(table(console)->verticalScrollBar()->value(), table(console)->verticalScrollBar()->maximum());

    qInfo("Log console 200k (%s), ms: append %.2f, flush %.2f, level %.2f, search %.2f, scroll + two grabs %.2f",
          worker ? "worker" : "direct", appendMs, flushMs, levelMs, searchMs, scrollMs);
#ifdef NDEBUG
    QVERIFY(flushMs < 1500);
    QVERIFY(levelMs < 500);
    QVERIFY(searchMs < 500);
    QVERIFY(scrollMs < 100);
#else
    QVERIFY(flushMs < 5000);
    QVERIFY(levelMs < 1500);
    QVERIFY(searchMs < 1500);
    QVERIFY(scrollMs < 500);
#endif
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    FluentLogConsoleTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentLogConsoleTests.moc"
