#include <vizkit/fluent/FluentEmptyState.h>
#include <vizkit/fluent/FluentSkeleton.h>
#include <vizkit/fluent/FluentAnimation.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>

#include "CollectionPainting.h"
#include <QVBoxLayout>

namespace vizkit { namespace fluent {
using namespace detail;

FluentEmptyState::FluentEmptyState(QWidget* parent)
    : QWidget(parent), iconSlot_(new QWidget(this)), title_(new FluentLabel(this)),
      description_(new FluentLabel(this)), action_(new FluentButton(this))
{
    new FluentControl(this);
    const int side = T::controlHeight(FluentSize::Large);
    iconSlot_->setFixedSize(side, side);
    iconSlot_->setAttribute(Qt::WA_TransparentForMouseEvents);
    title_->setTextStyle(FluentTextStyle::Subtitle2);
    description_->setTone(FluentLabel::Tone::Secondary);
    for (auto* label : {title_, description_}) {
        label->setAlignment(Qt::AlignCenter);
        label->setWordWrap(true);
        label->hide();
    }
    action_->setAppearance(FluentButton::Appearance::Outline);
    action_->hide();
    auto* layout = new QVBoxLayout(this);
    const int pad = space(S::M);
    layout->setContentsMargins(pad, pad, pad, pad);
    layout->setSpacing(space(S::Sn));
    layout->addStretch();
    layout->addWidget(iconSlot_, 0, Qt::AlignHCenter);
    layout->addWidget(title_);
    layout->addWidget(description_);
    layout->addWidget(action_, 0, Qt::AlignHCenter);
    layout->addStretch();
    connect(action_, &FluentButton::clicked, this, &FluentEmptyState::actionTriggered);
    setIconName(FluentIcons::name(FluentIcons::Id::Folder));
    setTitle(tr("Nothing here yet"));
}

QString FluentEmptyState::title() const { return title_->text(); }
QString FluentEmptyState::description() const { return description_->text(); }
QString FluentEmptyState::actionText() const { return action_->text(); }

void FluentEmptyState::setTitle(const QString& value)
{
    if (title() == value)
        return;
    title_->setText(value);
    title_->setVisible(!value.isEmpty());
    setAccessibleName(value);
    emit titleChanged(value);
}

void FluentEmptyState::setDescription(const QString& value)
{
    if (description() == value)
        return;
    description_->setText(value);
    description_->setVisible(!value.isEmpty());
    setAccessibleDescription(value);
    emit descriptionChanged(value);
}

void FluentEmptyState::setIconName(const QString& value)
{
    if (iconName_ == value)
        return;
    iconName_ = value;
    iconSlot_->setVisible(!value.isEmpty());
    update();
    emit iconNameChanged(value);
}

void FluentEmptyState::setActionText(const QString& value)
{
    if (actionText() == value)
        return;
    action_->setText(value);
    action_->setVisible(!value.isEmpty());
    emit actionTextChanged(value);
}

void FluentEmptyState::paintEvent(QPaintEvent*)
{
    if (iconSlot_->isHidden())
        return;
    QPainter painter(this);
    const auto area = iconSlot_->geometry();
    const int side = T::controlHeight(FluentSize::Small);
    Draw::roundedRect(painter, area, T::radius(FluentRadius::XLarge), color(C::BrandSubtleBackground));
    FluentIcons::paint(painter, Draw::centered(area, QSizeF(side, side)), iconName_, color(C::BrandForeground1));
}

FluentSkeleton::FluentSkeleton(QWidget* parent) : QWidget(parent), animation_(new FluentAnimation(this))
{
    new FluentControl(this);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    setAccessibleName(tr("Loading"));
    connect(animation_, &FluentAnimation::valueChanged, this, [this] { update(); });
    connect(&FluentTheme::instance(), &FluentTheme::reduceMotionChanged, this, &FluentSkeleton::syncAnimation);
}

void FluentSkeleton::setShape(Shape value)
{
    if (shape_ == value)
        return;
    shape_ = value;
    updateGeometry();
    update();
    emit shapeChanged(value);
}

void FluentSkeleton::setAnimated(bool value)
{
    if (animated_ == value)
        return;
    animated_ = value;
    syncAnimation();
    emit animatedChanged(value);
}

QSize FluentSkeleton::sizeHint() const
{
    const int side = T::controlHeight(FluentSize::Large);
    if (shape_ == Shape::Circle)
        return QSize(side, side);
    return QSize(T::sliderLength(), shape_ == Shape::TextLine ? T::typography(FluentTextStyle::Body1).lineHeight : side);
}

void FluentSkeleton::paintEvent(QPaintEvent*)
{
    QRectF bounds(rect());
    int radius = controlRadius();
    if (shape_ == Shape::Circle) {
        const int side = qMin(width(), height());
        bounds = Draw::centered(bounds, QSizeF(side, side));
        radius = side / 2;
    } else if (shape_ == Shape::TextLine) {
        const int tall = qMin(height(), T::typography(FluentTextStyle::Body1).pixels);
        bounds = Draw::centered(bounds, QSizeF(width(), tall));
    }
    QPainter painter(this);
    paintSkeleton(painter, bounds, radius, animation_->isRunning() ? animation_->value() : 0);
}

void FluentSkeleton::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    syncAnimation();
}

void FluentSkeleton::hideEvent(QHideEvent* event)
{
    animation_->stop();
    QWidget::hideEvent(event);
}

void FluentSkeleton::syncAnimation()
{
    if (isVisible() && animated_ && !FluentTheme::instance().reduceMotion()) {
        if (!animation_->isRunning())
            animation_->repeat(T::busyCycleDuration());
    } else {
        animation_->stop();
    }
    update();
}

}} // namespace vizkit::fluent
