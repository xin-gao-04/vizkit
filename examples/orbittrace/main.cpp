#include "ParabolaDemo.h"
#include "../OffscreenPlatform.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QImage>
#include <QMouseEvent>
#include <QScreen>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

using namespace vizkit::orbittrace;
using vizkit::orbittrace::demo::ParabolaDemo;

namespace {

void setFictionalReference(TrajectoryCanvas& canvas)
{
    canvas.setLabReference({10.0, 20.0, 100.0});
}

void startLabDemo(TrajectoryCanvas& canvas)
{
    setFictionalReference(canvas);
    canvas.setTrackStyle(0, QStringLiteral("Track A"), QColor(103, 224, 224));
    canvas.setTrackStyle(1, QStringLiteral("Track B"), QColor(255, 174, 94));
    QElapsedTimer clock;
    clock.start();
    auto* timer = new QTimer(&canvas);
    timer->setTimerType(Qt::PreciseTimer);
    ParabolaDemo demo;
    demo.submit(canvas, 0.0);
    QObject::connect(timer, &QTimer::timeout, &canvas, [&canvas, timer, clock, demo, nextMs = 1LL]() mutable {
        const qint64 elapsedMs = clock.elapsed();
        while (nextMs <= elapsedMs) {
            if (demo.submit(canvas, nextMs++ * 0.001)) {
                timer->stop();
                break;
            }
        }
    });
    timer->start(40);
}

bool submitCaptureSamples(TrajectoryCanvas& canvas, double elapsed)
{
    const double t = elapsed - 2.0;
    const double angle = 1.35 * t;
    const QVector3D positions[] = {
        {float(-30 + 16 * std::cos(angle)), float(16 * std::sin(angle)), float(13 + 2.8 * t)},
        {float(23 + 19 * std::sin(angle * 0.8)), float(19 * std::sin(angle * 1.6)),
         float(20 + 8 * std::cos(angle * 0.8))},
        {float(-6 + 34 * std::sin(t * 0.24)), float(-23 + 11 * std::cos(t * 0.45)),
         float(5 + 33 * (1 - std::cos(t * 0.21)))}
    };
    for (int track = 0; track < 3; ++track) {
        if (!canvas.appendTrackSample(track, {elapsed, positions[track]}))
            return false;
    }
    return true;
}

void cameraEvent(TrajectoryCanvas& canvas, QEvent::Type type, QPoint at, Qt::MouseButton button,
                 Qt::MouseButtons buttons)
{
    QMouseEvent event(type, QPointF(at), button, buttons, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &event);
}

QString frameName(qint64 frame)
{
    return QStringLiteral("frame_%1.png").arg(frame + 1, 4, 10, QLatin1Char('0'));
}

bool captureFrames(const QString& path, int count, int fps, bool smoke)
{
    const QDir dir(path);
    if (!QDir().mkpath(dir.absolutePath()))
        return false;

    TrajectoryCanvas canvas;
    setFictionalReference(canvas);
    canvas.setTheme(TrajectoryTheme::Dark);
    canvas.setFont(QFont(QStringLiteral("Segoe UI"), 10));
    canvas.setTrackStyle(0, QStringLiteral("Track A"), QColor("#63dfdf"));
    canvas.setTrackStyle(1, QStringLiteral("Track B"), QColor("#ffad61"));
    canvas.setTrackStyle(2, QStringLiteral("Track C"), QColor("#c4a7ff"));
    canvas.setAttribute(Qt::WA_DontShowOnScreen);
    canvas.resize(1000, 700);
    canvas.show();

    // Preload two seconds so all three curves are visible in the first frame.
    const int leadSamples = 48;
    for (int sample = 0; sample < leadSamples; ++sample) {
        if (!submitCaptureSamples(canvas, 2.0 * sample / leadSamples))
            return false;
    }
    // Lay out the legend without delivering the wall-clock idle timer.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);

    // Drive the existing rotation gesture from the frame index.
    const QPoint start(300, 200);
    cameraEvent(canvas, QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
    const int stepsPerFrame = 4;
    qint64 nextStep = 0;
    QPoint last = start;
    for (int frame = 0; frame < count; ++frame) {
        canvas.setSpeedColoring(frame < (qint64(count) + 1) / 2);
        for (; nextStep <= qint64(frame) * stepsPerFrame; ++nextStep) {
            if (!submitCaptureSamples(canvas, 2.0 + nextStep / (double(fps) * stepsPerFrame)))
                return false;
        }
        const double progress = double(frame) / qMax(1, count - 1);
        last = start + QPoint(qRound(progress * 112), qRound(progress * 24));
        cameraEvent(canvas, QEvent::MouseMove, last, Qt::NoButton, Qt::LeftButton);
        if (frame == qint64(count) * 3 / 4 &&
            !canvas.selectSample(1, leadSamples + int(qint64(frame) * stepsPerFrame / 2)))
            return false;
        if (!canvas.grab().save(dir.filePath(frameName(frame)), "PNG"))
            return false;
    }
    cameraEvent(canvas, QEvent::MouseButtonRelease, last, Qt::LeftButton, Qt::NoButton);

    if (smoke) {
        const QImage first(dir.filePath(frameName(0)));
        const QImage lastFrame(dir.filePath(frameName(count - 1)));
        if (first.size() != QSize(1000, 700) || lastFrame.size() != first.size() ||
            first == lastFrame || !canvas.selectedSampleText().contains(QStringLiteral("Track B")))
            return false;
        for (int track = 0; track < 3; ++track) {
            if (canvas.displayVertexCount(track) < 3)
                return false;
        }
        QFile report(dir.filePath(QStringLiteral("motion-check.txt")));
        if (!report.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
            return false;
        QTextStream(&report) << "OrbitTrace UI smoke passed (3 tracks, " << count << " frames).\n";
    }
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    const QString mode = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();
    const bool capture = mode == QStringLiteral("--capture-frames");
    const bool smoke = mode == QStringLiteral("--smoke");
    if (capture || smoke) {
        vizkit::examples::useOffscreenPlatform();
        QApplication::setAttribute(Qt::AA_DisableHighDpiScaling);
    } else {
        QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
        QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
        for (int i = 1; i < argc; ++i) {
            const QString arg = QString::fromLocal8Bit(argv[i]);
            if (arg == QStringLiteral("--snapshot") || arg.startsWith(QStringLiteral("--snapshot=")))
                vizkit::examples::useOffscreenPlatform();
        }
    }
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("VizKitOrbitTraceDemo"));

    if (capture || smoke) {
        const auto args = app.arguments();
        bool countOk = false;
        bool fpsOk = false;
        const int count = smoke ? 8 : args.value(3).toInt(&countOk);
        const int fps = smoke ? 12 : args.value(4).toInt(&fpsOk);
        if (args.value(2).isEmpty() ||
            (smoke ? args.size() != 3 : args.size() != 5 || !countOk || !fpsOk || count <= 0 || fps <= 0)) {
            qCritical("Usage: VizKitOrbitTraceDemo --capture-frames <dir> <count> <fps> or --smoke <dir>");
            return 2;
        }
        if (captureFrames(args[2], count, fps, smoke))
            return 0;
        qCritical() << "Could not render OrbitTrace frames in" << args[2];
        return 1;
    }

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption snapshotOption(QStringLiteral("snapshot"),
        QStringLiteral("Save the example window as an image and exit."), QStringLiteral("file"));
    const QCommandLineOption lightOption(QStringLiteral("light"),
        QStringLiteral("Use the light theme."));
    parser.addOption(snapshotOption);
    parser.addOption(lightOption);
    parser.process(app);

    QWidget window;
    window.setWindowTitle(QStringLiteral("VizKit - OrbitTrace | Track B starts after 2 seconds"));
    const QRect available = QGuiApplication::primaryScreen()->availableGeometry();
    const QSize size(qMin(1120, available.width() - 48), qMin(740, available.height() - 56));
    window.resize(size);
    window.move(available.center() - QPoint(size.width() / 2, size.height() / 2));

    auto* layout = new QVBoxLayout(&window);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* canvas = new TrajectoryCanvas(&window);
    layout->addWidget(canvas);
    if (parser.isSet(lightOption))
        canvas->setTheme(TrajectoryTheme::Light);
    startLabDemo(*canvas);

    if (parser.isSet(snapshotOption)) {
        const QString snapshotPath = parser.value(snapshotOption);
        QTimer::singleShot(12800, Qt::PreciseTimer, &window, [&app, &window, snapshotPath] {
            const bool saved = window.grab().save(snapshotPath);
            if (!saved)
                qCritical() << "Could not save snapshot:" << snapshotPath;
            app.exit(saved ? 0 : 1);
        });
    }
    window.show();
    return app.exec();
}
