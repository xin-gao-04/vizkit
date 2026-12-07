#include <vizkit/fluent/Fluent.h>
#include <QApplication>
#include <QTimer>
#include <QVBoxLayout>

int main(int argc, char* argv[])
{
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication app(argc, argv);
    using namespace vizkit::fluent;
    auto& theme = FluentTheme::instance();
    QWidget window;
    window.setWindowTitle(QStringLiteral("Lantern notebook"));
    QVBoxLayout layout(&window);
    FluentTextInput title(QStringLiteral("Garden sketches"));
    title.setAccessibleName(QStringLiteral("Notebook title"));
    FluentButton appearance(QStringLiteral("Switch theme"));
    appearance.setAppearance(FluentButton::Appearance::Primary);
    layout.addWidget(&title);
    layout.addWidget(&appearance);
    const auto applyTheme = [&] { window.setPalette(theme.tokens().widgetPalette()); };
    QObject::connect(&theme, &FluentTheme::themeChanged, &window, applyTheme);
    QObject::connect(&appearance, &FluentButton::clicked, &window, [&] {
        theme.setMode(theme.isDark() ? FluentTheme::Mode::Light : FluentTheme::Mode::Dark);
    });
    applyTheme();
    window.show();
    const auto args = app.arguments();
    if (args.value(1) == QStringLiteral("--auto-exit") && args.value(2).toInt() > 0)
        QTimer::singleShot(args.at(2).toInt(), &app, &QApplication::quit);
    return app.exec();
}
