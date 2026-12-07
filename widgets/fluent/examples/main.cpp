#include "GalleryChinese.h"
#include "GalleryWindow.h"
#include "OffscreenPlatform.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QTimer>

int main(int argc, char* argv[])
{
    for (int i = 1; i < argc; ++i) {
        const QByteArray argument(argv[i]);
        const bool demoTour = argument == "--demo-tour" || argument.startsWith("--demo-tour=");
        if (argument == "--smoke" || argument.startsWith("--smoke=") || demoTour)
            vizkit::examples::useOffscreenPlatform();
        if (demoTour) {
            qputenv("QT_SCALE_FACTOR", "1");
            qputenv("QT_AUTO_SCREEN_SCALE_FACTOR", "0");
        }
    }
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    gallery::GalleryChinese chinese;
    app.installTranslator(&chinese);
    QCoreApplication::setApplicationName(QStringLiteral("VizKitFluentGallery"));
    QCommandLineParser arguments;
    arguments.addHelpOption();
    const QCommandLineOption smoke(QStringLiteral("smoke"), QStringLiteral("Capture every page in light and dark."),
                                   QStringLiteral("directory"));
    const QCommandLineOption tour(QStringLiteral("demo-tour"), QStringLiteral("Capture a timed gallery tour at 12 fps."),
                                  QStringLiteral("directory"));
    const QCommandLineOption clip(QStringLiteral("tour-clip"),
                                  QStringLiteral("Capture a focused --demo-tour clip: home, collections, inputs, dialogs, "
                                                 "charts-line, charts-more, theme, log-console, unit-inputs, "
                                                 "window-chrome, timeline, or dock."),
                                  QStringLiteral("name"));
    const QCommandLineOption exitTime(QStringLiteral("auto-exit"), QStringLiteral("Close after a delay."),
                                      QStringLiteral("milliseconds"));
    arguments.addOption(smoke);
    arguments.addOption(tour);
    arguments.addOption(clip);
    arguments.addOption(exitTime);
    arguments.process(app);
    if (arguments.isSet(clip) && (!arguments.isSet(tour) || arguments.value(clip).isEmpty()))
        arguments.showHelp(2);

    int timeout = 0;
    if (arguments.isSet(exitTime)) {
        bool valid = false;
        timeout = arguments.value(exitTime).toInt(&valid);
        if (!valid || timeout < 1)
            arguments.showHelp(2);
    }
    gallery::GalleryWindow window;
    window.show();
    if (arguments.isSet(smoke)) {
        QTimer::singleShot(0, &window, [&] { app.exit(window.captureAll(arguments.value(smoke)) ? 0 : 1); });
    } else if (arguments.isSet(tour)) {
        QTimer::singleShot(0, &window, [&] {
            app.exit(window.captureTour(arguments.value(tour), arguments.value(clip)) ? 0 : 1);
        });
    } else if (timeout > 0) {
        QTimer::singleShot(timeout, &app, &QApplication::quit);
    }
    return app.exec();
}