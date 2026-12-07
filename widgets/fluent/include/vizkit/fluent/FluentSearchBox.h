#pragma once

#include <vizkit/fluent/FluentTextInput.h>

namespace vizkit { namespace fluent {

class FluentSearchBox : public FluentTextInput
{
    Q_OBJECT

public:
    explicit FluentSearchBox(QWidget* parent = nullptr);

signals:
    void searchRequested(const QString& query);
};

}} // namespace vizkit::fluent
