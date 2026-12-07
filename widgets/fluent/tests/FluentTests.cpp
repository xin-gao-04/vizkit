#include <vizkit/fluent/Fluent.h>
#include "OffscreenPlatform.h"

#include <QApplication>
#include <QButtonGroup>
#include <QLineEdit>
#include <QMenu>
#include <QSignalSpy>
#include <QStyleOptionSpinBox>
#include <QTest>
#include <QVBoxLayout>

using namespace vizkit::fluent;
using C = FluentColor;
using T = FluentTokens;

namespace {

const FluentTokens& tokens() { return FluentTheme::instance().tokens(); }

QColor pixel(const QImage& image, int x, int y)
{
    return image.pixelColor(qRound(x * image.devicePixelRatio()), qRound(y * image.devicePixelRatio()));
}

bool nonBlank(const QImage& image)
{
    if (image.isNull())
        return false;
    const auto origin = image.pixel(0, 0);
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixel(x, y) != origin)
                return true;
        }
    }
    return false;
}

template<typename Widget>
QWidget* sample(const QString& text, QWidget* parent)
{
    auto* widget = new Widget(parent);
    widget->setText(text);
    return widget;
}

template<typename Widget>
QWidget* bare(QWidget* parent)
{
    return new Widget(parent);
}

FluentButton* action(QWidget& parent, const QString& label)
{
    for (auto* control : parent.findChildren<FluentButton*>()) {
        if (control->accessibleName() == label)
            return control;
    }
    return nullptr;
}

QRect spinStep(QAbstractSpinBox& spin, QStyle::SubControl part)
{
    QStyleOptionSpinBox option;
    option.initFrom(&spin);
    option.buttonSymbols = spin.buttonSymbols();
    return spin.style()->subControlRect(QStyle::CC_SpinBox, &option, part, &spin);
}

} // namespace

class FluentTests final : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void palettesAndMetrics();
    void themeNotificationsAndMotion();
    void iconProvidersAndHiDpi();
    void buttonsAndLinks();
    void selection();
    void sliders();
    void editors();
    void spinBoxes();
    void indicators();
    void popupAndTooltip();
    void themedGrabs_data();
    void themedGrabs();
};

void FluentTests::init()
{
    auto& theme = FluentTheme::instance();
    theme.setMode(FluentTheme::Mode::Light);
    theme.resetAccent();
    theme.setReduceMotion(true);
}

void FluentTests::palettesAndMetrics()
{
    const T light(false);
    const T dark(true);
    for (int index = 0; index < static_cast<int>(C::Count); ++index) {
        const auto token = static_cast<C>(index);
        QVERIFY(T::colorName(token)[0] != '\0');
        QVERIFY(light.color(token).isValid());
        QVERIFY(dark.color(token).isValid());
    }
    QCOMPARE(light.color(C::BrandBackground), QColor("#0f6cbd"));
    QCOMPARE(light.color(C::NeutralBackground1), QColor(Qt::white));
    QCOMPARE(dark.color(C::NeutralBackground1), QColor("#292929"));
    QCOMPARE(dark.color(C::SubtleBackground), QColor(Qt::transparent));
    QCOMPARE(light.neutral(0), QColor(Qt::black));
    QCOMPARE(light.neutral(100), QColor(Qt::white));
    for (int step = 20; step <= 160; step += 10)
        QVERIFY(light.brand(step).lightness() > light.brand(step - 10).lightness());
    QCOMPARE(T::controlHeight(FluentSize::Small), 24);
    QCOMPARE(T::controlHeight(FluentSize::Medium), 32);
    QCOMPARE(T::controlHeight(FluentSize::Large), 40);
    QCOMPARE(T::radius(FluentRadius::XLarge), 8);
    QCOMPARE(T::typography(FluentTextStyle::Caption2).lineHeight, 14);
    QCOMPARE(T::typography(FluentTextStyle::Title1).pixels, 32);
    QCOMPARE(T::duration(FluentMotion::Slower), 300);
    QCOMPARE(T::contrastingForeground(QColor("#C50F1F")), QColor(Qt::white));
    QCOMPARE(T::contrastingForeground(QColor("#479EF5")), QColor(Qt::black));
}

void FluentTests::themeNotificationsAndMotion()
{
    auto& theme = FluentTheme::instance();
    QSignalSpy changed(&theme, &FluentTheme::themeChanged);
    theme.setMode(FluentTheme::Mode::Dark);
    QVERIFY(theme.isDark());
    theme.setMode(FluentTheme::Mode::Dark);
    QCOMPARE(changed.count(), 1);
    const auto base = tokens().color(C::BrandBackground);
    theme.setAccent(QColor("#7252a5"));
    QVERIFY(base != tokens().color(C::BrandBackground));
    QCOMPARE(changed.count(), 2);
    theme.resetAccent();
    QCOMPARE(base, tokens().color(C::BrandBackground));
    theme.setMode(FluentTheme::Mode::System);
    QCOMPARE(theme.mode(), FluentTheme::Mode::System);

    FluentAnimation animation;
    animation.transition(0, 1);
    QVERIFY(!animation.isRunning());
    QCOMPARE(animation.value(), qreal(1));
    theme.setReduceMotion(false);
    animation.transition(0, 1);
    QVERIFY(animation.isRunning());
    theme.setReduceMotion(true);
    QVERIFY(!animation.isRunning());
    QCOMPARE(animation.value(), qreal(1));
}

void FluentTests::iconProvidersAndHiDpi()
{
    QPixmap pixmap(48, 48);
    pixmap.setDevicePixelRatio(2);
    pixmap.fill(Qt::transparent);
    qreal suppliedDpr = 0;
    QSize suppliedSize;
    FluentIcons::registerIcon("sample-shape", FluentIcons::PixmapProvider(
        [&](const QSize& size, qreal dpr, const QColor& ink) {
            suppliedDpr = dpr;
            suppliedSize = size;
            QPixmap provided(qRound(size.width() * dpr), qRound(size.height() * dpr));
            provided.setDevicePixelRatio(dpr);
            provided.fill(ink);
            return provided;
        }));
    QPainter painter(&pixmap);
    QVERIFY(FluentIcons::paint(painter, QRectF(0, 0, 8, 8), "Sample-Shape", Qt::red));
    QVERIFY(FluentIcons::paint(painter, QRectF(8, 8, 16, 16), FluentIcons::Id::Search, Qt::black));
    QVERIFY(!FluentIcons::paint(painter, QRectF(0, 0, 8, 8), "missing", Qt::red));
    painter.end();
    FluentIcons::unregisterIcon("sample-shape");
    QCOMPARE(suppliedDpr, qreal(2));
    QCOMPARE(suppliedSize, QSize(8, 8));
    QCOMPARE(pixel(pixmap.toImage(), 3, 3), QColor(Qt::red));
    QVERIFY(nonBlank(pixmap.toImage()));

    FluentButton button;
    button.setAppearance(FluentButton::Appearance::Primary);
    button.resize(40, 32);
    QPixmap rendered(button.size() * 2);
    rendered.setDevicePixelRatio(2);
    rendered.fill(Qt::transparent);
    button.render(&rendered);
    QCOMPARE(pixel(rendered.toImage(), 20, 16), tokens().color(C::BrandBackground));
}

void FluentTests::buttonsAndLinks()
{
    QWidget host;
    auto* layout = new QVBoxLayout(&host);
    auto* button = new FluentButton("Run");
    button->setAppearance(FluentButton::Appearance::Primary);
    layout->addWidget(button);
    auto* toggle = new FluentToggleButton("Pin");
    layout->addWidget(toggle);
    auto* split = new FluentSplitButton("New");
    layout->addWidget(split);
    auto* link = new FluentHyperlink("Details");
    link->setUrl(QUrl("gallery:/details"));
    layout->addWidget(link);
    host.show();
    QApplication::processEvents();

    QSignalSpy clicks(button, &FluentButton::clicked);
    QTest::keyClick(button, Qt::Key_Space);
    QCOMPARE(clicks.count(), 1);
    button->setLoading(true);
    QTest::mouseClick(button, Qt::LeftButton);
    QTest::keyClick(button, Qt::Key_Space);
    QCOMPARE(clicks.count(), 1);
    button->setLoading(false);
    toggle->setFocus(Qt::TabFocusReason);
    button->setFocus(Qt::TabFocusReason);
    QCOMPARE(pixel(button->grab().toImage(), button->width() / 2, 0), tokens().color(C::FocusStrokeOuter));
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(clicks.count(), 2);
    const auto fill = pixel(button->grab().toImage(), button->width() / 2, 0);
    QVERIFY(fill == tokens().color(C::BrandBackground) || fill == tokens().color(C::BrandBackgroundHover));

    QSignalSpy toggled(toggle, &FluentToggleButton::toggled);
    QTest::keyClick(toggle, Qt::Key_Space);
    QVERIFY(toggle->isChecked());
    QCOMPARE(toggled.count(), 1);

    auto* menu = new QMenu(split);
    menu->addAction("New item");
    QSignalSpy menuChanged(split, &FluentSplitButton::menuChanged);
    QSignalSpy primary(split, &FluentSplitButton::clicked);
    split->setMenu(menu);
    QTest::keyClick(split->primaryButton(), Qt::Key_Space);
    QCOMPARE(primary.count(), 1);
    QCOMPARE(split->menu(), menu);
    QTest::keyClick(split->primaryButton(), Qt::Key_Down, Qt::AltModifier);
    QVERIFY(menu->isVisible());
    QTest::keyClick(menu, Qt::Key_Escape);
    QVERIFY(!menu->isVisible());
    delete menu;
    QVERIFY(split->menu() == nullptr);
    QCOMPARE(menuChanged.count(), 2);

    QSignalSpy activated(link, &FluentHyperlink::activated);
    QTest::keyClick(link, Qt::Key_Return);
    QCOMPARE(activated.count(), 1);
    QCOMPARE(activated.takeFirst().at(0).toUrl(), link->url());
}

void FluentTests::selection()
{
    QWidget host;
    auto* layout = new QHBoxLayout(&host);
    auto* check = new FluentCheckBox("Select");
    auto* right = new FluentRadioButton("East");
    auto* left = new FluentRadioButton("West");
    auto* toggle = new FluentSwitch("Enable");
    for (auto* choice : {static_cast<QAbstractButton*>(check), static_cast<QAbstractButton*>(left),
                         static_cast<QAbstractButton*>(right), static_cast<QAbstractButton*>(toggle)})
        layout->addWidget(choice);
    check->setTristate(true);
    QButtonGroup group(&host);
    group.addButton(left);
    group.addButton(right);
    left->setChecked(true);
    host.show();
    host.activateWindow();
    QApplication::processEvents();
    QSignalSpy states(check, &QCheckBox::stateChanged);
    QTest::keyClick(check, Qt::Key_Space);
    QCOMPARE(check->checkState(), Qt::PartiallyChecked);
    QTest::keyClick(check, Qt::Key_Space);
    QCOMPARE(check->checkState(), Qt::Checked);
    QCOMPARE(states.count(), 2);

    left->setFocus();
    QVERIFY(left->hasFocus());
    QTest::keyClick(left, Qt::Key_Right);
    QVERIFY(right->isChecked());
    QVERIFY(!left->isChecked());

    QTest::keyClick(toggle, Qt::Key_Space);
    QVERIFY(toggle->isChecked());
    toggle->setEnabled(false);
    QTest::mouseClick(toggle, Qt::LeftButton);
    QVERIFY(toggle->isChecked());
}

void FluentTests::sliders()
{
    FluentSlider slider;
    slider.setValueToolTipEnabled(false);
    slider.setRange(0, 100);
    slider.setValue(40);
    slider.resize(160, 32);
    slider.show();
    QSignalSpy moved(&slider, &QSlider::valueChanged);
    QTest::keyClick(&slider, Qt::Key_Right);
    QCOMPARE(slider.value(), 41);
    QTest::mouseClick(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(150, 16));
    QVERIFY(slider.value() >= 95);
    QVERIFY(moved.count() >= 2);

    FluentSlider vertical(Qt::Vertical);
    vertical.setValueToolTipEnabled(false);
    vertical.setRange(0, 100);
    vertical.resize(32, 160);
    vertical.show();
    QTest::mouseClick(&vertical, Qt::LeftButton, Qt::NoModifier, QPoint(16, 10));
    QVERIFY(vertical.value() >= 95);
    vertical.setInvertedAppearance(true);
    QTest::mouseClick(&vertical, Qt::LeftButton, Qt::NoModifier, QPoint(16, 10));
    QVERIFY(vertical.value() <= 5);
}

void FluentTests::editors()
{
    QWidget host;
    auto* layout = new QVBoxLayout(&host);
    auto* input = new FluentTextInput;
    auto* password = new FluentPasswordBox;
    auto* search = new FluentSearchBox;
    auto* area = new FluentTextArea;
    layout->addWidget(input);
    layout->addWidget(password);
    layout->addWidget(search);
    layout->addWidget(area);
    input->setClearButtonEnabled(true);
    input->setContentBefore(new FluentLabel("km"));
    input->setContentAfter(new FluentLabel("N"));
    host.show();
    host.activateWindow();
    QApplication::processEvents();
    input->setFocus(Qt::MouseFocusReason);
    QVERIFY(input->hasFocus());
    QTest::keyClicks(input, "Sample");
    QCOMPARE(input->text(), QString("Sample"));
    QVERIFY(input->textMargins().left() > 4);
    QVERIFY(input->textMargins().right() > 4);
    FluentTheme::instance().setMode(FluentTheme::Mode::Dark);
    const auto inputPixels = input->grab().toImage();
    QCOMPARE(pixel(inputPixels, input->width() / 2, input->height() - 1), tokens().color(C::CompoundBrandStroke));
    QCOMPARE(pixel(inputPixels, input->width() / 2, input->height() - 2), tokens().color(C::CompoundBrandStroke));
    QCOMPARE(pixel(inputPixels, input->width() / 2, 5), tokens().color(C::NeutralBackground1));
    auto* clear = action(*input, "Clear text");
    QVERIFY(clear && clear->isVisible());
    QTest::mouseClick(clear, Qt::LeftButton);
    QVERIFY(input->text().isEmpty());
    QVERIFY(!clear->isVisible());
    input->undo();
    QCOMPARE(input->text(), QString("Sample"));
    input->setValidation(FluentValidation::Error);
    QCOMPARE(pixel(input->grab().toImage(), input->width() / 2, input->height() - 1),
             tokens().color(C::DangerForeground));
    password->setFocus(Qt::TabFocusReason);
    QTest::keyClick(password, Qt::Key_Backtab, Qt::ShiftModifier);
    QVERIFY(clear->hasFocus());
    QTest::keyClick(clear, Qt::Key_Backtab, Qt::ShiftModifier);
    QVERIFY(input->hasFocus());
    const auto keyboardFocus = input->grab().toImage();
    QCOMPARE(pixel(keyboardFocus, input->width() / 2, 0), tokens().color(C::FocusStrokeOuter));
    QCOMPARE(pixel(keyboardFocus, input->width() / 2, 2), tokens().color(C::FocusStrokeInner));
    const int stripe = T::stroke(FluentStroke::Thicker);
    QCOMPARE(pixel(keyboardFocus, input->width() / 2, input->height() - stripe - 1), tokens().color(C::DangerForeground));

    QSignalSpy reveal(password, &FluentPasswordBox::revealedChanged);
    password->setText("Sample");
    QCOMPARE(password->echoMode(), QLineEdit::Password);
    QTest::keyClick(password->contentAfter(), Qt::Key_Space);
    QCOMPARE(password->echoMode(), QLineEdit::Normal);
    QCOMPARE(password->text(), QString("Sample"));
    QCOMPARE(reveal.count(), 1);

    QSignalSpy submitted(search, &FluentSearchBox::searchRequested);
    QTest::keyClicks(search, "Lumen");
    QTest::keyClick(search, Qt::Key_Return);
    QCOMPARE(submitted.count(), 1);
    QCOMPARE(submitted.takeFirst().at(0).toString(), QString("Lumen"));
    QTest::mouseClick(search->contentBefore(), Qt::LeftButton);
    QCOMPARE(submitted.count(), 1);
    QCOMPARE(submitted.takeFirst().at(0).toString(), QString("Lumen"));

    QTest::keyClicks(area, "First");
    QTest::keyClick(area, Qt::Key_Return);
    QTest::keyClicks(area, "Second");
    QCOMPARE(area->toPlainText(), QString("First\nSecond"));
}

void FluentTests::spinBoxes()
{
    QWidget host;
    auto* layout = new QVBoxLayout(&host);
    auto* whole = new FluentSpinBox;
    auto* decimal = new FluentNumberBox;
    layout->addWidget(whole);
    layout->addWidget(decimal);
    whole->setRange(0, 8);
    whole->setValue(7);
    whole->setControlSize(FluentSize::Large);
    decimal->setDecimals(2);
    decimal->setSingleStep(0.25);
    decimal->setValue(1.25);
    host.show();
    QApplication::processEvents();

    QSignalSpy wholeChanged(whole, QOverload<int>::of(&QSpinBox::valueChanged));
    const auto up = spinStep(*whole, QStyle::SC_SpinBoxUp);
    const auto down = spinStep(*whole, QStyle::SC_SpinBoxDown);
    QVERIFY(up.isValid() && down.isValid() && !up.intersects(down));
    QTest::mouseClick(whole, Qt::LeftButton, Qt::NoModifier, up.center());
    QCOMPARE(whole->value(), 8);
    QTest::mouseClick(whole, Qt::LeftButton, Qt::NoModifier, up.center());
    QCOMPARE(wholeChanged.count(), 1);
    QTest::keyClick(whole, Qt::Key_Down);
    QCOMPARE(whole->value(), 7);
    whole->setLayoutDirection(Qt::RightToLeft);
    QVERIFY(spinStep(*whole, QStyle::SC_SpinBoxUp).center().x() <
            spinStep(*whole, QStyle::SC_SpinBoxDown).center().x());

    QSignalSpy decimalChanged(decimal, QOverload<double>::of(&QDoubleSpinBox::valueChanged));
    QTest::keyClick(decimal, Qt::Key_Up);
    QCOMPARE(decimal->value(), 1.5);
    QCOMPARE(decimalChanged.count(), 1);
}

void FluentTests::indicators()
{
    FluentProgressBar bar;
    bar.setRange(10, 90);
    bar.setValue(50);
    QCOMPARE(bar.value(), 50);
    bar.setIndeterminate(true);
    QVERIFY(bar.isIndeterminate());
    bar.setIndeterminate(false);
    QCOMPARE(bar.minimum(), 10);
    QCOMPARE(bar.maximum(), 90);

    FluentProgressRing ring;
    ring.setValue(65);
    QCOMPARE(ring.value(), 65);
    FluentSpinner spinner;
    QVERIFY(spinner.isIndeterminate());

    FluentBadge badge("Ready");
    QSignalSpy badgeStatus(&badge, &FluentBadge::statusChanged);
    badge.setStatus(FluentStatus::Success);
    QCOMPARE(badge.accessibleName(), QString("Ready"));
    QCOMPARE(badgeStatus.count(), 1);

    FluentTag tag("Cedar");
    QSignalSpy dismissed(&tag, &FluentTag::dismissed);
    tag.setDismissable(true);
    tag.resize(tag.sizeHint());
    tag.show();
    auto* remove = action(tag, "Remove Cedar");
    QVERIFY(remove && remove->isVisible());
    QTest::keyClick(remove, Qt::Key_Space);
    QCOMPARE(dismissed.count(), 1);

    FluentAvatar avatar;
    avatar.setInitials("AK");
    QPixmap image(16, 24);
    image.fill(Qt::magenta);
    avatar.setImage(image);
    avatar.resize(avatar.sizeHint());
    QCOMPARE(pixel(avatar.grab().toImage(), 10, 10), QColor(Qt::magenta));

    FluentDivider divider;
    divider.setText("Details");
    const auto horizontal = divider.sizeHint();
    divider.setOrientation(Qt::Vertical);
    QCOMPARE(divider.sizeHint(), horizontal.transposed());

    FluentLabel label("Lumen");
    label.setTextStyle(FluentTextStyle::Title1);
    QCOMPARE(label.font().pixelSize(), 32);
    QVERIFY(label.sizeHint().height() >= 40);
}

void FluentTests::popupAndTooltip()
{
    FluentButton anchor("Route");
    anchor.resize(anchor.sizeHint());
    anchor.show();
    anchor.setFocus();
    QApplication::processEvents();
    FluentToolTip tip(&anchor, "Shows a route summary", false);
    tip.showNow();
    QVERIFY(tip.isVisible());
    QVERIFY(anchor.hasFocus());
    auto* surface = anchor.findChild<FluentPopupSurface*>();
    QVERIFY(surface);
    const auto light = surface->grab().toImage();
    QVERIFY(nonBlank(light));
    FluentTheme::instance().setMode(FluentTheme::Mode::Dark);
    const auto dark = surface->grab().toImage();
    QVERIFY(nonBlank(dark));
    QCOMPARE(dark.size(), light.size());
    QVERIFY(dark != light);
    QTest::keyClick(&anchor, Qt::Key_Escape);
    QVERIFY(!tip.isVisible());

    FluentPopupSurface popup(&anchor, true);
    popup.resize(100, 90);
    popup.openAt(anchor.mapToGlobal(QPoint(150, 150)));
    QVERIFY(popup.isVisible());
    QSignalSpy closed(&popup, &FluentPopupSurface::dismissed);
    QTest::mouseClick(&anchor, Qt::LeftButton);
    QVERIFY(!popup.isVisible());
    QCOMPARE(closed.count(), 1);
}

void FluentTests::themedGrabs_data()
{
    QTest::addColumn<int>("index");
    const char* names[] = {
        "Button", "ToggleButton", "SplitButton", "Hyperlink", "CheckBox", "RadioButton", "Switch",
        "Slider", "TextInput", "PasswordBox", "SearchBox", "TextArea", "SpinBox", "DoubleSpinBox",
        "ProgressBar", "ProgressRing", "Spinner", "Badge", "Tag", "Avatar", "Divider", "Label"
    };
    const int count = static_cast<int>(sizeof(names) / sizeof(names[0]));
    for (int i = 0; i < count; ++i)
        QTest::newRow(names[i]) << i;
}

void FluentTests::themedGrabs()
{
    QFETCH(int, index);
    QWidget parent;
    parent.setAutoFillBackground(true);
    auto* layout = new QVBoxLayout(&parent);
    using Factory = QWidget* (*)(QWidget*);
    const Factory factories[] = {
        [](QWidget* p) -> QWidget* {
            auto* button = new FluentButton("Run", p);
            button->setAppearance(FluentButton::Appearance::Primary);
            return button;
        },
        [](QWidget* p) -> QWidget* { return sample<FluentToggleButton>("Pin", p); },
        [](QWidget* p) -> QWidget* { return sample<FluentSplitButton>("New", p); },
        [](QWidget* p) -> QWidget* { return sample<FluentHyperlink>("Open", p); },
        [](QWidget* p) -> QWidget* { return sample<FluentCheckBox>("Select", p); },
        [](QWidget* p) -> QWidget* { return sample<FluentRadioButton>("Option", p); },
        [](QWidget* p) -> QWidget* { return sample<FluentSwitch>("Setting", p); },
        &bare<FluentSlider>,
        [](QWidget* p) -> QWidget* { return sample<FluentTextInput>("Lumen", p); },
        [](QWidget* p) -> QWidget* { return sample<FluentPasswordBox>("Cedar", p); },
        [](QWidget* p) -> QWidget* { return sample<FluentSearchBox>("Trail", p); },
        [](QWidget* p) -> QWidget* { return new FluentTextArea("Field notes", p); },
        &bare<FluentSpinBox>, &bare<FluentDoubleSpinBox>,
        [](QWidget* p) -> QWidget* {
            auto* progress = new FluentProgressBar(p);
            progress->setValue(30);
            return progress;
        },
        [](QWidget* p) -> QWidget* {
            auto* ring = new FluentProgressRing(p);
            ring->setValue(45);
            return ring;
        },
        &bare<FluentSpinner>,
        [](QWidget* p) -> QWidget* { return sample<FluentBadge>("Ready", p); },
        [](QWidget* p) -> QWidget* { return sample<FluentTag>("Evening", p); },
        &bare<FluentAvatar>,
        [](QWidget* p) -> QWidget* { return sample<FluentDivider>("Details", p); },
        [](QWidget* p) -> QWidget* { return sample<FluentLabel>("Sample", p); }
    };
    auto* widget = factories[index](&parent);
    layout->addWidget(widget);
    parent.resize(350, 155);
    parent.show();
    QList<QImage> grabs;
    const QSize hint = widget->sizeHint();
    for (auto mode : {FluentTheme::Mode::Light, FluentTheme::Mode::Dark}) {
        FluentTheme::instance().setMode(mode);
        parent.setPalette(tokens().widgetPalette());
        QApplication::processEvents();
        const auto rendered = widget->grab().toImage();
        QVERIFY(nonBlank(rendered));
        QCOMPARE(widget->sizeHint(), hint);
        grabs.append(rendered);
    }
    QCOMPARE(grabs[0].size(), grabs[1].size());
    QVERIFY(grabs[0] != grabs[1]);
}

int main(int argc, char** argv)
{
    vizkit::examples::useOffscreenPlatform();
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QApplication app(argc, argv);
    FluentTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "FluentTests.moc"
