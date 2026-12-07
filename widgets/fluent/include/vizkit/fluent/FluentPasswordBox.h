#pragma once

#include <vizkit/fluent/FluentTextInput.h>

namespace vizkit { namespace fluent {

class FluentPasswordBox : public FluentTextInput
{
    Q_OBJECT
    Q_PROPERTY(bool revealed READ isRevealed WRITE setRevealed NOTIFY revealedChanged)

public:
    explicit FluentPasswordBox(QWidget* parent = nullptr);
    bool isRevealed() const { return echoMode() == QLineEdit::Normal; }
    void setRevealed(bool revealed);

signals:
    void revealedChanged(bool revealed);

private:
    QPointer<FluentButton> reveal_;
};

}} // namespace vizkit::fluent
