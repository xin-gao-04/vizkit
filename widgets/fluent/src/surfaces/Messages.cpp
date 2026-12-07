#include <vizkit/fluent/FluentToast.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>

#include "../controls/StatusColors.h"
#include <QAccessible>
#include <QHBoxLayout>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

struct SeverityStyle {
    FluentStatus status;
    FluentIcons::Id icon;
};

SeverityStyle severityStyle(FluentInfoBar::Severity severity)
{
    using Severity = FluentInfoBar::Severity;
    using Id = FluentIcons::Id;
    switch (severity) {
    case Severity::Success: return {FluentStatus::Success, Id::Success};
    case Severity::Warning: return {FluentStatus::Warning, Id::Warning};
    case Severity::Error: return {FluentStatus::Danger, Id::Error};
    case Severity::Info: return {FluentStatus::Brand, Id::Info};
    }
    return {FluentStatus::Brand, Id::Info};
}

} // namespace

FluentInfoBar::FluentInfoBar(QWidget* parent)
    : QWidget(parent), layout_(new QHBoxLayout(this)), title_(new FluentLabel(this)),
      message_(new FluentLabel(this)), close_(new FluentButton(this))
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    const int edge = T::iconSize(FluentSize::Medium);
    layout_->addSpacing(edge + space(S::Sn));
    layout_->setSpacing(space(S::Sn));
    auto* copy = new QVBoxLayout;
    copy->setSpacing(space(S::Xxs));
    title_->setTextStyle(FluentTextStyle::Body1Strong);
    message_->setTone(FluentLabel::Tone::Secondary);
    for (auto* label : {title_, message_}) {
        label->setWordWrap(true);
        label->hide();
        copy->addWidget(label);
    }
    layout_->addLayout(copy, 1);
    close_->setControlSize(FluentSize::Small);
    close_->setAppearance(FluentButton::Appearance::Subtle);
    close_->setIconName(FluentIcons::name(FluentIcons::Id::Close));
    close_->setAccessibleName(tr("Dismiss message"));
    layout_->addWidget(close_, 0, Qt::AlignTop);
    setFloating(false);
    connect(close_, &QPushButton::clicked, this, &FluentInfoBar::dismiss);
    new FluentControl(this);
}

QString FluentInfoBar::title() const { return title_->text(); }
QString FluentInfoBar::message() const { return message_->text(); }

void FluentInfoBar::setSeverity(Severity severity)
{
    if (severity_ == severity)
        return;
    severity_ = severity;
    update();
    emit severityChanged(severity);
}

void FluentInfoBar::setTitle(const QString& title)
{
    if (title_->text() == title)
        return;
    title_->setText(title);
    title_->setVisible(!title.isEmpty());
    updateDescription();
    emit titleChanged(title);
}

void FluentInfoBar::setMessage(const QString& message)
{
    if (message_->text() == message)
        return;
    message_->setText(message);
    message_->setVisible(!message.isEmpty());
    updateDescription();
    emit messageChanged(message);
}

void FluentInfoBar::updateDescription()
{
    setAccessibleName(title());
    setAccessibleDescription(message());
}

bool FluentInfoBar::isClosable() const { return !close_->isHidden(); }

void FluentInfoBar::setClosable(bool closable)
{
    if (isClosable() == closable)
        return;
    close_->setVisible(closable);
    emit closableChanged(closable);
}

void FluentInfoBar::setOpen(bool open)
{
    if (open_ == open)
        return;
    open_ = open;
    setVisible(open);
    if (open && isVisible()) {
        QAccessibleEvent announcement(this, QAccessible::Alert);
        QAccessible::updateAccessibility(&announcement);
    }
    emit openChanged(open);
}

void FluentInfoBar::dismiss()
{
    if (open_) {
        setOpen(false);
        emit dismissed();
    }
}

void FluentInfoBar::addActionWidget(QWidget* widget)
{
    if (widget)
        layout_->insertWidget(layout_->count() - 1, widget, 0, Qt::AlignVCenter);
}

void FluentInfoBar::setFloating(bool floating)
{
    floating_ = floating;
    const int pad = space(S::Sn) + (floating ? space(S::S) : 0);
    layout_->setContentsMargins(pad, pad, pad, pad);
    update();
}

void FluentInfoBar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const auto style = severityStyle(severity_);
    const int radius = T::radius(FluentRadius::XLarge);
    const int margin = floating_ ? space(S::S) : 0;
    const QRectF area = QRectF(rect()).adjusted(margin, margin, -margin, -margin);
    const bool info = severity_ == Severity::Info;
    if (floating_)
        Draw::shadow(p, area, radius, FluentElevation::Level8, tokens());
    Draw::roundedRect(p, area, radius,
                      color(floating_ || info ? C::NeutralBackground1 : statusTint(style.status)),
                      color(floating_ || info ? C::NeutralStroke2 : statusStroke(style.status)));
    const int edge = T::iconSize(FluentSize::Medium);
    const int left = layout_->contentsMargins().left();
    const auto line = T::typography(FluentTextStyle::Body1);
    const int y = layout_->contentsMargins().top() + (line.lineHeight - edge) / 2;
    FluentIcons::paint(p, logicalRect(this, QRect(left, y, edge, edge)), style.icon,
                       foreground(this, statusInk(style.status)));
}

FluentToast::FluentToast(QWidget* parent) : FluentInfoBar(parent)
{
    setFloating(true);
}

FluentToastManager::FluentToastManager(QWidget* window) : QObject(window), window_(window)
{
    if (window_)
        window_->installEventFilter(this);
}

FluentToastManager::~FluentToastManager()
{
    for (const auto& toast : toasts_) {
        if (toast) {
            disconnect(toast, nullptr, this, nullptr);
            delete toast.data();
        }
    }
}

int FluentToastManager::count() const
{
    return int(std::count_if(toasts_.cbegin(), toasts_.cend(), [](const QPointer<FluentToast>& toast) {
        return toast && toast->isOpen();
    }));
}

FluentToast* FluentToastManager::post(const QString& title, const QString& message,
                                     FluentInfoBar::Severity severity, int milliseconds)
{
    if (!window_)
        return nullptr;
    if (count() >= 3 && toasts_.first())
        toasts_.first()->dismiss();
    auto* toast = new FluentToast(window_);
    toast->setTitle(title);
    toast->setMessage(message);
    toast->setSeverity(severity);
    toasts_.append(toast);
    connect(toast, &FluentInfoBar::openChanged, this, [this, toast](bool open) {
        if (!open) {
            toasts_.removeAll(toast);
            toast->deleteLater();
            arrange();
            emit countChanged(count());
        }
    });
    connect(toast, &QObject::destroyed, this, [this] {
        const int oldSize = toasts_.size();
        toasts_.erase(std::remove_if(toasts_.begin(), toasts_.end(), [](const QPointer<FluentToast>& entry) {
            return entry.isNull();
        }), toasts_.end());
        if (toasts_.size() != oldSize) {
            arrange();
            emit countChanged(count());
        }
    });
    if (milliseconds > 0)
        QTimer::singleShot(milliseconds, toast, &FluentInfoBar::dismiss);
    arrange();
    QAccessibleEvent announcement(toast, QAccessible::Alert);
    if (toast->isVisible())
        QAccessible::updateAccessibility(&announcement);
    emit countChanged(count());
    return toast;
}

void FluentToastManager::arrange()
{
    if (!window_)
        return;
    const int inset = space(S::M);
    const int width = qMax(0, qMin(3 * T::minimumFieldWidth(), window_->width() - 2 * inset));
    int bottom = window_->height() - inset;
    const int x = window_->layoutDirection() == Qt::RightToLeft ? inset : window_->width() - width - inset;
    for (int i = toasts_.size() - 1; i >= 0; --i) {
        auto* toast = toasts_.at(i).data();
        if (!toast)
            continue;
        const int height = qMax(toast->minimumSizeHint().height(), toast->layout()->totalHeightForWidth(width));
        bottom -= height;
        toast->setGeometry(x, bottom, width, height);
        toast->setVisible(bottom >= 0 && width > 0);
        if (toast->isVisible())
            toast->raise();
        bottom -= space(S::Xs);
    }
}

bool FluentToastManager::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == window_ && (event->type() == QEvent::Resize || event->type() == QEvent::Show ||
                              event->type() == QEvent::LayoutDirectionChange))
        arrange();
    return QObject::eventFilter(watched, event);
}

}} // namespace vizkit::fluent
