#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QPointer>
#include <QVector>
#include <QWidget>

class QAction;
class QHBoxLayout;

namespace vizkit { namespace fluent {

class FluentButton;
class FluentMenu;

class FluentCommandBar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)

public:
    explicit FluentCommandBar(QWidget* parent = nullptr);
    ~FluentCommandBar() override;
    QAction* addPrimaryAction(const QString& text, const QString& iconName = QString());
    void addPrimaryAction(QAction* action);
    QAction* addOverflowAction(const QString& text, const QString& iconName = QString());
    void addOverflowAction(QAction* action);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    FluentMenu* overflowMenu() const { return overflow_; }
    QSize minimumSizeHint() const override;

signals:
    void controlSizeChanged(FluentSize size);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    struct Command {
        QPointer<QAction> action;
        FluentButton* button;
    };
    void arrange();
    void syncButton(FluentButton* button, const QAction* action);

    QHBoxLayout* layout_;
    FluentButton* more_;
    FluentMenu* overflow_;
    QVector<Command> primary_;
    QVector<QPointer<QAction>> secondary_;
    FluentSize size_ = FluentSize::Medium;
};

}} // namespace vizkit::fluent
