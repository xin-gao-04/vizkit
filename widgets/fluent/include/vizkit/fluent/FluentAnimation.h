#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QVariantAnimation>

namespace vizkit { namespace fluent {

class FluentAnimation : public QObject
{
    Q_OBJECT

public:
    explicit FluentAnimation(QObject* parent = nullptr);
    qreal value() const;
    bool isRunning() const;
    void transition(qreal from, qreal to, FluentMotion duration = FluentMotion::Normal,
                    FluentCurve curve = FluentCurve::Standard);
    void repeat(int milliseconds);
    void stop();

signals:
    void valueChanged(qreal value);

private:
    QVariantAnimation animation_;
};

}} // namespace vizkit::fluent
