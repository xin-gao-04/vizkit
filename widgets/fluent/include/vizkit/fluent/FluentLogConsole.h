#pragma once

#include <QDateTime>
#include <QWidget>
#include <memory>

class QAbstractItemModel;

namespace vizkit { namespace fluent {

class FluentLogConsole : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int capacity READ capacity WRITE setCapacity NOTIFY capacityChanged)
    Q_PROPERTY(bool followingLatest READ isFollowingLatest NOTIFY followingLatestChanged)

public:
    enum class Level { Trace, Debug, Info, Warn, Error };
    Q_ENUM(Level)
    enum class Column { Timestamp, Level, Source, Message };
    Q_ENUM(Column)

    explicit FluentLogConsole(QWidget* parent = nullptr);
    ~FluentLogConsole() override;

    // Thread-safe while the console is alive. Stop producers before destroying it.
    // All other methods are for the GUI thread. Pending entries publish in batches after about 16 ms.
    void append(Level level, const QString& source, const QString& message,
                const QDateTime& timestamp = QDateTime::currentDateTime());
    void flushPending();

    int capacity() const;
    void setCapacity(int capacity); // At least one entry. Defaults to 100,000.
    int entryCount() const;
    int levelCount(Level level) const;
    bool isLevelVisible(Level level) const;
    void setLevelVisible(Level level, bool visible);
    bool isColumnVisible(Column column) const;
    void setColumnVisible(Column column, bool visible);
    const QAbstractItemModel* model() const; // The filtered rows, in append order.

    // Searches messages case-insensitively, among the enabled levels.
    void setSearchText(const QString& text);
    void setRegexEnabled(bool enabled);
    void setFilterToMatches(bool enabled);
    int matchCount() const;
    int currentMatch() const; // One-based. Zero until a match is visited.
    bool isFollowingLatest() const;
    QString selectedText() const;

public slots:
    void nextMatch();
    void previousMatch();
    void jumpToLatest();
    void copySelection();
    void clear();

signals:
    void capacityChanged(int capacity);
    void followingLatestChanged(bool following);
    void matchesChanged(int current, int total);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void drainPending(bool scheduled);
    void scheduleSearch(int delay);
    void updateSearch(bool levelsChanged = false);
    void startSearch(bool levelsChanged);
    void processSearch();
    void publishSearch();
    void reconcileFollowing();
    void updateStatus();
    void setFollowingLatest(bool following);
    void navigateMatch(int direction);

    struct Private;
    std::unique_ptr<Private> d_;
};

}} // namespace vizkit::fluent
