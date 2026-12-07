#include "GalleryPages.h"
#include <vizkit/fluent/Fluent.h>

#include <QButtonGroup>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLinearGradient>
#include <QMenu>
#include <QVBoxLayout>

namespace gallery {
namespace {

using namespace vizkit::fluent;
using Id = FluentIcons::Id;
using C = FluentColor;
using Text = FluentTextStyle;
using Size = FluentSize;
using A = FluentButton::Appearance;
using Field = FluentFieldAppearance;
using Status = FluentStatus;
using Tone = FluentLabel::Tone;

const Size sizes[] = {Size::Small, Size::Medium, Size::Large};
const char* sizeNames[] = {"Small", "Medium", "Large"};

FluentLabel* copy(const QString& value, Text style = Text::Body1, Tone tone = Tone::Default)
{
    auto* label = new FluentLabel(value);
    label->setTextStyle(style);
    label->setTone(tone);
    label->setWordWrap(true);
    return label;
}

class SamplePanel final : public QWidget
{
public:
    SamplePanel() { new FluentControl(this); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& tokens = FluentTheme::instance().tokens();
        QPainter p(this);
        FluentStyleHelper::roundedRect(p, rect(), FluentTokens::radius(FluentRadius::XLarge),
                                       tokens.color(C::NeutralBackground1), tokens.color(C::NeutralStroke2));
    }
};

QVBoxLayout* panel(QVBoxLayout* page, const QString& heading, const QString& caption = QString())
{
    auto* widget = new SamplePanel;
    auto* body = new QVBoxLayout(widget);
    body->setContentsMargins(20, 16, 20, 20);
    body->setSpacing(12);
    body->addWidget(copy(heading, Text::Body1Strong));
    if (!caption.isEmpty())
        body->addWidget(copy(caption, Text::Caption1, Tone::Secondary));
    page->addWidget(widget);
    return body;
}

QHBoxLayout* row(QVBoxLayout* body)
{
    auto* line = new QHBoxLayout;
    line->setSpacing(8);
    body->addLayout(line);
    line->addStretch();
    return line;
}

void add(QHBoxLayout* line, QWidget* widget)
{
    line->insertWidget(line->count() - 1, widget, 0, Qt::AlignVCenter);
}

void icon(FluentButton* button, Id id)
{
    button->setIconName(FluentIcons::name(id));
}

void buttons(QVBoxLayout* page)
{
    auto* body = panel(page, "Appearances", "Use primary for the main action and danger for an irreversible action.");
    const A variants[] = {A::Secondary, A::Primary, A::Outline, A::Subtle, A::Transparent, A::Danger};
    const char* names[] = {"Secondary", "Primary", "Outline", "Subtle", "Transparent", "Danger"};
    auto* styles = row(body);
    for (int i = 0; i < 6; ++i) {
        auto* button = new FluentButton(QString::fromLatin1(names[i]));
        button->setAppearance(variants[i]);
        add(styles, button);
    }
    auto* examples = panel(page, "Size, shape and state", "Use Tab to see keyboard focus.");
    auto* scale = row(examples);
    for (int i = 0; i < 3; ++i) {
        auto* button = new FluentButton(QString::fromLatin1(sizeNames[i]));
        button->setControlSize(sizes[i]);
        icon(button, Id::Add);
        add(scale, button);
    }
    auto* states = row(examples);
    auto* circle = new FluentButton;
    circle->setShape(FluentButton::Shape::Circular);
    circle->setAppearance(A::Primary);
    circle->setAccessibleName("Add sample");
    icon(circle, Id::Add);
    add(states, circle);
    auto* square = new FluentButton;
    square->setShape(FluentButton::Shape::Square);
    square->setAccessibleName("Find sample");
    icon(square, Id::Search);
    add(states, square);
    auto* loading = new FluentButton("Loading");
    loading->setAppearance(A::Primary);
    loading->setLoading(true);
    add(states, loading);
    auto* disabled = new FluentButton("Disabled");
    disabled->setEnabled(false);
    add(states, disabled);
}

void toggles(QVBoxLayout* page)
{
    auto* body = panel(page, "Persistent state", "Activate again to deselect a toggle.");
    auto* scale = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* toggle = new FluentToggleButton(QString::fromLatin1(sizeNames[i]));
        toggle->setControlSize(sizes[i]);
        toggle->setChecked(i != 0);
        toggle->setAppearance(i == 2 ? A::Primary : A::Outline);
        icon(toggle, Id::Star);
        add(scale, toggle);
    }
    auto* disabled = new FluentToggleButton("Pinned");
    disabled->setChecked(true);
    disabled->setEnabled(false);
    add(row(body), disabled);
}

void splitButtons(QVBoxLayout* page)
{
    auto* body = panel(page, "Primary action and menu", "Activate the arrow or press Alt+Down to open the menu.");
    auto* options = row(body);
    auto* result = copy("Choose an action to see it here.", Text::Caption1, Tone::Secondary);
    for (int i = 0; i < 3; ++i) {
        auto* split = new FluentSplitButton(QString::fromLatin1(sizeNames[i]));
        split->setIconName(FluentIcons::name(Id::Add));
        split->setControlSize(sizes[i]);
        split->setAppearance(i == 1 ? A::Primary : A::Secondary);
        auto* menu = new FluentMenu(split);
        for (const auto* name : {"New note", "New folder"}) {
            auto* action = menu->addAction(QString::fromLatin1(name));
            QObject::connect(action, &QAction::triggered, result, [result, action] { result->setText(action->text()); });
        }
        split->setMenu(menu);
        QObject::connect(split, &FluentSplitButton::clicked, result, [result] { result->setText("New draft"); });
        add(options, split);
    }
    auto* disabled = new FluentSplitButton("Disabled");
    disabled->setEnabled(false);
    add(row(body), disabled);
    body->addWidget(result);
}

void links(QVBoxLayout* page)
{
    auto* body = panel(page, "Inline and standalone", "The host routes the activated destination.");
    auto* line = row(body);
    auto* message = copy("No destination selected.", Text::Caption1, Tone::Secondary);
    for (int i = 0; i < 3; ++i) {
        auto* link = new FluentHyperlink(i == 1 ? "Field notes" : i == 2 ? "Route map" : "About Lumen");
        link->setControlSize(sizes[i]);
        link->setAppearance(i == 0 ? FluentHyperlink::Appearance::Inline : FluentHyperlink::Appearance::Standalone);
        link->setUrl(QUrl(QStringLiteral("gallery:/sample/%1").arg(i + 1)));
        QObject::connect(link, &FluentHyperlink::activated, message, [message](const QUrl& url) {
            message->setText(QStringLiteral("Selected destination %1").arg(url.path()));
        });
        add(line, link);
    }
    auto* disabled = new FluentHyperlink("Unavailable");
    disabled->setEnabled(false);
    add(line, disabled);
    body->addWidget(message);
}

void checkBoxes(QVBoxLayout* page)
{
    auto* body = panel(page, "Unchecked, mixed and checked", "Use a mixed state to summarize a group of selections.");
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* check = new FluentCheckBox(QString::fromLatin1(sizeNames[i]));
        check->setControlSize(sizes[i]);
        check->setTristate(i == 1);
        check->setCheckState(static_cast<Qt::CheckState>(i));
        add(line, check);
    }
    auto* disabled = new FluentCheckBox("Disabled");
    disabled->setChecked(true);
    disabled->setEnabled(false);
    add(row(body), disabled);
}

void radioButtons(QVBoxLayout* page)
{
    auto* body = panel(page, "Mutually exclusive choices", "Use the arrow keys to move through the group.");
    auto* group = new QButtonGroup(body->parentWidget());
    auto* line = row(body);
    const char* options[] = {"Cedar studio", "Hazel studio", "Willow studio", "Unavailable"};
    for (int i = 0; i < 4; ++i) {
        auto* choice = new FluentRadioButton(QString::fromLatin1(options[i]));
        choice->setControlSize(sizes[i % 3]);
        choice->setChecked(i == 0);
        choice->setEnabled(i != 3);
        group->addButton(choice);
        add(line, choice);
    }
}

void switches(QVBoxLayout* page)
{
    auto* body = panel(page, "Immediate settings", "Toggle with Space or click the label.");
    auto* line = row(body);
    const char* names[] = {"Ambient light", "Auto save", "Quiet hours", "Managed"};
    for (int i = 0; i < 4; ++i) {
        auto* toggle = new FluentSwitch(QString::fromLatin1(names[i]));
        toggle->setControlSize(sizes[i % 3]);
        toggle->setChecked(i % 2 != 0);
        toggle->setEnabled(i != 3);
        add(line, toggle);
    }
}

void sliders(QVBoxLayout* page)
{
    auto* body = panel(page, "Orientation and ticks", "Drag the thumb to see the value. Arrow keys move by one step.");
    auto* line = row(body);
    for (int i = 0; i < 4; ++i) {
        auto* slider = new FluentSlider(i == 2 ? Qt::Vertical : Qt::Horizontal);
        slider->setAccessibleName(QString::fromLatin1(sizeNames[i % 3]) + " slider");
        slider->setControlSize(sizes[i % 3]);
        slider->setRange(0, 100);
        slider->setValue(25 + i * 20);
        slider->setTickPosition(i == 0 ? QSlider::NoTicks : QSlider::TicksBothSides);
        slider->setTickInterval(20);
        slider->setEnabled(i != 3);
        if (i == 2)
            slider->setMinimumHeight(slider->sizeHint().height());
        add(line, slider);
    }
}

void textInputs(QVBoxLayout* page)
{
    auto* body = panel(page, "Outline, underline and filled", "Focus a field to see the brand-colored bottom line.");
    auto* line = row(body);
    const char* hints[] = {"Project name", "Location", "Nickname"};
    const Field styles[] = {Field::Outline, Field::Underline, Field::Filled};
    for (int i = 0; i < 3; ++i) {
        auto* input = new FluentTextInput;
        input->setPlaceholderText(QString::fromLatin1(hints[i]));
        input->setAccessibleName(QString::fromLatin1(hints[i]));
        input->setControlSize(sizes[i]);
        input->setAppearance(styles[i]);
        input->setClearButtonEnabled(i != 0);
        add(line, input);
    }
    auto* states = panel(page, "Adornments and validation");
    auto* options = row(states);
    auto* units = new FluentTextInput("18");
    units->setContentBefore(copy("~", Text::Body1, Tone::Secondary));
    units->setContentAfter(copy("km", Text::Caption1, Tone::Secondary));
    units->setAccessibleName("Route distance in kilometers");
    units->setValidation(FluentValidation::Success);
    add(options, units);
    auto* error = new FluentTextInput("Unlisted route");
    error->setAccessibleName("Route");
    error->setAccessibleDescription("Choose an existing route");
    error->setValidation(FluentValidation::Error);
    add(options, error);
    auto* disabled = new FluentTextInput("Disabled");
    disabled->setAccessibleName("Disabled example");
    disabled->setEnabled(false);
    add(options, disabled);
}

void passwordBoxes(QVBoxLayout* page)
{
    auto* body = panel(page, "Reveal and conceal", "Use the eye button or Tab to it and press Space.");
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* input = new FluentPasswordBox;
        input->setAccessibleName(QString::fromLatin1(sizeNames[i]) + " sample password");
        input->setControlSize(sizes[i]);
        input->setText("sample-pebble");
        input->setRevealed(i == 1);
        input->setEnabled(i != 2);
        add(line, input);
    }
}

void searchBoxes(QVBoxLayout* page)
{
    auto* body = panel(page, "Submit text", "Press Enter or click the search icon. The clear action restores the placeholder.");
    auto* line = row(body);
    auto* result = copy("No search submitted.", Text::Caption1, Tone::Secondary);
    for (int i = 0; i < 3; ++i) {
        auto* search = new FluentSearchBox;
        search->setControlSize(sizes[i]);
        search->setAccessibleName(QString::fromLatin1(sizeNames[i]) + " sample search");
        search->setEnabled(i != 2);
        if (i == 1)
            search->setText("Lumen garden");
        QObject::connect(search, &FluentSearchBox::searchRequested, result, [result](const QString& query) {
            result->setText(query.isEmpty() ? QStringLiteral("Empty search") : QStringLiteral("Search for %1").arg(query));
        });
        add(line, search);
    }
    body->addWidget(result);
}

void textAreas(QVBoxLayout* page)
{
    auto* body = panel(page, "Multiline editing", "Tab moves to the next field. Enter inserts a new line.");
    const char* hints[] = {"Field notes", "Write a longer description", "Disabled"};
    const Field styles[] = {Field::Outline, Field::Underline, Field::Filled};
    for (int i = 0; i < 3; ++i) {
        auto* area = new FluentTextArea;
        area->setControlSize(sizes[i]);
        area->setAppearance(styles[i]);
        area->setPlaceholderText(QString::fromLatin1(hints[i]));
        area->setAccessibleName(QString::fromLatin1(hints[i]));
        area->setEnabled(i != 2);
        if (i == 0)
            area->setPlainText("The Lumen garden opens at dusk.\nBring a sketchbook and a small lantern.");
        if (i == 1)
            area->setValidation(FluentValidation::Warning);
        body->addWidget(area);
    }
}

template<typename Spin, typename Value>
void spinBoxes(QVBoxLayout* page, Value step)
{
    auto* body = panel(page, "Range and precise entry", "Edit a value directly or use the arrow keys and step buttons.");
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* spin = new Spin;
        spin->setRange(0, 30);
        spin->setValue(i == 0 ? 0 : i == 2 ? 30 : 12);
        spin->setSingleStep(step);
        spin->setSuffix(" km");
        spin->setControlSize(sizes[i]);
        spin->setAccessibleName(QString::fromLatin1(sizeNames[i]) + " route length");
        spin->setButtonSymbols(i == 1 ? QAbstractSpinBox::PlusMinus : QAbstractSpinBox::UpDownArrows);
        spin->setEnabled(i != 2);
        add(line, spin);
    }
}

void progressBars(QVBoxLayout* page)
{
    auto* body = panel(page, "Determinate and indeterminate", "A determinate bar reports measurable progress.");
    const Status states[] = {Status::Brand, Status::Success, Status::Warning};
    for (int i = 0; i < 3; ++i) {
        auto* progress = new FluentProgressBar;
        progress->setControlSize(sizes[i]);
        progress->setStatus(states[i]);
        progress->setValue(25 + 22 * i);
        progress->setTextVisible(true);
        progress->setAccessibleName("Sample progress");
        body->addWidget(progress);
    }
    auto* busy = new FluentProgressBar;
    busy->setAccessibleName("Calculating route");
    busy->setIndeterminate(true);
    body->addWidget(busy);
}

void rings(QVBoxLayout* page)
{
    auto* body = panel(page, "Compact progress", "The ring can show a fraction complete or indicate ongoing work.");
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* ring = new FluentProgressRing;
        ring->setControlSize(sizes[i]);
        ring->setValue(24 + i * 25);
        ring->setAccessibleName("Route preparation");
        ring->setTextVisible(i == 2);
        ring->setStatus(i == 1 ? Status::Success : Status::Brand);
        add(line, ring);
    }
}

void spinners(QVBoxLayout* page)
{
    auto* body = panel(page, "Busy indicators", "Enable reduced motion to keep the indicator visible in a static pose.");
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* spinner = new FluentSpinner;
        spinner->setControlSize(sizes[i]);
        spinner->setAccessibleName("Preparing fictional sample");
        spinner->setEnabled(i != 2);
        add(line, spinner);
    }
    auto* reduce = new FluentSwitch("Reduce motion");
    auto& theme = FluentTheme::instance();
    reduce->setChecked(theme.reduceMotion());
    QObject::connect(reduce, &FluentSwitch::toggled, &theme, &FluentTheme::setReduceMotion);
    QObject::connect(&theme, &FluentTheme::reduceMotionChanged, reduce, &FluentSwitch::setChecked);
    add(row(body), reduce);
}

void badges(QVBoxLayout* page)
{
    auto* body = panel(page, "Status, outline and emphasis");
    const Status states[] = {Status::Neutral, Status::Brand, Status::Success, Status::Warning, Status::Danger, Status::Severe};
    const char* names[] = {"Draft", "Queued", "Ready", "Delayed", "Failed", "Review"};
    const Id icons[] = {Id::File, Id::Clock, Id::Success, Id::Warning, Id::Error, Id::Info};
    auto* line = row(body);
    for (int i = 0; i < 6; ++i) {
        auto* badge = new FluentBadge(QString::fromLatin1(names[i]));
        badge->setControlSize(sizes[i % 3]);
        badge->setStatus(states[i]);
        badge->setIconName(FluentIcons::name(icons[i]));
        badge->setShape(i % 2 ? FluentBadge::Shape::Pill : FluentBadge::Shape::Rounded);
        badge->setAppearance(i == 1 ? FluentBadge::Appearance::Filled : i == 3 ? FluentBadge::Appearance::Outline :
                             i == 5 ? FluentBadge::Appearance::Seamless : FluentBadge::Appearance::Tint);
        add(line, badge);
    }
}

void tags(QVBoxLayout* page)
{
    auto* body = panel(page, "Applied filters", "Tab to a close button or use the pointer to remove a tag.");
    auto* line = row(body);
    auto* result = copy("Remove a tag to see the change.", Text::Caption1, Tone::Secondary);
    const char* names[] = {"Cedar", "North trail", "Evening"};
    const FluentTag::Appearance styles[] = {FluentTag::Appearance::Filled, FluentTag::Appearance::Outline, FluentTag::Appearance::Brand};
    for (int i = 0; i < 3; ++i) {
        auto* tag = new FluentTag(QString::fromLatin1(names[i]));
        tag->setAppearance(styles[i]);
        tag->setControlSize(sizes[i]);
        tag->setDismissable(i != 0);
        tag->setIconName(FluentIcons::name(i == 2 ? Id::Moon : Id::Star));
        QObject::connect(tag, &FluentTag::dismissed, result, [result, tag] {
            result->setText(QStringLiteral("Removed %1").arg(tag->text()));
            tag->hide();
        });
        add(line, tag);
    }
    auto* reset = new FluentButton("Restore tags");
    reset->setAppearance(A::Subtle);
    QObject::connect(reset, &FluentButton::clicked, body->parentWidget(), [line, result] {
        for (int i = 0; i < line->count() - 1; ++i)
            line->itemAt(i)->widget()->show();
        result->setText("Tags restored.");
    });
    add(row(body), reset);
    body->addWidget(result);
}

void avatars(QVBoxLayout* page)
{
    auto* body = panel(page, "Initials, icon and image", "A presence marker adds context to a fictional profile.");
    auto* line = row(body);
    for (int i = 0; i < 3; ++i) {
        auto* avatar = new FluentAvatar;
        avatar->setControlSize(sizes[i]);
        if (i == 0)
            avatar->setInitials("AL");
        avatar->setShape(i == 1 ? FluentAvatar::Shape::Square : FluentAvatar::Shape::Circular);
        avatar->setPresence(i == 0 ? FluentAvatar::Presence::Available : i == 1 ? FluentAvatar::Presence::Away :
                            FluentAvatar::Presence::Busy);
        avatar->setAccessibleName(i == 0 ? "Ari Linden, available" : i == 1 ? "Guest, away" : "Rowan Vale, busy");
        if (i == 2) {
            QPixmap image(80, 80);
            QPainter p(&image);
            QLinearGradient gradient(0, 0, 80, 80);
            gradient.setColorAt(0, QColor("#e29671"));
            gradient.setColorAt(1, QColor("#644e87"));
            p.fillRect(image.rect(), gradient);
            FluentIcons::paint(p, QRectF(15, 15, 50, 50), Id::User, Qt::white);
            p.end();
            avatar->setImage(image);
        }
        add(line, avatar);
    }
}

void dividers(QVBoxLayout* page)
{
    auto* body = panel(page, "Group content");
    body->addWidget(copy("Morning route"));
    body->addWidget(new FluentDivider);
    auto* labeled = new FluentDivider;
    labeled->setText("Scheduled activities");
    body->addWidget(labeled);
    auto* columns = row(body);
    add(columns, copy("Departure"));
    auto* vertical = new FluentDivider;
    vertical->setOrientation(Qt::Vertical);
    vertical->setMinimumHeight(36);
    add(columns, vertical);
    add(columns, copy("Arrival"));
}

void labels(QVBoxLayout* page)
{
    auto* body = panel(page, "Tone and typography", "Use Alt+L to focus the Location field.");
    const char* names[] = {"Default", "Secondary", "Muted", "Brand"};
    for (int i = 0; i < 4; ++i)
        body->addWidget(copy(QString::fromLatin1(names[i]), Text::Body1, static_cast<Tone>(i)));
    auto* input = new FluentTextInput;
    input->setAccessibleName("Location");
    auto* buddy = copy("&Location", Text::Body1Strong);
    buddy->setBuddy(input);
    body->addWidget(buddy);
    add(row(body), input);
}

void toolTips(QVBoxLayout* page)
{
    auto* body = panel(page, "Hover or focus", "Point to a button or reach it with Tab. Escape dismisses the tooltip.");
    auto* line = row(body);
    auto* button = new FluentButton("Route details");
    icon(button, Id::Info);
    auto* tip = new FluentToolTip(button, "A fictional route through Lumen garden");
    QObject::connect(button, &QPushButton::clicked, tip, &FluentToolTip::showNow);
    button->setObjectName(QStringLiteral("gallery-surface-trigger"));
    button->findChild<FluentPopupSurface*>()->setObjectName(QStringLiteral("gallery-surface-capture"));
    add(line, button);
    auto* favorite = new FluentButton;
    favorite->setAccessibleName("Favorite");
    favorite->setAppearance(A::Outline);
    icon(favorite, Id::Star);
    new FluentToolTip(favorite, "Pin this route to your favorites");
    add(line, favorite);
}

class Swatch final : public QWidget
{
public:
    Swatch(const QString& name, std::function<QColor(const FluentTokens&)> value)
        : name_(name), value_(std::move(value))
    {
        new FluentControl(this);
        setAccessibleName(name);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override { return QSize(136, 58); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& tokens = FluentTheme::instance().tokens();
        const QColor sample = value_(tokens);
        QPainter p(this);
        p.setPen(tokens.color(C::NeutralForeground1));
        p.setFont(FluentTokens::font(Text::Caption1));
        p.drawText(QRect(0, 0, width(), 19), Qt::AlignLeft | Qt::AlignVCenter,
                   FluentStyleHelper::elide(p.fontMetrics(), name_, width()));
        const QRectF well(0, 20, width(), 28);
        const int radius = FluentTokens::radius(FluentRadius::Medium);
        const auto fill = FluentStyleHelper::stateLayer(tokens.color(C::NeutralBackground1), sample);
        FluentStyleHelper::roundedRect(p, well, radius, fill, tokens.color(C::NeutralStroke2));
        p.setPen(FluentTokens::contrastingForeground(fill));
        p.drawText(well, Qt::AlignCenter, sample.name(sample.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb).toUpper());
    }

private:
    QString name_;
    std::function<QColor(const FluentTokens&)> value_;
};

void colors(QVBoxLayout* page)
{
    auto* ramps = panel(page, "Neutral and brand ramps");
    auto* steps = new QGridLayout;
    ramps->addLayout(steps);
    for (int i = 0; i <= 10; ++i) {
        const int level = i * 10;
        steps->addWidget(new Swatch(QStringLiteral("Neutral %1").arg(level),
                         [level](const FluentTokens& tokens) { return tokens.neutral(level); }), i / 6, i % 6);
    }
    for (int i = 0; i < 16; ++i) {
        const int step = (i + 1) * 10;
        steps->addWidget(new Swatch(QStringLiteral("Brand %1").arg(step),
                         [step](const FluentTokens& tokens) { return tokens.brand(step); }), i / 6 + 2, i % 6);
    }
    auto* aliases = new QGridLayout;
    aliases->setHorizontalSpacing(14);
    panel(page, "Semantic aliases")->addLayout(aliases);
    for (int i = 0; i < static_cast<int>(C::Count); ++i) {
        const auto token = static_cast<C>(i);
        auto* swatch = new Swatch(QString::fromLatin1(FluentTokens::colorName(token)),
                                  [token](const FluentTokens& tokens) { return tokens.color(token); });
        aliases->addWidget(swatch, i / 4, i % 4);
    }
}

void typography(QVBoxLayout* page)
{
    auto* body = panel(page, "Type ramp", "Segoe UI Variable, Segoe UI, or the host system font.");
    auto* grid = new QGridLayout;
    grid->setColumnStretch(1, 1);
    body->addLayout(grid);
    const char* names[] = {"Caption 2", "Caption 1", "Body 1", "Body 1 strong", "Body 2",
                           "Subtitle 2", "Subtitle 1", "Title 3", "Title 2", "Title 1"};
    for (int i = 0; i < 10; ++i) {
        const auto style = static_cast<Text>(i);
        const auto metrics = FluentTokens::typography(style);
        const auto details = QStringLiteral("%1  %2/%3").arg(QString::fromLatin1(names[i]))
                             .arg(metrics.pixels).arg(metrics.lineHeight);
        grid->addWidget(copy(details, Text::Caption1, Tone::Muted), i, 0);
        grid->addWidget(copy("A quiet walk through Lumen garden", style), i, 1);
    }
}

void icons(QVBoxLayout* page)
{
    auto* body = panel(page, "Painted icons");
    auto* grid = new QGridLayout;
    body->addLayout(grid);
    const auto names = FluentIcons::names();
    for (int i = 0; i < names.size(); ++i) {
        auto* tile = new FluentBadge(names.at(i));
        tile->setIconName(names.at(i));
        tile->setAppearance(FluentBadge::Appearance::Outline);
        tile->setShape(FluentBadge::Shape::Rounded);
        tile->setControlSize(Size::Small);
        grid->addWidget(tile, i / 4, i % 4);
    }
}

} // namespace

QVBoxLayout* samplePanel(QVBoxLayout* page, const QString& heading, const QString& caption)
{
    return panel(page, heading, caption);
}

const QVector<Category>& categories()
{
    static const QVector<Category> result = {
        {"Basic Input", Id::Add}, {"Selection", Id::Check}, {"Text", Id::Text},
        {"Collections", Id::Grid}, {"Charts", Id::Chart}, {"Navigation", Id::ArrowRight}, {"Menus & Toolbars", Id::More},
        {"Dialogs & Flyouts", Id::Folder}, {"Status & Info", Id::Info}, {"Layout", Id::File},
        {"Foundation", Id::Palette}
    };
    return result;
}

const QVector<GalleryPage>& pages()
{
    static const QVector<GalleryPage> registry = QVector<GalleryPage>{
        {"button", "Basic Input", "Button", "Trigger a single action.", Id::Add, buttons},
        {"toggle-button", "Basic Input", "ToggleButton", "Keep an action in a selected state.", Id::Star, toggles},
        {"split-button", "Basic Input", "SplitButton", "Pair an action with a short menu.", Id::ChevronDown, splitButtons},
        {"slider", "Basic Input", "Slider", "Adjust a value across a range.", Id::Remove, sliders},
        {"spinbox", "Basic Input", "SpinBox", "Step through whole numbers.", Id::ChevronUp,
            [](QVBoxLayout* page) { spinBoxes<FluentSpinBox>(page, 1); }},
        {"numberbox", "Basic Input", "DoubleSpinBox / NumberBox", "Step through decimal values.", Id::ChevronUp,
            [](QVBoxLayout* page) { spinBoxes<FluentDoubleSpinBox>(page, 0.25); }},
        {"checkbox", "Selection", "CheckBox", "Select or combine options.", Id::Check, checkBoxes},
        {"radio-button", "Selection", "RadioButton", "Choose one option in a group.", Id::Success, radioButtons},
        {"switch", "Selection", "Switch", "Turn a setting on or off.", Id::Settings, switches},
        {"tag", "Selection", "Tag / Token", "Represent a removable choice.", Id::Close, tags},
        {"combo-box", "Selection", "ComboBox / Dropdown", "Choose from grouped options with supporting details.", Id::ChevronDown, comboBoxes},
        {"auto-complete", "Selection", "AutoComplete", "Filter choices as you type and collect removable tags.", Id::Search, autoCompletes, "ComboboxEdit"},
        {"text-input", "Text", "TextInput", "Enter one line of text.", Id::Text, textInputs},
        {"password-box", "Text", "PasswordBox", "Hide and reveal a password.", Id::EyeOff, passwordBoxes},
        {"search-box", "Text", "SearchBox", "Enter and submit a search.", Id::Search, searchBoxes},
        {"text-area", "Text", "TextArea", "Edit several lines of text.", Id::File, textAreas},
        {"label", "Text", "Label", "Apply the typography ramp to text.", Id::Text, labels},
        {"tree-view", "Collections", "TreeView", "Browse nested folders and load branches on demand.", Id::Folder, treeViews},
        {"data-grid", "Collections", "DataGrid", "Sort, resize and select rows in a model-backed table.", Id::Grid, dataGrids, "DataTable"},
        {"list-view", "Collections", "ListView", "Select model items with avatars and supporting text.", Id::User, listViews},
        {"hyperlink", "Navigation", "Hyperlink", "Navigate to a destination.", Id::Link, links},
        {"pagination", "Navigation", "Pagination", "Move between pages of model data.", Id::ArrowRight, pagination, "PagingProxyModel"},
        {"tooltip", "Dialogs & Flyouts", "Tooltip", "Explain a control near its anchor.", Id::Info, toolTips},
        {"progress-bar", "Status & Info", "ProgressBar", "Show a task advancing.", Id::Remove, progressBars},
        {"progress-ring", "Status & Info", "ProgressRing", "Use a circular progress indicator.", Id::Clock, rings},
        {"spinner", "Status & Info", "Spinner", "Show work with an unknown duration.", Id::Settings, spinners},
        {"badge", "Status & Info", "Badge", "Display a short status.", Id::Success, badges},
        {"avatar", "Status & Info", "Avatar", "Represent a fictional profile.", Id::User, avatars},
        {"empty-state", "Status & Info", "EmptyState", "Explain an empty view and offer an action.", Id::Folder, emptyStates},
        {"skeleton", "Status & Info", "Skeleton", "Preview the shape of content while it loads.", Id::Grid, skeletons},
        {"divider", "Layout", "Divider", "Separate related content groups.", Id::Remove, dividers},
        {"colors", "Foundation", "Colors", "Inspect ramps and semantic aliases.", Id::Palette, colors},
        {"typography", "Foundation", "Typography", "View styles and line heights.", Id::Text, typography},
        {"icons", "Foundation", "Icons", "Browse the built-in icon set.", Id::Grid, icons}
    } + desktopPages() + chartPages();
    return registry;
}

} // namespace gallery
