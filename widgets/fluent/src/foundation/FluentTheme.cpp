#include <vizkit/fluent/FluentTheme.h>

#include <QApplication>
#include <QPalette>
#include <QSettings>

namespace vizkit { namespace fluent {
namespace {

bool systemDark()
{
#ifdef Q_OS_WIN
    const QSettings settings(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows"
                                             "\\CurrentVersion\\Themes\\Personalize"),
                             QSettings::NativeFormat);
    const QVariant light = settings.value(QStringLiteral("AppsUseLightTheme"));
    if (light.isValid())
        return !light.toBool();
#endif
    return QApplication::palette().color(QPalette::Window).lightness() < 128;
}

} // namespace

FluentTheme& FluentTheme::instance()
{
    static auto* theme = new FluentTheme(qApp);
    return *theme;
}

FluentTheme::FluentTheme(QObject* parent) : QObject(parent), tokens_(systemDark())
{
    qRegisterMetaType<FluentSize>("FluentSize");
    qRegisterMetaType<FluentFieldAppearance>("FluentFieldAppearance");
    qRegisterMetaType<FluentValidation>("FluentValidation");
    qRegisterMetaType<FluentStatus>("FluentStatus");
    qRegisterMetaType<FluentTextStyle>("FluentTextStyle");
    connect(qApp, &QApplication::paletteChanged, this, &FluentTheme::updateSystemTheme);
#ifdef Q_OS_WIN
    // Qt 5 does not publish the Windows app color-scheme preference.
    systemTimer_.setInterval(1000);
    connect(&systemTimer_, &QTimer::timeout, this, &FluentTheme::updateSystemTheme);
    systemTimer_.start();
#endif
}

void FluentTheme::setMode(Mode mode)
{
    if (mode_ == mode)
        return;
    mode_ = mode;
#ifdef Q_OS_WIN
    if (mode_ == Mode::System)
        systemTimer_.start();
    else
        systemTimer_.stop();
#endif
    const bool dark = mode == Mode::Dark || (mode == Mode::System && systemDark());
    tokens_ = FluentTokens(dark, accent_);
    emit modeChanged(mode_);
    emit themeChanged();
}

void FluentTheme::setAccent(const QColor& accent)
{
    const QColor opaque = accent.isValid() ? QColor::fromRgb(accent.rgb()) : QColor();
    if (accent_ == opaque)
        return;
    accent_ = opaque;
    tokens_ = FluentTokens(tokens_.isDark(), accent_);
    emit accentChanged(accent_);
    emit themeChanged();
}

void FluentTheme::resetAccent()
{
    setAccent(QColor());
}

void FluentTheme::setReduceMotion(bool reduce)
{
    if (reduceMotion_ == reduce)
        return;
    reduceMotion_ = reduce;
    emit reduceMotionChanged(reduce);
}

void FluentTheme::updateSystemTheme()
{
    if (mode_ != Mode::System)
        return;
    const bool dark = systemDark();
    if (dark != tokens_.isDark()) {
        tokens_ = FluentTokens(dark, accent_);
        emit themeChanged();
    }
}

}} // namespace vizkit::fluent
