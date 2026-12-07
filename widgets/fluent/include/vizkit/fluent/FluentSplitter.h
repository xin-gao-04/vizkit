#pragma once

#include <QSplitter>

namespace vizkit { namespace fluent {

class FluentSplitter : public QSplitter
{
    Q_OBJECT
public:
    explicit FluentSplitter(QWidget* parent = nullptr);
    explicit FluentSplitter(Qt::Orientation orientation, QWidget* parent = nullptr);

protected:
    QSplitterHandle* createHandle() override;
};

}} // namespace vizkit::fluent
