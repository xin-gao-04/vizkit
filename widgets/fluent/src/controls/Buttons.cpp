#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentToggleButton.h>
#include <vizkit/fluent/FluentSplitButton.h>
#include <vizkit/fluent/FluentHyperlink.h>
#include <vizkit/fluent/FluentAnimation.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentMenu.h>

#include "ControlPainting.h"
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QtMath>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

struct ButtonColors
{
    QColor fill;
    QColor border;
    QColor text;
};

ButtonColors buttonColors(const FluentButton& button, bool hover)
{
    using A = FluentButton::Appearance;
    const auto appearance = button.appearance();
    const bool down = button.isDown();
    const bool checked = button.isChecked();
    const bool solid = appearance == A::Secondary || appearance == A::Primary || appearance == A::Danger;
    const bool outlined = appearance == A::Secondary || appearance == A::Outline;
    if (!button.isEnabled()) {
        return {solid ? color(C::NeutralBackgroundDisabled) : QColor(),
                outlined ? color(C::NeutralStrokeDisabled) : QColor(),
                color(C::NeutralForegroundDisabled)};
    }
    if (appearance == A::Primary) {
        const auto fill = down ? C::BrandBackgroundPressed : hover ? C::BrandBackgroundHover :
                          checked ? C::BrandBackgroundSelected : C::BrandBackground;
        return {color(fill), QColor(), color(C::NeutralForegroundOnBrand)};
    }
    if (appearance == A::Danger) {
        const auto fill = down ? C::DangerFillPressed : hover ? C::DangerFillHover :
                          checked ? C::DangerFillSelected : C::DangerFill;
        return {color(fill), QColor(), color(C::NeutralForegroundOnBrand)};
    }

    const auto layer = down ? C::SubtleBackgroundPressed : hover ? C::SubtleBackgroundHover :
                       checked ? C::SubtleBackgroundSelected : C::SubtleBackground;
    QColor fill = color(layer);
    if (appearance == A::Secondary)
        fill = Draw::stateLayer(color(C::NeutralBackground1), fill);
    if (appearance == A::Transparent && !checked)
        fill = QColor();
    const auto ink = checked || (appearance == A::Transparent && (hover || down))
                     ? C::BrandForeground1 : C::NeutralForeground1;
    const QColor stroke = outlined ? color(checked || button.isDefault() ? C::BrandStroke1 : C::NeutralStroke1)
                                  : QColor();
    return {fill, stroke, color(ink)};
}

bool activates(int key)
{
    return key == Qt::Key_Space || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Select;
}

} // namespace

FluentButton::FluentButton(QWidget* parent) : FluentButton(QString(), parent) {}

FluentButton::FluentButton(const QString& text, QWidget* parent)
    : QPushButton(text, parent), control_(new FluentControl(this)), motion_(new FluentAnimation(this))
{
    setAutoDefault(false);
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    setFont(controlFont(size_, true));
    connect(motion_, &FluentAnimation::valueChanged, this, [this] { update(); });
    connect(&FluentTheme::instance(), &FluentTheme::reduceMotionChanged, this, &FluentButton::updateMotion);
}

void FluentButton::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    setFont(controlFont(size_, true));
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

void FluentButton::setAppearance(Appearance appearance)
{
    if (appearance_ == appearance)
        return;
    appearance_ = appearance;
    update();
    emit appearanceChanged(appearance);
}

void FluentButton::setShape(Shape shape)
{
    if (shape_ == shape)
        return;
    shape_ = shape;
    update();
    emit shapeChanged(shape);
}

void FluentButton::setIconName(const QString& name)
{
    if (iconName_ == name)
        return;
    iconName_ = name;
    updateGeometry();
    update();
    emit iconNameChanged(name);
}

void FluentButton::setLoading(bool loading)
{
    if (loading_ == loading)
        return;
    loading_ = loading;
    if (loading_)
        setDown(false);
    updateMotion();
    updateGeometry();
    update();
    emit loadingChanged(loading);
}

QSize FluentButton::sizeHint() const
{
    const int height = T::controlHeight(size_);
    if (text().isEmpty())
        return QSize(height, height);
    const bool hasIcon = !iconName_.isEmpty() || !icon().isNull() || loading_;
    const int iconWidth = hasIcon ? T::iconSize(size_) + space(S::S) : 0;
    const int captionWidth = qCeil(QFontMetricsF(font()).horizontalAdvance(buttonCaption(text())));
    const int width = captionWidth + controlPadding(size_) * 2 + iconWidth;
    return QSize(qMax(height, width), height);
}

QSize FluentButton::minimumSizeHint() const
{
    return QSize(T::controlHeight(size_), T::controlHeight(size_));
}

void FluentButton::updateMotion()
{
    if (loading_ && isVisible() && isEnabled() && !FluentTheme::instance().reduceMotion())
        motion_->repeat(T::busyCycleDuration());
    else
        motion_->stop();
}

void FluentButton::showEvent(QShowEvent* event)
{
    QPushButton::showEvent(event);
    updateMotion();
}

void FluentButton::hideEvent(QHideEvent* event)
{
    motion_->stop();
    QPushButton::hideEvent(event);
}

bool FluentButton::hitButton(const QPoint& position) const
{
    return !loading_ && QPushButton::hitButton(position);
}

bool FluentButton::event(QEvent* event)
{
    if (loading_ && event->type() == QEvent::Shortcut)
        return true;
    if (event->type() == QEvent::EnabledChange)
        updateMotion();
    return QPushButton::event(event);
}

void FluentButton::keyPressEvent(QKeyEvent* event)
{
    if (loading_ && activates(event->key())) {
        event->accept();
        return;
    }
    QPushButton::keyPressEvent(event);
}

void FluentButton::keyReleaseEvent(QKeyEvent* event)
{
    if (loading_ && activates(event->key())) {
        event->accept();
        return;
    }
    QPushButton::keyReleaseEvent(event);
}

void FluentButton::paintEvent(QPaintEvent*)
{
    const auto colors = buttonColors(*this, control_->hovered() && !loading_);
    const auto box = QRectF(rect());
    const int radius = T::radius(shape_ == Shape::Square ? FluentRadius::None :
                                 shape_ == Shape::Circular ? FluentRadius::Circular : FluentRadius::Medium);
    QPainter p(this);
    p.setFont(font());
    if (segment_ == Segment::Whole) {
        Draw::roundedRect(p, box, radius, colors.fill, colors.border);
    } else {
        const bool extendRight = (segment_ == Segment::Leading) == (layoutDirection() == Qt::LeftToRight);
        const int extension = controlRadius();
        auto extended = box.adjusted(extendRight ? 0 : -extension, 0, extendRight ? extension : 0, 0);
        Draw::roundedRect(p, extended, radius, colors.fill, colors.border);
        if (segment_ == Segment::Trailing) {
            const int x = extendRight ? width() - 1 : 0;
            const QColor seam = colors.border.isValid() ? colors.border : color(C::SubtleBackgroundPressed);
            p.fillRect(x, space(S::Xs), T::stroke(FluentStroke::Thin), height() - 2 * space(S::Xs), seam);
        }
    }

    const bool hasIcon = loading_ || !iconName_.isEmpty() || !icon().isNull();
    const int padding = controlPadding(size_);
    const int edge = T::iconSize(size_);
    const int gap = hasIcon && !text().isEmpty() ? space(S::S) : 0;
    const int remaining = width() - 2 * padding - (hasIcon ? edge : 0) - gap;
    const QString caption = Draw::elide(fontMetrics(), buttonCaption(text()), remaining);
    const int captionWidth = fontMetrics().horizontalAdvance(caption);
    const int occupied = (hasIcon ? edge : 0) + gap + captionWidth;
    const int x = (width() - occupied) / 2;
    if (hasIcon) {
        const auto iconRect = logicalRect(this, QRect(x, (height() - edge) / 2, edge, edge));
        if (loading_) {
            busyArc(p, iconRect, colors.text, T::stroke(FluentStroke::Thick),
                    motion_->isRunning() ? motion_->value() : 0);
        } else if (!iconName_.isEmpty()) {
            FluentIcons::paint(p, iconRect, iconName_, colors.text);
        } else {
            icon().paint(&p, iconRect, Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled,
                         isChecked() ? QIcon::On : QIcon::Off);
        }
    }
    if (captionWidth) {
        p.setPen(colors.text);
        const auto label = logicalRect(this, QRect(x + (hasIcon ? edge + gap : 0), 0, captionWidth, height()));
        p.drawText(label, Qt::AlignCenter | Qt::TextSingleLine, caption);
    }
    if (control_->focusVisible())
        Draw::focusRing(p, box, radius, tokens());
}

FluentToggleButton::FluentToggleButton(QWidget* parent) : FluentToggleButton(QString(), parent) {}

FluentToggleButton::FluentToggleButton(const QString& text, QWidget* parent) : FluentButton(text, parent)
{
    setCheckable(true);
    setAppearance(Appearance::Outline);
}

FluentSplitButton::FluentSplitButton(QWidget* parent) : FluentSplitButton(QString(), parent) {}

FluentSplitButton::FluentSplitButton(const QString& text, QWidget* parent)
    : QWidget(parent), primary_(new FluentButton(text, this)), disclosure_(new FluentButton(this))
{
    primary_->segment_ = FluentButton::Segment::Leading;
    disclosure_->segment_ = FluentButton::Segment::Trailing;
    disclosure_->setIconName(FluentIcons::name(FluentIcons::Id::ChevronDown));
    disclosure_->setAccessibleName(tr("More options"));
    disclosure_->setEnabled(false);
    setFocusProxy(primary_);
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(primary_, 1);
    layout->addWidget(disclosure_);
    primary_->installEventFilter(this);
    connect(primary_, &FluentButton::clicked, this, &FluentSplitButton::clicked);
    connect(primary_, &FluentButton::iconNameChanged, this, &FluentSplitButton::iconNameChanged);
    connect(primary_, &FluentButton::controlSizeChanged, disclosure_, &FluentButton::setControlSize);
    connect(primary_, &FluentButton::controlSizeChanged, this, &FluentSplitButton::controlSizeChanged);
    connect(primary_, &FluentButton::appearanceChanged, disclosure_, &FluentButton::setAppearance);
    connect(primary_, &FluentButton::appearanceChanged, this, &FluentSplitButton::appearanceChanged);
    connect(disclosure_, &FluentButton::clicked, this, &FluentSplitButton::showMenu);
}

QString FluentSplitButton::text() const { return primary_->text(); }

void FluentSplitButton::setText(const QString& text)
{
    if (primary_->text() == text)
        return;
    primary_->setText(text);
    emit textChanged(text);
}

QMenu* FluentSplitButton::menu() const { return menu_.data(); }

void FluentSplitButton::setMenu(QMenu* menu)
{
    if (menu_ == menu)
        return;
    disconnect(menuDestroyed_);
    menu_ = menu;
    disclosure_->setEnabled(menu != nullptr);
    if (menu) {
        menuDestroyed_ = connect(menu, &QObject::destroyed, this, [this] {
            disclosure_->setEnabled(false);
            emit menuChanged(nullptr);
        });
    }
    emit menuChanged(menu);
}

FluentSize FluentSplitButton::controlSize() const { return primary_->controlSize(); }
void FluentSplitButton::setControlSize(FluentSize size) { primary_->setControlSize(size); }
FluentButton::Appearance FluentSplitButton::appearance() const { return primary_->appearance(); }
void FluentSplitButton::setAppearance(FluentButton::Appearance appearance) { primary_->setAppearance(appearance); }
QString FluentSplitButton::iconName() const { return primary_->iconName(); }
void FluentSplitButton::setIconName(const QString& name) { primary_->setIconName(name); }

void FluentSplitButton::showMenu()
{
    if (menu_ && isEnabled() && !menu_->isVisible()) {
        if (auto* fluentMenu = qobject_cast<FluentMenu*>(menu_.data())) {
            fluentMenu->openBelow(this);
            return;
        }
        menu_->setPalette(tokens().widgetPalette());
        const int x = layoutDirection() == Qt::RightToLeft ? width() - menu_->sizeHint().width() : 0;
        menu_->popup(mapToGlobal(QPoint(x, height())));
    }
}

bool FluentSplitButton::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == primary_ && event->type() == QEvent::KeyPress) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if (menu_ && (key->key() == Qt::Key_F4 ||
                      (key->key() == Qt::Key_Down && key->modifiers().testFlag(Qt::AltModifier)))) {
            showMenu();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

FluentHyperlink::FluentHyperlink(QWidget* parent) : FluentHyperlink(QString(), parent) {}

FluentHyperlink::FluentHyperlink(const QString& text, QWidget* parent)
    : QAbstractButton(parent), control_(new FluentControl(this))
{
    setText(text);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    setFont(controlFont(size_));
    connect(this, &QAbstractButton::clicked, this, [this] { emit activated(url_); });
}

void FluentHyperlink::setUrl(const QUrl& url)
{
    if (url_ == url)
        return;
    url_ = url;
    emit urlChanged(url);
}

void FluentHyperlink::setAppearance(Appearance appearance)
{
    if (appearance_ == appearance)
        return;
    appearance_ = appearance;
    update();
    emit appearanceChanged(appearance);
}

void FluentHyperlink::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    setFont(controlFont(size_));
    updateGeometry();
    update();
    emit controlSizeChanged(size);
}

QSize FluentHyperlink::sizeHint() const
{
    return QSize(fontMetrics().horizontalAdvance(buttonCaption(text())) + 2 * space(S::Xs),
                 T::controlHeight(size_));
}

void FluentHyperlink::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    QFont face = font();
    face.setUnderline(appearance_ == Appearance::Inline || control_->hovered() || control_->focusVisible());
    p.setFont(face);
    const auto ink = isDown() ? C::BrandForegroundLinkPressed : control_->hovered() ?
                     C::BrandForegroundLinkHover : C::BrandForegroundLink;
    p.setPen(foreground(this, ink));
    const QRect label = rect().adjusted(space(S::Xs), 0, -space(S::Xs), 0);
    p.drawText(label, QStyle::visualAlignment(layoutDirection(), Qt::AlignLeft) | Qt::AlignVCenter,
               Draw::elide(fontMetrics(), buttonCaption(text()), label.width()));
    if (control_->focusVisible())
        Draw::focusRing(p, rect(), controlRadius(), tokens());
}

void FluentHyperlink::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        if (!event->isAutoRepeat())
            click();
        event->accept();
        return;
    }
    QAbstractButton::keyPressEvent(event);
}

}} // namespace vizkit::fluent
