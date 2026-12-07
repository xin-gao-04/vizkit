#pragma once

#include <vizkit/fluent/FluentExpander.h>
#include <QVector>
#include <QPointer>

class QVBoxLayout;

namespace vizkit { namespace fluent {

class FluentAccordion : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(bool exclusive READ isExclusive WRITE setExclusive NOTIFY exclusiveChanged)
public:
    explicit FluentAccordion(QWidget* parent = nullptr);
    FluentExpander* addSection(const QString& title, QWidget* content);
    bool isExclusive() const { return exclusive_; }
    void setExclusive(bool exclusive);

signals:
    void exclusiveChanged(bool exclusive);

private:
    void collapseOthers(const FluentExpander* active);
    QVBoxLayout* layout_;
    QVector<QPointer<FluentExpander>> sections_;
    bool exclusive_ = true;
};

}} // namespace vizkit::fluent
