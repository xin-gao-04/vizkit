#pragma once

#include <vizkit/fluent/FluentSparkline.h>
#include <QStyledItemDelegate>

namespace vizkit { namespace fluent {

// Install per column. SparklineValuesRole supplies samples and DisplayRole can describe the cell.
class FluentSparklineDelegate : public QStyledItemDelegate
{
public:
    explicit FluentSparklineDelegate(QObject* parent = nullptr);
    FluentSparklineDelegate(FluentSparkline::Appearance appearance, QObject* parent = nullptr);
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

private:
    FluentSparkline::Appearance appearance_;
};

}} // namespace vizkit::fluent
