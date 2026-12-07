#pragma once

#include <QScrollBar>

class QAbstractScrollArea;

namespace vizkit { namespace fluent {

class FluentControl;

class FluentScrollBar : public QScrollBar
{
    Q_OBJECT
public:
    explicit FluentScrollBar(Qt::Orientation orientation, QWidget* parent = nullptr);
    static void installOn(QAbstractScrollArea* area);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    FluentControl* control_;
};

}} // namespace vizkit::fluent
