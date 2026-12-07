#include <vizkit/fluent/FluentBadge.h>
#include <vizkit/fluent/FluentTag.h>
#include <vizkit/fluent/FluentAvatar.h>
#include <vizkit/fluent/FluentDivider.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>

#include "StatusColors.h"
#include <QEvent>
#include <QPainterPath>
#include <QPalette>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

void syncAccessibleName(QWidget& widget, const QString& previous, const QString& current)
{
    if (widget.accessibleName().isEmpty() || widget.accessibleName() == previous)
        widget.setAccessibleName(current);
}

QSize chipSize(const QFont& font, FluentSize size, const QString& text, const QString& icon, int extra)
{
    const int height = T::controlHeight(size);
    const int icons = icon.isEmpty() ? 0 : T::iconSize(size);
    const int gap = !icon.isEmpty() && !text.isEmpty() ? space(S::Xs) : 0;
    const int labelWidth = QFontMetrics(font).horizontalAdvance(text);
    return QSize(qMax(height, controlPadding(size) * 2 + icons + gap + labelWidth + extra), height);
}

void drawChipLabel(QPainter& p, const QWidget* widget, const QRect& bounds, FluentSize size,
                   const QColor& ink, const QString& icon, const QString& text, bool center)
{
    p.setFont(widget->font());
    p.setPen(ink);
    const int edge = icon.isEmpty() ? 0 : T::iconSize(size);
    const int gap = edge && !text.isEmpty() ? space(S::Xs) : 0;
    const auto caption = Draw::elide(p.fontMetrics(), text, bounds.width() - edge - gap);
    const int label = p.fontMetrics().horizontalAdvance(caption);
    const int x = center ? bounds.left() + (bounds.width() - label - edge - gap) / 2 : bounds.left();
    if (edge) {
        const auto iconRect = logicalRect(widget, QRect(x, bounds.top() + (bounds.height() - edge) / 2, edge, edge));
        FluentIcons::paint(p, iconRect, icon, ink);
    }
    if (label) {
        const auto textRect = logicalRect(widget, QRect(x + edge + gap, bounds.top(), label, bounds.height()));
        p.drawText(textRect, Qt::AlignCenter, caption);
    }
}

} // namespace

FluentBadge::FluentBadge(QWidget* parent) : FluentBadge(QString(), parent) {}

FluentBadge::FluentBadge(const QString& text, QWidget* parent) : QWidget(parent), text_(text)
{
    new FluentControl(this);
    setAccessibleName(text);
    setFont(controlFont(size_, true));
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
}

QSize FluentBadge::sizeHint() const { return chipSize(font(), size_, text_, iconName_, 0); }

QSize FluentBadge::minimumSizeHint() const
{
    const int height = T::controlHeight(size_);
    return QSize(height, height);
}

void FluentBadge::paintEvent(QPaintEvent*)
{
    QColor fill;
    QColor stroke;
    QColor ink = foreground(this, statusInk(status_));
    if (appearance_ == Appearance::Tint) {
        fill = color(isEnabled() ? statusTint(status_) : C::NeutralBackgroundDisabled);
    } else if (appearance_ == Appearance::Outline) {
        stroke = color(isEnabled() ? statusStroke(status_) : C::NeutralStrokeDisabled);
    } else if (appearance_ == Appearance::Filled) {
        if (isEnabled()) {
            fill = ink;
            ink = T::contrastingForeground(fill);
        } else {
            fill = color(C::NeutralBackgroundDisabled);
        }
    }
    const auto radius = T::radius(shape_ == Shape::Pill ? FluentRadius::Circular : FluentRadius::Medium);
    QPainter p(this);
    Draw::roundedRect(p, rect(), radius, fill, stroke);
    const int pad = controlPadding(size_);
    drawChipLabel(p, this, rect().adjusted(pad, 0, -pad, 0), size_, ink, iconName_, text_, true);
}

FluentTag::FluentTag(QWidget* parent) : FluentTag(QString(), parent) {}

FluentTag::FluentTag(const QString& text, QWidget* parent)
    : QWidget(parent), dismiss_(new FluentButton(this)), text_(text)
{
    new FluentControl(this);
    setAccessibleName(text);
    setFont(controlFont(size_));
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    dismiss_->setControlSize(FluentSize::Small);
    dismiss_->setAppearance(FluentButton::Appearance::Subtle);
    dismiss_->setIconName(FluentIcons::name(FluentIcons::Id::Close));
    dismiss_->setAccessibleName(tr("Remove %1").arg(text_));
    dismiss_->hide();
    connect(dismiss_, &FluentButton::clicked, this, &FluentTag::dismissed);
}

QSize FluentTag::sizeHint() const
{
    const int extra = dismissable_ ? dismiss_->sizeHint().width() : 0;
    return chipSize(font(), size_, text_, iconName_, extra);
}

QSize FluentTag::minimumSizeHint() const
{
    const int height = T::controlHeight(size_);
    return QSize(height + (dismissable_ ? dismiss_->sizeHint().width() : 0), height);
}

void FluentTag::placeDismissButton()
{
    const int pad = space(S::Xxs);
    const int edge = qMin(T::controlHeight(FluentSize::Small), height());
    dismiss_->setGeometry(logicalRect(this, QRect(width() - edge - pad, (height() - edge) / 2, edge, edge)));
}

void FluentTag::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    placeDismissButton();
}

void FluentTag::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::LayoutDirectionChange)
        placeDismissButton();
}

void FluentTag::paintEvent(QPaintEvent*)
{
    const bool brand = appearance_ == Appearance::Brand;
    const bool outline = appearance_ == Appearance::Outline;
    const auto fill = outline ? QColor() : color(!isEnabled() ? C::NeutralBackgroundDisabled :
                                                  brand ? C::BrandSubtleBackground : C::NeutralBackground3);
    const auto edge = outline ? color(isEnabled() ? C::NeutralStroke1 : C::NeutralStrokeDisabled) : QColor();
    const int pad = controlPadding(size_);
    const int extra = dismissable_ ? dismiss_->width() : 0;
    QPainter p(this);
    Draw::roundedRect(p, rect(), controlRadius(), fill, edge);
    drawChipLabel(p, this, rect().adjusted(pad, 0, -pad - extra, 0), size_,
                  foreground(this, brand ? C::BrandForeground1 : C::NeutralForeground1),
                  iconName_, text_, !dismissable_);
}

FluentAvatar::FluentAvatar(QWidget* parent) : QWidget(parent)
{
    new FluentControl(this);
    setAccessibleName(tr("Avatar"));
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize FluentAvatar::sizeHint() const
{
    const int edge = T::controlHeight(size_);
    return QSize(edge, edge);
}

QSize FluentAvatar::minimumSizeHint() const { return sizeHint(); }

void FluentAvatar::paintEvent(QPaintEvent*)
{
    const int edge = qMin(qMin(width(), height()), T::controlHeight(size_));
    const QRectF bounds = Draw::centered(rect(), QSizeF(edge, edge));
    const auto radius = shape_ == Shape::Circular ? edge / 2.0 : T::radius(FluentRadius::Large);
    const auto base = color(isEnabled() ? C::BrandSubtleBackground : C::NeutralBackgroundDisabled);
    const auto ink = foreground(this, C::BrandForeground1);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    Draw::roundedRect(p, bounds, radius, base);

    if (!image_.isNull()) {
        p.save();
        QPainterPath clip;
        clip.addRoundedRect(bounds, radius, radius);
        p.setClipPath(clip);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (!isEnabled())
            p.setOpacity(0.5);
        const int crop = qMin(image_.width(), image_.height());
        p.drawPixmap(bounds, image_, Draw::centered(image_.rect(), QSizeF(crop, crop)));
        p.restore();
    } else if (!initials_.isEmpty()) {
        p.setFont(controlFont(size_, true));
        p.setPen(ink);
        p.drawText(bounds, Qt::AlignCenter, Draw::elide(p.fontMetrics(), initials_, edge - space(S::Xs)));
    } else {
        const int iconEdge = T::iconSize(size_);
        const QString icon = iconName_.isEmpty() ? FluentIcons::name(FluentIcons::Id::User) : iconName_;
        FluentIcons::paint(p, Draw::centered(bounds, QSizeF(iconEdge, iconEdge)), icon, ink);
    }
    if (presence_ != Presence::None) {
        C status = C::NeutralStrokeAccessible;
        if (presence_ == Presence::Available)
            status = C::SuccessForeground;
        else if (presence_ == Presence::Away)
            status = C::WarningForeground;
        else if (presence_ == Presence::Busy)
            status = C::DangerForeground;
        const int dot = T::iconSize(size_) - space(S::Xs);
        const auto tail = logicalRect(this, QRect(qRound(bounds.right()) - dot, qRound(bounds.bottom()) - dot, dot, dot));
        const auto ring = T::stroke(FluentStroke::Thick);
        Draw::roundedRect(p, tail, dot / 2.0, foreground(this, status), color(C::NeutralBackground1), ring);
    }
}

FluentDivider::FluentDivider(QWidget* parent) : QWidget(parent)
{
    new FluentControl(this);
    setFont(T::font(FluentTextStyle::Caption1));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void FluentDivider::setOrientation(Qt::Orientation value)
{
    if (orientation_ == value)
        return;
    orientation_ = value;
    if (value == Qt::Horizontal)
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    else
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    updateGeometry();
    update();
    emit orientationChanged(value);
}

QSize FluentDivider::sizeHint() const
{
    const int tall = text_.isEmpty() ? space(S::Sn) : T::typography(FluentTextStyle::Caption1).lineHeight;
    const int wide = fontMetrics().horizontalAdvance(text_) + space(S::Xxxl);
    return orientation_ == Qt::Horizontal ? QSize(wide, tall) : QSize(tall, wide);
}

QSize FluentDivider::minimumSizeHint() const
{
    const auto hint = sizeHint();
    const int along = qMin(T::controlHeight(FluentSize::Small), orientation_ == Qt::Horizontal ? hint.width() : hint.height());
    return orientation_ == Qt::Horizontal ? QSize(along, hint.height()) : QSize(hint.width(), along);
}

void FluentDivider::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const bool vertical = orientation_ == Qt::Vertical;
    if (vertical) {
        p.translate(0, height());
        p.rotate(-90);
    }
    const int wide = vertical ? height() : width();
    const int tall = vertical ? width() : height();
    const auto rule = foreground(this, C::NeutralStroke2);
    const int stroke = T::stroke(FluentStroke::Thin);
    if (text_.isEmpty()) {
        p.fillRect(0, tall / 2, wide, stroke, rule);
        return;
    }
    const int gap = space(S::Sn);
    const auto caption = Draw::elide(fontMetrics(), text_, wide - gap * 4);
    const int label = fontMetrics().horizontalAdvance(caption);
    const int left = (wide - label) / 2;
    p.fillRect(0, tall / 2, qMax(0, left - gap), stroke, rule);
    p.fillRect(left + label + gap, tall / 2, qMax(0, wide - left - label - gap), stroke, rule);
    p.setPen(foreground(this, C::NeutralForeground2));
    p.drawText(QRect(left, 0, label, tall), Qt::AlignCenter, caption);
}

FluentLabel::FluentLabel(QWidget* parent) : FluentLabel(QString(), parent) {}

FluentLabel::FluentLabel(const QString& text, QWidget* parent) : QLabel(text, parent)
{
    setTextFormat(Qt::PlainText);
    setFont(T::font(style_));
    setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    applyPalette();
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, &FluentLabel::applyPalette);
}

void FluentLabel::applyPalette()
{
    QPalette themed = tokens().widgetPalette();
    C ink = C::NeutralForeground1;
    switch (tone_) {
    case Tone::Default: break;
    case Tone::Secondary: ink = C::NeutralForeground2; break;
    case Tone::Muted: ink = C::NeutralForeground3; break;
    case Tone::Brand: ink = C::BrandForeground1; break;
    }
    themed.setColor(QPalette::Active, QPalette::WindowText, color(ink));
    themed.setColor(QPalette::Inactive, QPalette::WindowText, color(ink));
    setPalette(themed);
}

void FluentLabel::setTextStyle(FluentTextStyle style)
{
    if (style_ == style)
        return;
    style_ = style;
    setFont(T::font(style));
    updateGeometry();
    emit textStyleChanged(style);
}

void FluentLabel::setTone(Tone tone)
{
    if (tone_ == tone)
        return;
    tone_ = tone;
    applyPalette();
    emit toneChanged(tone);
}

QSize FluentLabel::sizeHint() const
{
    const auto base = QLabel::sizeHint();
    return QSize(base.width(), qMax(base.height(), T::typography(style_).lineHeight));
}

QSize FluentLabel::minimumSizeHint() const
{
    const auto base = QLabel::minimumSizeHint();
    return QSize(base.width(), qMax(base.height(), T::typography(style_).lineHeight));
}

void FluentBadge::setText(const QString& value)
{
    if (text_ == value)
        return;
    syncAccessibleName(*this, text_, value);
    text_ = value;
    updateGeometry();
    update();
    emit textChanged(value);
}

void FluentBadge::setIconName(const QString& value)
{
    if (iconName_ == value)
        return;
    iconName_ = value;
    updateGeometry();
    update();
    emit iconNameChanged(value);
}

void FluentBadge::setControlSize(FluentSize value)
{
    if (size_ == value)
        return;
    size_ = value;
    setFont(controlFont(value, true));
    updateGeometry();
    update();
    emit controlSizeChanged(value);
}

void FluentBadge::setStatus(FluentStatus value)
{
    if (status_ == value)
        return;
    status_ = value;
    update();
    emit statusChanged(value);
}

void FluentBadge::setAppearance(Appearance value)
{
    if (appearance_ == value)
        return;
    appearance_ = value;
    update();
    emit appearanceChanged(value);
}

void FluentBadge::setShape(Shape value)
{
    if (shape_ == value)
        return;
    shape_ = value;
    update();
    emit shapeChanged(value);
}

void FluentTag::setText(const QString& value)
{
    if (text_ == value)
        return;
    syncAccessibleName(*this, text_, value);
    text_ = value;
    dismiss_->setAccessibleName(tr("Remove %1").arg(text_));
    updateGeometry();
    update();
    emit textChanged(value);
}

void FluentTag::setIconName(const QString& value)
{
    if (iconName_ == value)
        return;
    iconName_ = value;
    updateGeometry();
    update();
    emit iconNameChanged(value);
}

void FluentTag::setControlSize(FluentSize value)
{
    if (size_ == value)
        return;
    size_ = value;
    setFont(controlFont(value));
    updateGeometry();
    update();
    emit controlSizeChanged(value);
}

void FluentTag::setAppearance(Appearance value)
{
    if (appearance_ == value)
        return;
    appearance_ = value;
    update();
    emit appearanceChanged(value);
}

void FluentTag::setDismissable(bool value)
{
    if (dismissable_ == value)
        return;
    dismissable_ = value;
    placeDismissButton();
    dismiss_->setVisible(value);
    updateGeometry();
    update();
    emit dismissableChanged(value);
}

void FluentAvatar::setInitials(const QString& value)
{
    if (initials_ == value)
        return;
    syncAccessibleName(*this, initials_, value);
    initials_ = value;
    update();
    emit initialsChanged(value);
}

void FluentAvatar::setImage(const QPixmap& value)
{
    if (image_.cacheKey() == value.cacheKey())
        return;
    image_ = value;
    update();
    emit imageChanged(value);
}

void FluentAvatar::setIconName(const QString& value)
{
    if (iconName_ == value)
        return;
    iconName_ = value;
    updateGeometry();
    update();
    emit iconNameChanged(value);
}

void FluentAvatar::setControlSize(FluentSize value)
{
    if (size_ == value)
        return;
    size_ = value;
    updateGeometry();
    update();
    emit controlSizeChanged(value);
}

void FluentAvatar::setShape(Shape value)
{
    if (shape_ == value)
        return;
    shape_ = value;
    update();
    emit shapeChanged(value);
}

void FluentAvatar::setPresence(Presence value)
{
    if (presence_ == value)
        return;
    presence_ = value;
    update();
    emit presenceChanged(value);
}

void FluentDivider::setText(const QString& value)
{
    if (text_ == value)
        return;
    syncAccessibleName(*this, text_, value);
    text_ = value;
    updateGeometry();
    update();
    emit textChanged(value);
}

}} // namespace vizkit::fluent
