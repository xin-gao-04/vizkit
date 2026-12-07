#pragma once

#include <QTabWidget>

namespace vizkit { namespace fluent {

class FluentButton;

class FluentTabView : public QTabWidget
{
    Q_OBJECT
    Q_PROPERTY(bool addButtonVisible READ isAddButtonVisible WRITE setAddButtonVisible NOTIFY addButtonVisibleChanged)
public:
    explicit FluentTabView(QWidget* parent = nullptr);
    bool isAddButtonVisible() const;
    void setAddButtonVisible(bool visible);

signals:
    void addRequested();
    void addButtonVisibleChanged(bool visible);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    FluentButton* add_;
};

}} // namespace vizkit::fluent
