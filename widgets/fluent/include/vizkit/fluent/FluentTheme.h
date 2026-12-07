#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QTimer>

namespace vizkit { namespace fluent {

class FluentTheme : public QObject
{
    Q_OBJECT
    Q_PROPERTY(Mode mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(bool dark READ isDark NOTIFY themeChanged)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent RESET resetAccent NOTIFY accentChanged)
    Q_PROPERTY(bool reduceMotion READ reduceMotion WRITE setReduceMotion NOTIFY reduceMotionChanged)

public:
    enum class Mode { Light, Dark, System };
    Q_ENUM(Mode)

    static FluentTheme& instance();
    Mode mode() const { return mode_; }
    bool isDark() const { return tokens_.isDark(); }
    QColor accent() const { return accent_; }
    bool reduceMotion() const { return reduceMotion_; }
    const FluentTokens& tokens() const { return tokens_; }

public slots:
    void setMode(Mode mode);
    void setAccent(const QColor& accent);
    void resetAccent();
    void setReduceMotion(bool reduce);

signals:
    void modeChanged(Mode mode);
    void accentChanged(const QColor& accent);
    void themeChanged();
    void reduceMotionChanged(bool reduce);

private:
    explicit FluentTheme(QObject* parent);
    void updateSystemTheme();

    Mode mode_ = Mode::System;
    QColor accent_;
    bool reduceMotion_ = false;
    FluentTokens tokens_;
    QTimer systemTimer_;
};

}} // namespace vizkit::fluent
