#pragma once

#include <QMenu>

namespace vizkit { namespace fluent {

class FluentMenu : public QMenu
{
    Q_OBJECT
public:
    explicit FluentMenu(QWidget* parent = nullptr);
    explicit FluentMenu(const QString& title, QWidget* parent = nullptr);
    using QMenu::addMenu;
    FluentMenu* addMenu(const QString& title);
    QAction* addDangerAction(const QString& text);
    static void setDanger(QAction* action, bool danger = true);
    static void setIconName(QAction* action, const QString& name);
    void openBelow(QWidget* anchor);

protected:
    void paintEvent(QPaintEvent* event) override;
};

}} // namespace vizkit::fluent
