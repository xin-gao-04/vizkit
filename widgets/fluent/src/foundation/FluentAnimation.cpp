#include <vizkit/fluent/FluentAnimation.h>
#include <vizkit/fluent/FluentTheme.h>

namespace vizkit { namespace fluent {

FluentAnimation::FluentAnimation(QObject* parent) : QObject(parent)
{
    connect(&animation_, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& value) { emit valueChanged(value.toReal()); });
    connect(&FluentTheme::instance(), &FluentTheme::reduceMotionChanged, this, [this](bool reduce) {
        if (reduce && isRunning()) {
            const int end = animation_.loopCount() < 0 ? 0 : animation_.duration();
            animation_.stop();
            animation_.setCurrentTime(end);
        }
    });
}

qreal FluentAnimation::value() const { return animation_.currentValue().toReal(); }

bool FluentAnimation::isRunning() const { return animation_.state() == QAbstractAnimation::Running; }

void FluentAnimation::transition(qreal from, qreal to, FluentMotion duration, FluentCurve curve)
{
    stop();
    animation_.setLoopCount(1);
    animation_.setDuration(FluentTheme::instance().reduceMotion() ? 0 : FluentTokens::duration(duration));
    animation_.setEasingCurve(FluentTokens::curve(curve));
    animation_.setStartValue(from);
    animation_.setEndValue(to);
    animation_.start();
}

void FluentAnimation::repeat(int milliseconds)
{
    stop();
    animation_.setEasingCurve(QEasingCurve::Linear);
    animation_.setDuration(qMax(1, milliseconds));
    animation_.setLoopCount(-1);
    animation_.setStartValue(0.0);
    animation_.setEndValue(1.0);
    animation_.setCurrentTime(0);
    if (!FluentTheme::instance().reduceMotion())
        animation_.start();
}

void FluentAnimation::stop() { animation_.stop(); }

}} // namespace vizkit::fluent
