#pragma once

#include <QPointer>
#include <QVector>
#include <QWidget>

class QAbstractButton;
class QStackedWidget;
class QVBoxLayout;

namespace vizkit { namespace fluent {

class FluentButton;
class FluentScrollArea;

class FluentNavigationView : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(DisplayMode displayMode READ displayMode WRITE setDisplayMode NOTIFY displayModeChanged)
    Q_PROPERTY(bool paneOpen READ isPaneOpen WRITE setPaneOpen NOTIFY paneOpenChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentChanged)

public:
    enum class DisplayMode { Expanded, Compact, Minimal };
    Q_ENUM(DisplayMode)

    explicit FluentNavigationView(QWidget* parent = nullptr);
    int addItem(const QString& text, const QString& iconName = QString(), QWidget* page = nullptr);
    int addFooterItem(const QString& text, const QString& iconName = QString(), QWidget* page = nullptr);
    void addHeader(const QString& text);
    void setItemEnabled(int index, bool enabled);
    QStackedWidget* contentStack() const { return content_; }

    DisplayMode displayMode() const { return mode_; }
    void setDisplayMode(DisplayMode mode);
    bool isPaneOpen() const { return paneOpen_; }
    void setPaneOpen(bool open);
    int currentIndex() const { return current_; }
    void setCurrentIndex(int index);

signals:
    void displayModeChanged(DisplayMode mode);
    void paneOpenChanged(bool open);
    void currentChanged(int index);
    void itemInvoked(int index);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Item {
        QAbstractButton* button;
        QPointer<QWidget> page;
    };
    int insertItem(QVBoxLayout* layout, const QString& text, const QString& iconName, QWidget* page);
    void updatePane();

    QWidget* pane_;
    FluentButton* toggle_;
    FluentScrollArea* itemsArea_;
    QWidget* footer_;
    QVBoxLayout* itemsLayout_;
    QVBoxLayout* footerLayout_;
    QStackedWidget* content_;
    QVector<Item> items_;
    QVector<QWidget*> headers_;
    DisplayMode mode_ = DisplayMode::Expanded;
    bool paneOpen_ = true;
    int current_ = -1;
};

}} // namespace vizkit::fluent
