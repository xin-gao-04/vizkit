#include <vizkit/fluent/FluentDialog.h>
#include <vizkit/fluent/FluentTeachingTip.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>

#include "../controls/ControlPainting.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

class Scrim final : public QWidget
{
public:
    explicit Scrim(QWidget* parent) : QWidget(parent)
    {
        setFocusPolicy(Qt::NoFocus);
        new FluentControl(this);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter(this).fillRect(rect(), color(C::OverlayScrim));
    }
};

} // namespace

FluentDialog::FluentDialog(QWidget* parent)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint),
      body_(new QVBoxLayout), title_(new FluentLabel(this)), primary_(new FluentButton(tr("OK"), this)),
      secondary_(new FluentButton(this)), close_(new FluentButton(tr("Cancel"), this))
{
    setWindowModality(parent ? Qt::WindowModal : Qt::ApplicationModal);
    setAttribute(Qt::WA_TranslucentBackground);
    const int rim = space(S::M);
    setContentsMargins(rim, rim, rim, rim);
    auto* layout = new QVBoxLayout(this);
    const int pad = space(S::Xl);
    layout->setContentsMargins(pad, pad, pad, pad);
    layout->setSpacing(space(S::M));
    setMinimumWidth(T::minimumFieldWidth() * 2 + pad);
    title_->setTextStyle(FluentTextStyle::Subtitle1);
    title_->setWordWrap(true);
    title_->hide();
    layout->addWidget(title_);
    layout->addLayout(body_, 1);
    auto* actions = new QHBoxLayout;
    actions->setSpacing(space(S::Sn));
    actions->addStretch();
    for (auto* button : {primary_, secondary_, close_})
        actions->addWidget(button);
    layout->addLayout(actions);
    primary_->setAppearance(FluentButton::Appearance::Primary);
    primary_->setDefault(true);
    secondary_->hide();
    connect(primary_, &QPushButton::clicked, this, &QDialog::accept);
    connect(secondary_, &QPushButton::clicked, this, [this] { done(Secondary); });
    connect(close_, &QPushButton::clicked, this, &QDialog::reject);
    new FluentControl(this);
}

FluentDialog::~FluentDialog()
{
    if (owner_)
        owner_->removeEventFilter(this);
    delete scrim_.data();
}

QString FluentDialog::title() const { return title_->text(); }

void FluentDialog::setTitle(const QString& title)
{
    if (title_->text() == title)
        return;
    title_->setText(title);
    title_->setVisible(!title.isEmpty());
    setWindowTitle(title);
    setAccessibleName(title);
    emit titleChanged(title);
}

void FluentDialog::setContentWidget(QWidget* widget)
{
    if (content_ == widget)
        return;
    delete content_.data();
    content_ = widget;
    if (widget) {
        body_->addWidget(widget);
        widget->show();
    }
}

void FluentDialog::setPrimaryText(const QString& text)
{
    primary_->setText(text);
    primary_->setVisible(!text.isEmpty());
    if (!text.isEmpty())
        primary_->setDefault(true);
    else if (!secondary_->isHidden())
        secondary_->setDefault(true);
    else
        close_->setDefault(true);
}

void FluentDialog::setSecondaryText(const QString& text)
{
    secondary_->setText(text);
    secondary_->setVisible(!text.isEmpty());
    if (primary_->isHidden()) {
        if (text.isEmpty())
            close_->setDefault(true);
        else
            secondary_->setDefault(true);
    }
}

void FluentDialog::setCloseText(const QString& text)
{
    close_->setText(text);
    close_->setVisible(!text.isEmpty());
}

void FluentDialog::showEvent(QShowEvent* event)
{
    previousFocus_ = QApplication::focusWidget();
    owner_ = parentWidget() ? parentWidget()->window() : nullptr;
    if (owner_ && owner_->isVisible()) {
        if (!scrim_)
            scrim_ = new Scrim(owner_);
        owner_->installEventFilter(this);
        scrim_->setGeometry(owner_->rect());
        scrim_->show();
        scrim_->raise();
        move(owner_->mapToGlobal(owner_->rect().center()) - rect().center());
    }
    QDialog::showEvent(event);
}

void FluentDialog::hideEvent(QHideEvent* event)
{
    if (scrim_)
        scrim_->hide();
    if (owner_)
        owner_->removeEventFilter(this);
    QDialog::hideEvent(event);
    if (previousFocus_ && previousFocus_->window() != this && previousFocus_->isVisible())
        previousFocus_->setFocus(Qt::PopupFocusReason);
    previousFocus_.clear();
}

bool FluentDialog::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == owner_ && scrim_ && event->type() == QEvent::Resize)
        scrim_->setGeometry(owner_->rect());
    return QDialog::eventFilter(watched, event);
}

void FluentDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    FluentPopupSurface::paintSurface(p, contentsRect());
}

FluentFlyout::FluentFlyout(QWidget* parent)
    : FluentPopupSurface(parent, FocusMode::Interactive), layout_(new QVBoxLayout(this))
{
    const int pad = space(S::M);
    layout_->setContentsMargins(pad, pad, pad, pad);
    setAnchorArrowEnabled(true);
    setFocusPolicy(Qt::StrongFocus);
}

void FluentFlyout::setContentWidget(QWidget* widget)
{
    if (content_ == widget)
        return;
    delete content_.data();
    content_ = widget;
    if (widget) {
        layout_->addWidget(widget);
        widget->show();
    }
}

void FluentFlyout::showFor(QWidget* anchor)
{
    if (!anchor || !anchor->isVisible())
        return;
    openBelow(anchor);
    activateWindow();
    for (auto* child = nextInFocusChain(); child != this; child = child->nextInFocusChain()) {
        if (isAncestorOf(child) && child->isVisible() && child->isEnabled() && (child->focusPolicy() & Qt::TabFocus)) {
            child->setFocus(Qt::TabFocusReason);
            return;
        }
    }
    setFocus(Qt::TabFocusReason);
}

FluentTeachingTip::FluentTeachingTip(QWidget* parent)
    : FluentFlyout(parent), title_(new FluentLabel), message_(new FluentLabel), actions_(new QHBoxLayout)
{
    auto* content = new QWidget;
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    content->setMinimumWidth(T::minimumFieldWidth());
    content->setMaximumWidth(2 * T::minimumFieldWidth());
    auto* heading = new QHBoxLayout;
    title_->setTextStyle(FluentTextStyle::Subtitle2);
    title_->setWordWrap(true);
    heading->addWidget(title_, 1);
    auto* close = new FluentButton;
    close->setAppearance(FluentButton::Appearance::Subtle);
    close->setControlSize(FluentSize::Small);
    close->setIconName(FluentIcons::name(FluentIcons::Id::Close));
    close->setAccessibleName(tr("Dismiss tip"));
    heading->addWidget(close, 0, Qt::AlignTop);
    connect(close, &QPushButton::clicked, this, &QWidget::hide);
    layout->addLayout(heading);
    message_->setWordWrap(true);
    message_->setTone(FluentLabel::Tone::Secondary);
    layout->addWidget(message_);
    actions_->addStretch();
    layout->addLayout(actions_);
    setContentWidget(content);
}

QString FluentTeachingTip::title() const { return title_->text(); }
QString FluentTeachingTip::message() const { return message_->text(); }

void FluentTeachingTip::setTitle(const QString& title)
{
    if (title_->text() == title)
        return;
    title_->setText(title);
    setAccessibleName(title);
    emit titleChanged(title);
}

void FluentTeachingTip::setMessage(const QString& message)
{
    if (message_->text() == message)
        return;
    message_->setText(message);
    setAccessibleDescription(message);
    emit messageChanged(message);
}

void FluentTeachingTip::addActionWidget(QWidget* widget)
{
    if (widget)
        actions_->insertWidget(actions_->count() - 1, widget);
}

}} // namespace vizkit::fluent
