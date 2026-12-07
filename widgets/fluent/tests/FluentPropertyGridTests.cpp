#include <vizkit/fluent/Fluent.h>
#include "OffscreenPlatform.h"

#include <QApplication>
#include <QColorDialog>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QPointer>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTreeWidget>

using namespace vizkit::fluent;

namespace {

FluentPropertyDescriptor descriptor(const QString& id, const QVariant& value, const QString& category = QStringLiteral("Camera"))
{
    FluentPropertyDescriptor result;
    result.id = id;
    result.value = value;
    result.category = category;
    return result;
}

QWidget* editor(FluentPropertyGrid& grid, const QString& id)
{
    return grid.findChild<QWidget*>(QStringLiteral("fluent-property-") + id);
}

QTreeWidget* tree(FluentPropertyGrid& grid) { return grid.findChild<QTreeWidget*>(); }

void enterText(QLineEdit* field, const QString& text)
{
    field->setFocus();
    field->selectAll();
    QTest::keyClicks(field, text);
    QTest::keyClick(field, Qt::Key_Return);
}

class Camera : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int speed READ speed WRITE setSpeed NOTIFY speedChanged)
    Q_PROPERTY(bool enabled MEMBER enabled NOTIFY enabledChanged)
    Q_PROPERTY(Projection projection MEMBER projection)
    Q_PROPERTY(QString label READ label CONSTANT)

public:
    enum Projection { Perspective = 2, Orthographic = 7 };
    Q_ENUM(Projection)

    int speed() const { return speed_; }
    void setSpeed(int value)
    {
        if (speed_ == value)
            return;
        speed_ = value;
        emit speedChanged(speed_);
    }
    QString label() const { return QStringLiteral("Camera"); }

    Projection projection = Perspective;
    bool enabled = true;

signals:
    void speedChanged(int value);
    void enabledChanged();

private:
    int speed_ = 4;
};

class Light : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled MEMBER enabled)
    Q_PROPERTY(QString tint MEMBER tint)

public:
    bool enabled = false;
    QString tint = QStringLiteral("Blue");
};

class DynamicProperty : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariant setting MEMBER setting NOTIFY settingChanged)
    Q_PROPERTY(int detail READ detail CONSTANT)
    Q_PROPERTY(int first MEMBER first NOTIFY pairChanged)
    Q_PROPERTY(int second MEMBER second NOTIFY pairChanged)

public:
    int detail() const { return ++detailReads; }
    mutable int detailReads = 0;
    QVariant setting = 4;
    int first = 1;
    int second = 2;

signals:
    void settingChanged();
    void pairChanged();
};

} // namespace

class PropertyGridTests : public QObject
{
    Q_OBJECT

private slots:
    void editorTypes();
    void commitAndRoundTrip();
    void filterAndCollapse();
    void multipleDescriptorSets();
    void objectProperties();
    void multipleObjectsAndDestruction();
    void destructionDuringWrite();
    void rebindDuringWrite();
    void variantAndNotify();
    void valueConstraintsAndUndo();
    void preserveComponentDraft();
    void themeGrab();
    void performance();
};

void PropertyGridTests::editorTypes()
{
    FluentPropertyGrid grid;
    auto mode = descriptor(QStringLiteral("mode"), 2);
    mode.options = {{QStringLiteral("Perspective"), 2}, {QStringLiteral("Orthographic"), 7}};
    auto number = descriptor(QStringLiteral("speed"), 4.125);
    number.minimum = 1.0;
    number.maximum = 8.0;
    number.step = 0.125;
    number.decimals = 3;
    auto label = descriptor(QStringLiteral("label"), QStringLiteral("View"));
    label.readOnly = true;
    grid.setProperties({mode, number, label, descriptor(QStringLiteral("bool"), true), descriptor(QStringLiteral("int"), 10),
        descriptor(QStringLiteral("color"), QColor(54, 80, 130)), descriptor(QStringLiteral("point"), QPoint(1, 2)),
        descriptor(QStringLiteral("pointF"), QPointF(1.5, 2)), descriptor(QStringLiteral("size"), QSize(3, 4)),
        descriptor(QStringLiteral("sizeF"), QSizeF(3.5, 4)), descriptor(QStringLiteral("rect"), QRectF(1, 2, 3, 4))});
    grid.resize(650, 520);
    grid.show();
    QTRY_VERIFY(editor(grid, QStringLiteral("rect")));
    QCOMPARE(editor(grid, QStringLiteral("mode"))->findChild<FluentComboBox*>()->currentIndex(), 0);
    auto* spin = editor(grid, QStringLiteral("speed"))->findChild<FluentDoubleSpinBox*>();
    QVERIFY(spin);
    QCOMPARE(spin->minimum(), 1.0);
    QCOMPARE(spin->maximum(), 8.0);
    QCOMPARE(spin->singleStep(), 0.125);
    QCOMPARE(spin->decimals(), 3);
    QVERIFY(!editor(grid, QStringLiteral("label"))->findChild<FluentTextInput*>()->isEnabled());
    QVERIFY(editor(grid, QStringLiteral("bool"))->findChild<FluentCheckBox*>());
    QVERIFY(editor(grid, QStringLiteral("int"))->findChild<FluentSpinBox*>());
    auto* color = editor(grid, QStringLiteral("color"));
    QVERIFY(color->findChild<FluentTextInput*>());
    color->findChild<FluentButton*>()->click();
    auto* dialog = color->findChild<QColorDialog*>();
    QVERIFY(dialog && dialog->isVisible());
    dialog->reject();
    QCOMPARE(editor(grid, QStringLiteral("point"))->findChildren<FluentSpinBox*>().size(), 2);
    QCOMPARE(editor(grid, QStringLiteral("pointF"))->findChildren<FluentDoubleSpinBox*>().size(), 2);
    QCOMPARE(editor(grid, QStringLiteral("size"))->findChildren<FluentSpinBox*>().size(), 2);
    QCOMPARE(editor(grid, QStringLiteral("sizeF"))->findChildren<FluentDoubleSpinBox*>().size(), 2);
    QCOMPARE(editor(grid, QStringLiteral("rect"))->findChildren<FluentDoubleSpinBox*>().size(), 4);
}

void PropertyGridTests::commitAndRoundTrip()
{
    FluentPropertyGrid grid;
    const auto name = QStringLiteral("name");
    const auto count = QStringLiteral("count");
    const auto tint = QStringLiteral("tint");
    grid.setProperties({descriptor(name, QStringLiteral("Camera")), descriptor(count, 4), descriptor(tint, QColor(1, 2, 3))});
    grid.resize(600, 240);
    grid.show();
    QTRY_VERIFY(editor(grid, tint));
    QSignalSpy edited(&grid, &FluentPropertyGrid::propertyEdited);
    QVERIFY(grid.setValue(name, QStringLiteral("Light")));
    QCOMPARE(grid.value(name).toString(), QStringLiteral("Light"));
    QVERIFY(!grid.setValue(QStringLiteral("missing"), 1));
    auto* field = editor(grid, name)->findChild<FluentTextInput*>();
    QCOMPARE(field->text(), QStringLiteral("Light"));
    field->setFocus();
    field->selectAll();
    QTest::keyClicks(field, "Layer");
    QCOMPARE(edited.size(), 0);
    QCOMPARE(grid.value(name).toString(), QStringLiteral("Light"));
    QTest::keyClick(field, Qt::Key_Return);
    QCOMPARE(edited.size(), 1);
    QCOMPARE(edited.takeFirst(), (QVariantList{name, QStringLiteral("Light"), QStringLiteral("Layer")}));
    QCOMPARE(grid.value(name).toString(), QStringLiteral("Layer"));
    auto* spin = editor(grid, count)->findChild<FluentSpinBox*>();
    enterText(spin->findChild<QLineEdit*>(), QStringLiteral("12"));
    QCOMPARE(grid.value(count).toInt(), 12);
    QCOMPARE(edited.takeFirst(), (QVariantList{count, 4, 12}));
    enterText(editor(grid, tint)->findChild<FluentTextInput*>(), QStringLiteral("#80334455"));
    QCOMPARE(grid.value(tint).value<QColor>(), QColor(51, 68, 85, 128));
    QCOMPARE(edited.size(), 1);
}

void PropertyGridTests::filterAndCollapse()
{
    FluentPropertyGrid grid;
    auto speed = descriptor(QStringLiteral("speed"), 5);
    speed.displayName = QStringLiteral("Move Speed");
    grid.setProperties({speed, descriptor(QStringLiteral("enabled"), true),
        descriptor(QStringLiteral("tint"), QColor(1, 2, 3), QStringLiteral("Light"))});
    grid.resize(600, 240);
    grid.show();
    auto* camera = tree(grid)->topLevelItem(0);
    auto* light = tree(grid)->topLevelItem(1);
    QVERIFY(grid.isCategoryExpanded(QStringLiteral("Camera")));
    grid.setCategoryExpanded(QStringLiteral("Camera"), false);
    QVERIFY(!grid.isCategoryExpanded(QStringLiteral("Camera")));
    grid.findChild<FluentSearchBox*>()->setText(QStringLiteral("mOvE"));
    QVERIFY(camera->isExpanded());
    QVERIFY(!camera->child(0)->isHidden());
    QVERIFY(camera->child(1)->isHidden());
    QVERIFY(light->isHidden());
    grid.setFilterText(QStringLiteral("lIgHt"));
    QVERIFY(camera->isHidden());
    QVERIFY(!light->child(0)->isHidden());
    grid.setFilterText(QString());
    QVERIFY(!camera->isExpanded());
    grid.setCategoryExpanded(QStringLiteral("Camera"), true);
    QVERIFY(camera->isExpanded());
    tree(grid)->header()->resizeSection(0, 180);
    QCOMPARE(tree(grid)->columnWidth(0), 180);
    tree(grid)->header()->resizeSection(0, 800);
    QTRY_VERIFY(tree(grid)->horizontalScrollBar()->maximum() > 0);
}

void PropertyGridTests::multipleDescriptorSets()
{
    FluentPropertyGrid grid;
    const auto offset = QStringLiteral("offset");
    const auto title = QStringLiteral("title");
    grid.setPropertySets({{descriptor(offset, QPointF(3, 9)), descriptor(title, QStringLiteral("Camera")),
                           descriptor(QStringLiteral("unique"), true)},
                          {descriptor(offset, QPointF(5, 4)), descriptor(title, QStringLiteral("Light"))}});
    QCOMPARE(grid.propertyIds(), (QStringList{offset, title}));
    QVERIFY(grid.isMixed(offset));
    QVERIFY(!grid.value(title).isValid());
    grid.resize(600, 240);
    grid.show();
    QTRY_VERIFY(editor(grid, title));
    auto* field = editor(grid, title)->findChild<FluentTextInput*>();
    QCOMPARE(field->placeholderText(), QStringLiteral("Mixed"));
    QVERIFY(field->text().isEmpty());
    QSignalSpy edited(&grid, &FluentPropertyGrid::propertyEdited);
    auto* spin = editor(grid, offset)->findChild<FluentDoubleSpinBox*>();
    auto* numeric = spin->findChild<QLineEdit*>();
    QCOMPARE(numeric->placeholderText(), QStringLiteral("Mixed"));
    QVERIFY(numeric->text().isEmpty());
    enterText(numeric, QStringLiteral("3"));
    QCOMPARE(edited.size(), 1);
    const auto change = edited.takeFirst();
    QCOMPARE(change.at(1).toList(), (QVariantList{QPointF(3, 9), QPointF(5, 4)}));
    QCOMPARE(change.at(2).toList(), (QVariantList{QPointF(3, 9), QPointF(3, 4)}));
    enterText(field, QStringLiteral("Layer"));
    QCOMPARE(grid.value(title).toString(), QStringLiteral("Layer"));
    QCOMPARE(edited.size(), 1);
    QVERIFY(!grid.isMixed(title));
}

void PropertyGridTests::objectProperties()
{
    Camera camera;
    FluentPropertyGrid grid;
    grid.setObjects({&camera});
    QVERIFY(!grid.propertyIds().contains(QStringLiteral("objectName")));
    grid.resize(600, 240);
    grid.show();
    QTRY_VERIFY(editor(grid, QStringLiteral("projection")));
    QSignalSpy edited(&grid, &FluentPropertyGrid::propertyEdited);
    auto* speed = editor(grid, QStringLiteral("speed"))->findChild<FluentSpinBox*>();
    enterText(speed->findChild<QLineEdit*>(), QStringLiteral("9"));
    QCOMPARE(camera.speed(), 9);
    QCOMPARE(edited.takeFirst(), (QVariantList{QStringLiteral("speed"), 4, 9}));
    camera.setSpeed(16);
    QCOMPARE(speed->value(), 16);
    QVERIFY(grid.setValue(QStringLiteral("projection"), int(Camera::Orthographic)));
    QCOMPARE(camera.projection, Camera::Orthographic);
    QCOMPARE(editor(grid, QStringLiteral("projection"))->findChild<FluentComboBox*>()->currentIndex(), 1);
    camera.projection = Camera::Perspective;
    grid.refresh();
    QCOMPARE(grid.value(QStringLiteral("projection")).toInt(), int(Camera::Perspective));
    QVERIFY(!grid.setValue(QStringLiteral("label"), QStringLiteral("Other")));
    QCOMPARE(edited.size(), 0);
    grid.setObjects({&camera}, true);
    QVERIFY(grid.propertyIds().contains(QStringLiteral("objectName")));
}

void PropertyGridTests::multipleObjectsAndDestruction()
{
    Camera camera;
    auto* light = new Light;
    FluentPropertyGrid grid;
    const auto enabled = QStringLiteral("enabled");
    grid.setObjects({&camera, light});
    QCOMPARE(grid.propertyIds(), QStringList{enabled});
    QVERIFY(grid.isMixed(enabled));
    grid.resize(600, 240);
    grid.show();
    QTRY_VERIFY(editor(grid, enabled));
    auto* check = editor(grid, enabled)->findChild<FluentCheckBox*>();
    QCOMPARE(check->checkState(), Qt::PartiallyChecked);
    QSignalSpy edited(&grid, &FluentPropertyGrid::propertyEdited);
    check->click();
    QVERIFY(camera.enabled && light->enabled);
    QCOMPARE(edited.size(), 1);
    const auto change = edited.takeFirst();
    QCOMPARE(change.at(1).toList(), (QVariantList{true, false}));
    QCOMPARE(change.at(2).toBool(), true);
    delete light;
    QTRY_VERIFY(grid.propertyIds().contains(QStringLiteral("speed")));
    QCOMPARE(grid.value(enabled).toBool(), true);
    QCOMPARE(edited.size(), 0);
}

void PropertyGridTests::destructionDuringWrite()
{
    Camera camera;
    auto* deletedGrid = new FluentPropertyGrid;
    QPointer<FluentPropertyGrid> owner(deletedGrid);
    deletedGrid->setObjects({&camera});
    const auto destruction = connect(&camera, &Camera::speedChanged, this, [deletedGrid] { delete deletedGrid; });
    QVERIFY(!deletedGrid->setValue(QStringLiteral("speed"), 5));
    QVERIFY(!owner);
    disconnect(destruction);

    auto* peer = new Camera;
    FluentPropertyGrid grid;
    const auto speed = QStringLiteral("speed");
    grid.setObjects({&camera, peer});
    const auto removePeer = connect(&camera, &Camera::speedChanged, &grid, [peer] {
        delete peer;
        QCoreApplication::processEvents();
    });
    grid.resize(600, 240);
    grid.show();
    QTRY_VERIFY(editor(grid, speed));
    QSignalSpy edited(&grid, &FluentPropertyGrid::propertyEdited);
    enterText(editor(grid, speed)->findChild<QLineEdit*>(), QStringLiteral("9"));
    disconnect(removePeer);
    QCOMPARE(edited.size(), 1);
    QCOMPARE(edited.takeFirst(), (QVariantList{speed, 5, 9}));
    QTRY_COMPARE(grid.value(speed), QVariant(9));
}

void PropertyGridTests::rebindDuringWrite()
{
    Camera first;
    Camera second;
    FluentPropertyGrid grid;
    const auto speed = QStringLiteral("speed");
    grid.setObjects({&first, &second});
    connect(&first, &Camera::speedChanged, &grid, [&grid, &second] { grid.setObjects({&second}); });
    QVERIFY(!grid.setValue(speed, 9));
    QCOMPARE(first.speed(), 9);
    QCOMPARE(second.speed(), 4);
    QCOMPARE(grid.value(speed), QVariant(4));
    QVERIFY(grid.setValue(speed, 6));
    QCOMPARE(second.speed(), 6);
}

void PropertyGridTests::variantAndNotify()
{
    DynamicProperty object;
    FluentPropertyGrid grid;
    const auto setting = QStringLiteral("setting");
    grid.setObjects({&object});
    grid.resize(600, 280);
    grid.show();
    QTRY_VERIFY(editor(grid, setting));
    QVERIFY(editor(grid, setting)->findChild<FluentSpinBox*>());
    const auto detailReads = object.detailReads;
    object.first = 8;
    object.second = 9;
    emit object.pairChanged();
    QCOMPARE(grid.value(QStringLiteral("first")), QVariant(8));
    QCOMPARE(grid.value(QStringLiteral("second")), QVariant(9));
    QCOMPARE(object.detailReads, detailReads);
    QVERIFY(grid.setValue(setting, QStringLiteral("abc")));
    QCOMPARE(object.setting.userType(), int(QMetaType::QString));
    QCOMPARE(grid.value(setting), QVariant(QStringLiteral("abc")));
    QTRY_VERIFY(editor(grid, setting) && editor(grid, setting)->findChild<FluentTextInput*>());
    enterText(editor(grid, setting)->findChild<FluentTextInput*>(), QStringLiteral("xyz"));
    QCOMPARE(object.setting, QVariant(QStringLiteral("xyz")));

    DynamicProperty peer;
    grid.setObjects({&object, &peer});
    QVERIFY(!grid.propertyIds().contains(setting));
    peer.setting = QStringLiteral("other");
    emit peer.settingChanged();
    QVERIFY(grid.isMixed(setting));
}

void PropertyGridTests::valueConstraintsAndUndo()
{
    FluentPropertyGrid grid;
    const auto speed = QStringLiteral("speed");
    auto primary = descriptor(speed, 3);
    primary.maximum = 10;
    auto secondary = primary;
    secondary.value = 5;
    grid.setPropertySets({{primary}, {secondary}});
    const auto before = grid.values(speed);
    QCOMPARE(before, (QVariantList{3, 5}));
    QVERIFY(!grid.setValue(speed, 100));
    QVERIFY(!grid.setValues(speed, {7, 100}));
    QVERIFY(!grid.setValues(speed, {7}));
    QCOMPARE(grid.values(speed), before);
    QSignalSpy edited(&grid, &FluentPropertyGrid::propertyEdited);
    QVERIFY(grid.setValue(speed, 7));
    QCOMPARE(grid.value(speed), QVariant(7));
    QVERIFY(grid.setValues(speed, before));
    QCOMPARE(grid.values(speed), before);
    QCOMPARE(edited.size(), 0);

    auto mode = descriptor(QStringLiteral("mode"), 0);
    mode.options = {{QStringLiteral("Auto"), 0}, {QStringLiteral("Manual"), 1}};
    auto otherMode = mode;
    otherMode.options[0].text = QStringLiteral("Off");
    grid.setPropertySets({{mode}, {otherMode}});
    QVERIFY(grid.propertyIds().isEmpty());
}

void PropertyGridTests::preserveComponentDraft()
{
    FluentPropertyGrid grid;
    const auto offset = QStringLiteral("offset");
    grid.setProperties({descriptor(offset, QPointF(3, 9))});
    grid.resize(600, 200);
    grid.show();
    QTRY_VERIFY(editor(grid, offset));
    auto* x = editor(grid, offset)->findChild<QLineEdit*>();
    x->setFocus();
    x->selectAll();
    QTest::keyClicks(x, "7");
    QVERIFY(grid.setValue(offset, QPointF(3, 4)));
    QCOMPARE(x->text(), QStringLiteral("7"));
    QTest::keyClick(x, Qt::Key_Return);
    QCOMPARE(grid.value(offset).toPointF(), QPointF(7, 4));
}

void PropertyGridTests::themeGrab()
{
    FluentPropertyGrid grid;
    grid.setProperties({descriptor(QStringLiteral("name"), QStringLiteral("Camera"))});
    grid.resize(600, 220);
    grid.show();
    auto& theme = FluentTheme::instance();
    const auto previous = theme.mode();
    theme.setMode(FluentTheme::Mode::Light);
    const auto light = grid.grab().toImage();
    theme.setMode(FluentTheme::Mode::Dark);
    const auto dark = grid.grab().toImage();
    theme.setMode(previous);
    QVERIFY(!light.isNull() && !dark.isNull());
    QVERIFY(light != dark);
}

void PropertyGridTests::performance()
{
    QVector<FluentPropertyDescriptor> properties;
    for (int i = 0; i < 500; ++i)
        properties.append(descriptor(QStringLiteral("Layer %1").arg(i), QPointF(i, i + 1)));
    FluentPropertyGrid grid;
    grid.resize(640, 420);
    QElapsedTimer timer;
    timer.start();
    grid.setProperties(properties);
    const auto setup = timer.nsecsElapsed();
    grid.setFilterText(QStringLiteral("layer 4"));
    const auto filtered = timer.nsecsElapsed();
    grid.show();
    QTRY_VERIFY(editor(grid, QStringLiteral("Layer 4")));
    const auto shown = timer.nsecsElapsed();
    qInfo("500 properties: setProperties %.2f ms, filter %.2f ms, show %.2f ms, total %.2f ms",
          setup / 1e6, (filtered - setup) / 1e6, (shown - filtered) / 1e6, shown / 1e6);
    QVERIFY(shown < 1500 * 1000000LL);
    QCOMPARE(grid.propertyIds().size(), 500);
    QVERIFY(grid.findChildren<FluentDoubleSpinBox*>().size() < 40);
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    PropertyGridTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentPropertyGridTests.moc"
