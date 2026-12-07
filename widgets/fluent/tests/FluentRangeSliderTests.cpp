#include <vizkit/fluent/Fluent.h>
#include "OffscreenPlatform.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QMouseEvent>
#include <QSignalSpy>
#include <QTest>
#include <QVBoxLayout>

using namespace vizkit::fluent;

class RangeSliderTests : public QObject
{
    Q_OBJECT

private slots:
    void constraints();
    void keyboard();
    void drag();
    void themeAndPerformance();
};

void RangeSliderTests::constraints()
{
    FluentRangeSlider slider;
    slider.setRange(0, 100);
    slider.setMinimumGap(10);
    slider.setValues(25, 70);
    QSignalSpy ranges(&slider, &FluentRangeSlider::rangeChanged);
    QSignalSpy lowers(&slider, &FluentRangeSlider::lowerValueChanged);
    QSignalSpy uppers(&slider, &FluentRangeSlider::upperValueChanged);
    slider.setLowerValue(80);
    QCOMPARE(slider.lowerValue(), 60);
    slider.setUpperValue(40);
    QCOMPARE(slider.upperValue(), 70);
    QCOMPARE(lowers.size(), 1);
    QCOMPARE(uppers.size(), 0);
    QCOMPARE(ranges.size(), 1);
    slider.setValues(45, 30);
    QCOMPARE(slider.lowerValue(), 45);
    QCOMPARE(slider.upperValue(), 55);
    QCOMPARE(ranges.size(), 2);
    slider.setRange(4, 9);
    QCOMPARE(slider.lowerValue(), 4);
    QCOMPARE(slider.upperValue(), 9);
    QCOMPARE(slider.minimumGap(), 5);
}

void RangeSliderTests::keyboard()
{
    QWidget window;
    QVBoxLayout layout(&window);
    QLineEdit before;
    FluentRangeSlider slider;
    QLineEdit after;
    layout.addWidget(&before);
    layout.addWidget(&slider);
    layout.addWidget(&after);
    slider.setSingleStep(5);
    slider.setValues(20, 70);
    window.show();
    before.setFocus();
    QTRY_VERIFY(before.hasFocus());
    QTest::keyClick(&before, Qt::Key_Tab);
    auto* active = QApplication::focusWidget();
    QVERIFY(active);
    QCOMPARE(active->accessibleName(), QStringLiteral("Lower value"));
    QTest::keyClick(active, Qt::Key_Right);
    QCOMPARE(slider.lowerValue(), 25);
    QTest::keyClick(active, Qt::Key_Tab);
    active = QApplication::focusWidget();
    QVERIFY(active);
    QCOMPARE(active->accessibleName(), QStringLiteral("Upper value"));
    QTest::keyClick(active, Qt::Key_Left);
    QCOMPARE(slider.upperValue(), 65);
    QTest::keyClick(active, Qt::Key_Tab);
    QVERIFY(after.hasFocus());
    QTest::keyClick(&after, Qt::Key_Backtab);
    QCOMPARE(QApplication::focusWidget()->accessibleName(), QStringLiteral("Upper value"));
}

static void dragBy(FluentRangeSlider* slider, const QPoint& start, int pixels)
{
    const auto target = start + QPoint(pixels, 0);
    QTest::mousePress(slider, Qt::LeftButton, Qt::NoModifier, start);
    QMouseEvent move(QEvent::MouseMove, target, slider->mapToGlobal(target),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(slider, &move);
    QTest::mouseRelease(slider, Qt::LeftButton, Qt::NoModifier, target);
}

void RangeSliderTests::drag()
{
    FluentRangeSlider slider;
    slider.setRange(0, 100);
    slider.setSingleStep(5);
    slider.setValues(20, 60);
    slider.setMinimumGap(10);
    slider.resize(424, slider.sizeHint().height());
    slider.show();
    const int y = slider.height() / 2;
    dragBy(&slider, QPoint(212, y), 80);
    QCOMPARE(slider.lowerValue(), 40);
    QCOMPARE(slider.upperValue(), 80);
    dragBy(&slider, QPoint(172, y), 220);
    QCOMPARE(slider.lowerValue(), 70);
    QCOMPARE(slider.upperValue(), 80);
    dragBy(&slider, QPoint(312, y), 100);
    QCOMPARE(slider.lowerValue(), 90);
    QCOMPARE(slider.upperValue(), 100);

    slider.setMinimumGap(0);
    slider.setValues(50, 50);
    dragBy(&slider, QPoint(212, y), 80);
    QCOMPARE(slider.lowerValue(), 50);
    QCOMPARE(slider.upperValue(), 70);
}

void RangeSliderTests::themeAndPerformance()
{
    FluentRangeSlider slider;
    slider.setValues(20, 60);
    slider.setTickInterval(10);
    slider.setTickPosition(QSlider::TicksBothSides);
    slider.setValueLabelsVisible(true);
    slider.setLabelFormatter([](int value) { return QStringLiteral("%1%").arg(value); });
    slider.resize(424, slider.sizeHint().height());
    slider.show();
    auto& theme = FluentTheme::instance();
    const auto previous = theme.mode();
    theme.setMode(FluentTheme::Mode::Light);
    const auto light = slider.grab().toImage();
    theme.setMode(FluentTheme::Mode::Dark);
    const auto dark = slider.grab().toImage();
    theme.setMode(previous);
    QVERIFY(!light.isNull() && !dark.isNull() && light != dark);

    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < 250; ++i) {
        slider.setValues(i % 25, 60 + i % 25);
        slider.grab();
    }
    qInfo("250 range slider updates and grabs: %.2f ms", timer.nsecsElapsed() / 1e6);
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication app(argc, argv);
    RangeSliderTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentRangeSliderTests.moc"
