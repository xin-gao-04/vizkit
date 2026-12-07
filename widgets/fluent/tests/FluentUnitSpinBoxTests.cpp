#include <vizkit/fluent/Fluent.h>
#include "OffscreenPlatform.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QSignalSpy>
#include <QTest>
#include <QWheelEvent>
#include <cmath>

using namespace vizkit::fluent;

class MeasuredItem final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("unit:distance", "length:km")
    Q_PROPERTY(double distance MEMBER distance NOTIFY distanceChanged)

public:
    double distance = 1200.0;

signals:
    void distanceChanged();
};

class UnitSpinBoxTests : public QObject
{
    Q_OBJECT

private slots:
    void parsesAndReverts();
    void conversions();
    void customCategory();
    void steppingAndScrub();
    void displayOverflow();
    void deletionFromSignals();
    void propertyGrid();
    void exactIntegerProperty();
    void objectHint();
    void themeAndPerformance();
};

static void enter(QLineEdit* spin, const char* text)
{
    spin->selectAll();
    QTest::keyClicks(spin, text);
    QTest::keyClick(spin, Qt::Key_Return);
}

void UnitSpinBoxTests::parsesAndReverts()
{
    FluentUnitSpinBox spin;
    QSignalSpy edited(&spin, &QLineEdit::editingFinished);
    spin.setDisplayUnit(QStringLiteral("km"));
    enter(&spin, "1.2 km");
    QCOMPARE(spin.value(), 1200.0);
    QCOMPARE(spin.text(), QStringLiteral("1.20"));
    enter(&spin, "1200m");
    QCOMPARE(spin.value(), 1200.0);
    enter(&spin, " 1,200  metres ");
    QCOMPARE(spin.value(), 1200.0);
    enter(&spin, "1.3");
    QCOMPARE(spin.value(), 1300.0);
    enter(&spin, "-1,20 m");
    QCOMPARE(spin.value(), 1300.0);
    QCOMPARE(spin.text(), QStringLiteral("1.30"));
    QCOMPARE(spin.validation(), FluentValidation::Error);
    enter(&spin, "20 Hz");
    QCOMPARE(spin.validation(), FluentValidation::Error);
    spin.setUnitCategory(QStringLiteral("angle"));
    enter(&spin, "-3.5 deg");
    QCOMPARE(spin.value(), -3.5);
    QCOMPARE(spin.validation(), FluentValidation::None);
    spin.setUnitCategory(QStringLiteral("speed"));
    enter(&spin, "90 km/h");
    QCOMPARE(spin.value(), 25.0);
    QCOMPARE(edited.size(), 8);

    spin.setDisplayUnit(QStringLiteral("mph"));
    spin.setDecimals(0);
    spin.setValue(0.12345);
    QTest::keyClick(&spin, Qt::Key_Return);
    QCOMPARE(spin.value(), 0.12345);
}

void UnitSpinBoxTests::conversions()
{
    const struct { const char* category; int count; } expected[] = {
        {"length", 8}, {"time", 4}, {"angle", 2}, {"speed", 4}, {"frequency", 4}
    };
    for (const auto& entry : expected) {
        const auto category = FluentUnitTable::category(QString::fromLatin1(entry.category));
        QCOMPARE(category.units.size(), entry.count);
        for (const auto& unit : category.units) {
            double base = 0.0;
            double back = 0.0;
            QVERIFY(category.toBase(-2.75, unit.symbol, &base));
            QVERIFY(category.fromBase(base, unit.symbol, &back));
            QVERIFY(std::abs(back + 2.75) < 1e-10);
        }
    }
}

void UnitSpinBoxTests::customCategory()
{
    const FluentUnitCategory custom{QStringLiteral("temperature-test"), QStringLiteral("K"), {
        {QStringLiteral("K"), {QStringLiteral("kelvin")}},
        {QStringLiteral("C"), {QStringLiteral("celsius")}, 1.0, 273.15},
        {QStringLiteral("F"), {QStringLiteral("fahrenheit")}, 5.0 / 9.0, 255.3722222222222}
    }};
    QVERIFY(FluentUnitTable::registerCategory(custom));
    QVERIFY(!FluentUnitTable::registerCategory(custom));
    auto ambiguous = custom;
    ambiguous.name = QStringLiteral("ambiguous-temperature-test");
    ambiguous.units[2].aliases.append(QStringLiteral("CeLsIuS"));
    QVERIFY(!FluentUnitTable::registerCategory(ambiguous));

    FluentUnitSpinBox spin;
    spin.setUnitCategory(custom.name);
    spin.setDisplayUnit(QStringLiteral("C"));
    enter(&spin, "32 Fahrenheit");
    QVERIFY(std::abs(spin.value() - 273.15) < 1e-10);
    spin.setValue(298.15);
    QCOMPARE(spin.text(), QStringLiteral("25.00"));
    spin.setDisplayUnit(QStringLiteral("fahrenheit"));
    QCOMPARE(spin.displayUnit(), QStringLiteral("F"));
    QCOMPARE(spin.text(), QStringLiteral("77.00"));
}

void UnitSpinBoxTests::steppingAndScrub()
{
    FluentUnitSpinBox spin;
    spin.setRange(0.0, 100.0);
    spin.setSingleStep(2.0);
    spin.setValue(200.0);
    QCOMPARE(spin.value(), 100.0);
    enter(&spin, "-42 m");
    QCOMPARE(spin.value(), 0.0);
    spin.resize(240, spin.sizeHint().height());
    spin.show();
    spin.setFocus();
    QTRY_VERIFY(spin.hasFocus());
    QSignalSpy changes(&spin, &FluentUnitSpinBox::valueChanged);
    QTest::keyClick(&spin, Qt::Key_Up);
    QCOMPARE(spin.value(), 2.0);
    QTest::keyClick(&spin, Qt::Key_Down);
    QCOMPARE(spin.value(), 0.0);
    const auto center = spin.rect().center();
    QWheelEvent wheel(center, spin.mapToGlobal(center), QPoint(), QPoint(0, 120),
                      Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&spin, &wheel);
    QCOMPARE(spin.value(), 2.0);

    auto* label = spin.contentAfter();
    QVERIFY(label->isVisible());
    QCOMPARE(label->cursor().shape(), Qt::SizeHorCursor);
    const auto anchor = label->rect().center();
    QTest::mousePress(label, Qt::LeftButton, Qt::NoModifier, anchor);
    const auto scrub = [&](int pixels, Qt::KeyboardModifiers modifiers) {
        const QPoint pos = anchor + QPoint(pixels, 0);
        QMouseEvent move(QEvent::MouseMove, pos, label->mapToGlobal(pos),
                         Qt::NoButton, Qt::LeftButton, modifiers);
        QApplication::sendEvent(label, &move);
    };
    scrub(16, Qt::NoModifier);
    QCOMPARE(spin.value(), 10.0);
    scrub(20, Qt::ShiftModifier);
    QCOMPARE(spin.value(), 10.2);
    scrub(24, Qt::ControlModifier);
    QCOMPARE(spin.value(), 30.2);
    QTest::mouseRelease(label, Qt::LeftButton, Qt::NoModifier, anchor);
    QCOMPARE(changes.size(), 6);
}

void UnitSpinBoxTests::displayOverflow()
{
    FluentUnitSpinBox spin;
    spin.setDisplayUnit(QStringLiteral("mm"));
    spin.setValue(1e308);
    const auto* label = qobject_cast<QLabel*>(spin.contentAfter());
    QVERIFY(label);
    QCOMPARE(label->text(), QStringLiteral("m"));
    QCOMPARE(spin.text().toDouble(), 1e308);
    enter(&spin, "10");
    QCOMPARE(spin.value(), 10.0);
    QCOMPARE(label->text(), QStringLiteral("mm"));
    QCOMPARE(spin.text(), QStringLiteral("10000.00"));
}

void UnitSpinBoxTests::deletionFromSignals()
{
    QPointer<FluentUnitSpinBox> spin = new FluentUnitSpinBox;
    connect(spin, &FluentUnitSpinBox::textChanged, this, [spin] { delete spin.data(); });
    spin->setValue(1.0);
    QVERIFY(spin.isNull());

    spin = new FluentUnitSpinBox;
    spin->setValidation(FluentValidation::Error);
    connect(spin, &FluentUnitSpinBox::validationChanged, this, [spin] { delete spin.data(); });
    spin->setValue(1.0);
    QVERIFY(spin.isNull());

    for (bool wheel : {false, true}) {
        spin = new FluentUnitSpinBox;
        spin->show();
        spin->setFocus();
        QTRY_VERIFY(spin && spin->hasFocus());
        QSignalSpy finished(spin, &QLineEdit::editingFinished);
        connect(spin, &FluentUnitSpinBox::valueChanged, this, [spin] { delete spin.data(); });
        if (wheel) {
            const auto center = spin->rect().center();
            QWheelEvent event(center, spin->mapToGlobal(center), QPoint(), QPoint(0, 120),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(spin, &event);
        } else {
            QKeyEvent event(QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier);
            QApplication::sendEvent(spin, &event);
        }
        QVERIFY(spin.isNull());
        QVERIFY(finished.isEmpty());
    }
}

void UnitSpinBoxTests::propertyGrid()
{
    FluentPropertyDescriptor distance;
    distance.id = QStringLiteral("distance");
    distance.value = 1200.0;
    distance.minimum = 0.0;
    distance.maximum = 3000.0;
    distance.step = 50.0;
    distance.unitCategory = QStringLiteral("length");
    distance.unit = QStringLiteral("km");
    FluentPropertyGrid grid;
    grid.setProperties({distance});
    grid.resize(520, 240);
    grid.show();
    QTRY_VERIFY(grid.findChild<FluentUnitSpinBox*>());
    auto* spin = grid.findChild<FluentUnitSpinBox*>();
    QCOMPARE(spin->displayUnit(), distance.unit);
    QCOMPARE(spin->minimum(), 0.0);
    QCOMPARE(spin->maximum(), 3000.0);
    QCOMPARE(spin->singleStep(), 50.0);
    QSignalSpy edited(&grid, &FluentPropertyGrid::propertyEdited);
    enter(spin, "2.25 km");
    QCOMPARE(grid.value(distance.id).toDouble(), 2250.0);
    QCOMPARE(edited.size(), 1);
    QCOMPARE(edited.at(0).at(1).toDouble(), 1200.0);
    QCOMPARE(edited.at(0).at(2).toDouble(), 2250.0);
    QTest::keyClick(spin, Qt::Key_Up);
    QCOMPARE(grid.value(distance.id).toDouble(), 2300.0);
    enter(spin, "wrong");
    QCOMPARE(grid.value(distance.id).toDouble(), 2300.0);
    QCOMPARE(edited.size(), 2);

    auto other = distance;
    other.value = 1800.0;
    other.unit = QStringLiteral("m");
    grid.setPropertySets({{distance}, {other}});
    QTRY_VERIFY(grid.findChild<FluentUnitSpinBox*>() && grid.findChild<FluentUnitSpinBox*>()->text().isEmpty());
    enter(grid.findChild<FluentUnitSpinBox*>(), "1.20 km");
    QCOMPARE(grid.values(distance.id), QVariantList({1200.0, 1200.0}));
    QCOMPARE(edited.size(), 3);
    other.unitCategory = QStringLiteral("time");
    other.unit = QStringLiteral("s");
    grid.setPropertySets({{distance}, {other}});
    QVERIFY(grid.propertyIds().isEmpty());

    distance.id = QStringLiteral("unsigned-distance");
    distance.value = QVariant::fromValue(uint(1200));
    distance.minimum = QVariant();
    grid.setProperties({distance});
    const auto rowName = QStringLiteral("fluent-property-unsigned-distance");
    QTRY_VERIFY(grid.findChild<QWidget*>(rowName));
    auto* unsignedSpin = grid.findChild<QWidget*>(rowName)->findChild<FluentUnitSpinBox*>();
    QVERIFY(unsignedSpin);
    QVERIFY(!grid.setValue(distance.id, 4000u));
    QCOMPARE(grid.value(distance.id), QVariant::fromValue(uint(1200)));
    enter(unsignedSpin, "4 km");
    QCOMPARE(grid.value(distance.id), QVariant::fromValue(uint(3000)));
    enter(unsignedSpin, "-1 km");
    QCOMPARE(grid.value(distance.id), QVariant::fromValue(uint(0)));

    distance.id = QStringLiteral("short-distance");
    distance.value = QVariant::fromValue(short(1200));
    grid.setProperties({distance});
    const auto shortRow = QStringLiteral("fluent-property-short-distance");
    QTRY_VERIFY(grid.findChild<QWidget*>(shortRow));
    auto* shortSpin = grid.findChild<QWidget*>(shortRow)->findChild<FluentUnitSpinBox*>();
    QVERIFY(shortSpin);
    QVERIFY(!grid.setValue(distance.id, QVariant::fromValue(short(4000))));
    QVERIFY(!grid.setValue(distance.id, 65536));
    QCOMPARE(grid.value(distance.id).value<short>(), short(1200));
    enter(shortSpin, "2 km");
    QCOMPARE(grid.value(distance.id).value<short>(), short(2000));
}

void UnitSpinBoxTests::exactIntegerProperty()
{
    FluentPropertyDescriptor distance;
    distance.id = QStringLiteral("distance");
    distance.unitCategory = QStringLiteral("length");
    distance.unit = QStringLiteral("km");
    distance.value = QVariant::fromValue(9007199254740993LL);
    distance.maximum = QVariant::fromValue(9007199254740994LL);
    FluentPropertyGrid grid;
    grid.setProperties({distance});
    grid.resize(520, 240);
    grid.show();
    QTRY_VERIFY(grid.findChild<QWidget*>(QStringLiteral("fluent-property-distance")));
    auto* row = grid.findChild<QWidget*>(QStringLiteral("fluent-property-distance"));
    auto* text = row->findChild<FluentTextInput*>();
    QVERIFY(text);
    QVERIFY(!row->findChild<FluentUnitSpinBox*>());
    QCOMPARE(text->text(), QStringLiteral("9007199254740993"));
    QSignalSpy edited(&grid, &FluentPropertyGrid::propertyEdited);
    enter(text, "9007199254740994");
    QCOMPARE(grid.value(distance.id).toLongLong(), 9007199254740994LL);
    QCOMPARE(edited.size(), 1);
    QCOMPARE(edited.first().at(1).toLongLong(), 9007199254740993LL);
    QCOMPARE(edited.first().at(2).toLongLong(), 9007199254740994LL);
    enter(text, "9007199254740995");
    QCOMPARE(text->text(), QStringLiteral("9007199254740994"));
    QCOMPARE(edited.size(), 1);
}

void UnitSpinBoxTests::objectHint()
{
    MeasuredItem item;
    FluentPropertyGrid grid;
    grid.setObjects({&item});
    grid.resize(520, 240);
    grid.show();
    QTRY_VERIFY(grid.findChild<FluentUnitSpinBox*>());
    auto* spin = grid.findChild<FluentUnitSpinBox*>();
    QCOMPARE(spin->displayUnit(), QStringLiteral("km"));
    enter(spin, "1.45");
    QCOMPARE(item.distance, 1450.0);
}

void UnitSpinBoxTests::themeAndPerformance()
{
    FluentUnitSpinBox spin;
    spin.resize(240, spin.sizeHint().height());
    spin.show();
    auto& theme = FluentTheme::instance();
    const auto previous = theme.mode();
    theme.setMode(FluentTheme::Mode::Light);
    const auto light = spin.grab().toImage();
    theme.setMode(FluentTheme::Mode::Dark);
    const auto dark = spin.grab().toImage();
    theme.setMode(previous);
    QVERIFY(!light.isNull() && !dark.isNull() && light != dark);

    const auto category = FluentUnitTable::category(QStringLiteral("length"));
    const auto input = QStringLiteral("1,234.5 metres");
    const auto unit = QStringLiteral("m");
    double result = 0.0;
    QVERIFY(category.parse(input, unit, &result));
    QElapsedTimer timer;
    timer.start();
    double sum = 0.0;
    for (int i = 0; i < 10000; ++i) {
        category.parse(input, unit, &result);
        sum += result;
    }
    QCOMPARE(sum, 12345000.0);
    qInfo("10,000 unit parses: %.2f ms", timer.nsecsElapsed() / 1e6);
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication app(argc, argv);
    UnitSpinBoxTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentUnitSpinBoxTests.moc"
