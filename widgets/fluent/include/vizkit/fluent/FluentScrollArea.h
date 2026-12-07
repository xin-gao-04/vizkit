#pragma once

#include <QScrollArea>

namespace vizkit { namespace fluent {

class FluentScrollArea : public QScrollArea
{
    Q_OBJECT
public:
    explicit FluentScrollArea(QWidget* parent = nullptr);
};

}} // namespace vizkit::fluent
