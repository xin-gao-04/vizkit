#include <vizkit/fluent/FluentCard.h>
#include <vizkit/fluent/FluentAccordion.h>
#include <vizkit/fluent/FluentAnimation.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>

#include "../controls/ControlPainting.h"
#include <QHBoxLayout>
#include <QResizeEvent>
#include <QVBoxLayout>

namespace vizkit { namespace fluent {
using namespace detail;

FluentCard::FluentCard(QWidget* parent)
    : QWidget(parent), layout_(new QVBoxLayout(this)), actions_(new QHBoxLayout),
      actionRow_(new QWidget(this)), title_(new FluentLabel(this)), subtitle_(new FluentLabel(this))
{
    setElevation(Elevation::Low);
    layout_->setSpacing(space(S::Sn));
    title_->setTextStyle(FluentTextStyle::Subtitle1);
    subtitle_->setTone(FluentLabel::Tone::Secondary);
    for (auto* label : {title_, subtitle_}) {
        label->setWordWrap(true);
        label->hide();
        layout_->addWidget(label);
    }
    actions_->setContentsMargins(0, 0, 0, 0);
    actions_->setSpacing(space(S::S));
    actions_->addStretch();
    actionRow_->setLayout(actions_);
    actionRow_->hide();
    layout_->addWidget(actionRow_);
    new FluentControl(this);
}

QString FluentCard::title() const { return title_->text(); }
QString FluentCard::subtitle() const { return subtitle_->text(); }

void FluentCard::setTitle(const QString& title)
{
    if (this->title() == title)
        return;
    title_->setText(title);
    title_->setVisible(!title.isEmpty());
    emit titleChanged(title);
}

void FluentCard::setSubtitle(const QString& subtitle)
{
    if (this->subtitle() == subtitle)
        return;
    subtitle_->setText(subtitle);
    subtitle_->setVisible(!subtitle.isEmpty());
    emit subtitleChanged(subtitle);
}

void FluentCard::setElevation(Elevation elevation)
{
    if (elevation_ == elevation)
        return;
    elevation_ = elevation;
    const int outset = elevation_ == Elevation::Flat ? 0 : space(S::Sn);
    const int inset = outset + space(S::L);
    layout_->setContentsMargins(inset, inset, inset, inset);
    update();
    emit elevationChanged(elevation);
}

void FluentCard::setContentWidget(QWidget* widget)
{
    if (content_ == widget)
        return;
    delete content_.data();
    content_ = widget;
    if (content_) {
        layout_->insertWidget(2, content_, 1);
        content_->show();
    }
}

void FluentCard::addActionWidget(QWidget* action)
{
    if (action) {
        actions_->insertWidget(actions_->count() - 1, action);
        actionRow_->show();
    }
}

void FluentCard::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const int outset = elevation_ == Elevation::Flat ? 0 : space(S::Sn);
    const QRectF body = QRectF(rect()).adjusted(outset, outset, -outset, -outset);
    const int radius = T::radius(FluentRadius::XLarge);
    if (elevation_ != Elevation::Flat) {
        const auto level = elevation_ == Elevation::Low ? FluentElevation::Level2 :
                           elevation_ == Elevation::Medium ? FluentElevation::Level4 : FluentElevation::Level8;
        Draw::shadow(p, body, radius, level, tokens());
    }
    Draw::roundedRect(p, body, radius, color(C::NeutralBackground1), color(C::NeutralStroke2));
}

FluentExpander::FluentExpander(QWidget* parent)
    : QWidget(parent), toggle_(new FluentButton(this)), clip_(new QWidget(this)),
      motion_(new FluentAnimation(this))
{
    auto* layout = new QVBoxLayout(this);
    const int inset = space(S::Xs);
    layout->setContentsMargins(inset, inset, inset, inset);
    layout->setSpacing(0);
    layout->addWidget(toggle_);
    layout->addWidget(clip_);
    toggle_->setAppearance(FluentButton::Appearance::Subtle);
    toggle_->setIconName(FluentIcons::name(FluentIcons::Id::ChevronDown));
    toggle_->setAccessibleDescription(tr("Collapsed"));
    toggle_->setCheckable(true);
    toggle_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    clip_->setFixedHeight(0);
    clip_->hide();
    clip_->installEventFilter(this);
    new FluentControl(this);
    connect(toggle_, &QPushButton::toggled, this, &FluentExpander::setExpanded);
    connect(motion_, &FluentAnimation::valueChanged, this, &FluentExpander::reveal);
}

QString FluentExpander::title() const { return toggle_->text(); }

void FluentExpander::setTitle(const QString& title)
{
    if (this->title() == title)
        return;
    toggle_->setText(title);
    emit titleChanged(title);
}

void FluentExpander::setExpanded(bool expanded)
{
    if (expanded_ == expanded)
        return;
    expanded_ = expanded;
    toggle_->setChecked(expanded);
    toggle_->setIconName(FluentIcons::name(expanded ? FluentIcons::Id::ChevronUp : FluentIcons::Id::ChevronDown));
    toggle_->setAccessibleDescription(expanded ? tr("Expanded") : tr("Collapsed"));
    if (!expanded && content_ && (QWidget::focusWidget() == content_ || content_->isAncestorOf(QWidget::focusWidget())))
        toggle_->setFocus(Qt::TabFocusReason);
    motion_->transition(progress_, expanded ? 1.0 : 0.0, FluentMotion::Normal);
    emit expandedChanged(expanded);
}

void FluentExpander::setContentWidget(QWidget* widget)
{
    if (widget == content_)
        return;
    delete content_.data();
    content_ = widget;
    if (content_) {
        content_->setParent(clip_);
        content_->show();
    }
    reveal(progress_);
}

void FluentExpander::reveal(qreal progress)
{
    progress_ = progress;
    const int pad = space(S::M);
    int height = 0;
    if (content_) {
        const int width = qMax(0, contentsRect().width() - 2 * pad - 2 * space(S::Xs));
        const int natural = content_->hasHeightForWidth() ? content_->heightForWidth(width) : content_->sizeHint().height();
        height = qMax(content_->minimumHeight(), qMax(natural, content_->minimumSizeHint().height()));
        content_->setGeometry(pad, pad, width, height);
    }
    const int target = content_ ? qRound(progress * (height + 2 * pad)) : 0;
    if (clip_->height() != target || clip_->minimumHeight() != target)
        clip_->setFixedHeight(target);
    clip_->setVisible(target > 0);
}

bool FluentExpander::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == clip_ && event->type() == QEvent::LayoutRequest)
        reveal(progress_);
    return QWidget::eventFilter(watched, event);
}

void FluentExpander::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    reveal(progress_);
}

void FluentExpander::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    Draw::roundedRect(p, rect(), T::radius(FluentRadius::XLarge),
                      color(C::NeutralBackground1), color(C::NeutralStroke2));
}

FluentAccordion::FluentAccordion(QWidget* parent) : QWidget(parent), layout_(new QVBoxLayout(this))
{
    layout_->setContentsMargins(0, 0, 0, 0);
    layout_->setSpacing(space(S::Xs));
}

FluentExpander* FluentAccordion::addSection(const QString& title, QWidget* content)
{
    auto* section = new FluentExpander(this);
    section->setTitle(title);
    section->setContentWidget(content);
    sections_.append(section);
    layout_->addWidget(section);
    connect(section, &FluentExpander::expandedChanged, this, [this, section](bool open) {
        if (open && exclusive_)
            collapseOthers(section);
    });
    return section;
}

void FluentAccordion::setExclusive(bool exclusive)
{
    if (exclusive_ == exclusive)
        return;
    exclusive_ = exclusive;
    if (exclusive_) {
        for (const auto& section : sections_) {
            if (section && section->isExpanded()) {
                collapseOthers(section);
                break;
            }
        }
    }
    emit exclusiveChanged(exclusive);
}

void FluentAccordion::collapseOthers(const FluentExpander* active)
{
    for (const auto& section : sections_) {
        if (section && section != active)
            section->setExpanded(false);
    }
}

}} // namespace vizkit::fluent
