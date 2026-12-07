#pragma once

#include <QList>
#include <QStringList>
#include <QVariant>
#include <QVector>
#include <QWidget>
#include <memory>

namespace vizkit { namespace fluent {

struct FluentPropertyOption
{
    QString text;
    QVariant value;
};

struct FluentPropertyDescriptor
{
    QString id;
    QString displayName;
    QString category;
    QString description;
    QVariant value;
    QVariant minimum;
    QVariant maximum;
    QVariant step;
    int decimals = 2;
    QVector<FluentPropertyOption> options;
    bool readOnly = false;
};

class FluentPropertyGrid : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filterTextChanged)

public:
    explicit FluentPropertyGrid(QWidget* parent = nullptr);
    ~FluentPropertyGrid() override;

    void setProperties(const QVector<FluentPropertyDescriptor>& properties);
    // Common IDs must have matching value types and options. The first set supplies labels and hints.
    void setPropertySets(const QVector<QVector<FluentPropertyDescriptor>>& sets);
    // Objects are caller-owned and must share the GUI thread. NOTIFY signals refresh values.
    void setObjects(const QList<QObject*>& objects, bool includeObjectName = false);

    QStringList propertyIds() const;
    // Returns an invalid QVariant for a missing or mixed property.
    QVariant value(const QString& id) const;
    bool isMixed(const QString& id) const;
    bool setValue(const QString& id, const QVariant& value);

    QString filterText() const;
    void setFilterText(const QString& text);
    void setSearchPlaceholderText(const QString& text);
    void setColumnTitles(const QString& name, const QString& value);
    bool isCategoryExpanded(const QString& category) const;
    void setCategoryExpanded(const QString& category, bool expanded);

public slots:
    void refresh(); // Rereads bound Q_PROPERTY values, including properties without NOTIFY.

signals:
    // A mixed value is represented here by a QVariantList in target order.
    void propertyEdited(const QString& id, const QVariant& oldValue, const QVariant& newValue);
    void filterTextChanged(const QString& text);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

}} // namespace vizkit::fluent
