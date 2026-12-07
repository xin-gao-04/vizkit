#pragma once

#include <QStringList>
#include <QWidget>

class QHBoxLayout;

namespace vizkit { namespace fluent {

class FluentBreadcrumb : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QStringList items READ items WRITE setItems NOTIFY itemsChanged)

public:
    explicit FluentBreadcrumb(QWidget* parent = nullptr);
    QStringList items() const { return items_; }
    void setItems(const QStringList& items);

signals:
    void itemsChanged(const QStringList& items);
    void itemActivated(int index);

private:
    QHBoxLayout* layout_;
    QStringList items_;
};

}} // namespace vizkit::fluent
