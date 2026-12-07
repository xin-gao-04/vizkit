#include <vizkit/fluent/FluentTitleBar.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>

#include "../controls/ControlPainting.h"
#include <QAbstractButton>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QMouseEvent>

namespace vizkit { namespace fluent {
using namespace detail;

class FluentTitleBar::CaptionButton final : public QAbstractButton
{
public:
    enum Glyph { Minimize, Maximize, Restore, Close };

    CaptionButton(Glyph glyph, FluentTitleBar* bar)
        : QAbstractButton(bar), glyph_(glyph), bar_(bar), control_(new FluentControl(this))
    {
        const int height = T::controlHeight(FluentSize::Large);
        setFixedSize(height + space(S::Xs), height);
        setFocusPolicy(Qt::StrongFocus);
    }

    void setGlyph(Glyph glyph, const QString& name)
    {
        glyph_ = glyph;
        setAccessibleName(name);
        setToolTip(name);
        update();
    }

    void setNativeState(bool hovered, bool pressed)
    {
        if (nativeHovered_ == hovered && nativePressed_ == pressed)
            return;
        nativeHovered_ = hovered;
        nativePressed_ = pressed;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const bool pressed = isEnabled() && (isDown() || nativePressed_);
        const bool hovered = isEnabled() && (control_->hovered() || nativeHovered_);
        const bool danger = glyph_ == Close && (pressed || hovered);
        const auto background = danger ? (pressed ? C::DangerFillPressed : C::DangerFillHover) :
                                        (pressed ? C::SubtleBackgroundPressed : C::SubtleBackgroundHover);
        if (pressed || hovered)
            p.fillRect(rect(), color(background));
        const auto ink = danger ? T::contrastingForeground(color(background)) :
                         foreground(this, bar_->isTargetActive() ? C::NeutralForeground1 : C::NeutralForeground3);
        const int side = T::iconSize(FluentSize::Small) - space(S::Xxs);
        const QRectF bounds = Draw::centered(rect(), QSizeF(side, side));
        if (glyph_ == Close) {
            FluentIcons::paint(p, bounds, FluentIcons::Id::Close, ink);
        } else {
            p.setPen(QPen(ink, T::stroke(FluentStroke::Thin)));
            const QRectF box = bounds.adjusted(0.5, 0.5, -0.5, -0.5);
            if (glyph_ == Minimize) {
                p.drawLine(QPointF(box.left(), box.center().y()), QPointF(box.right(), box.center().y()));
            } else if (glyph_ == Maximize) {
                p.drawRect(box);
            } else {
                const int offset = space(S::Xxs);
                const auto front = box.adjusted(0, offset, -offset, 0);
                p.drawRect(front);
                const auto back = box.adjusted(offset, 0, 0, -offset);
                p.drawPolyline(QPolygonF{QVector<QPointF>{QPointF(back.left(), front.top()), back.topLeft(),
                    back.topRight(), back.bottomRight(), QPointF(front.right(), back.bottom())}});
            }
        }
        if (control_->focusVisible())
            Draw::focusRing(p, rect(), controlRadius(), tokens());
    }

private:
    Glyph glyph_;
    FluentTitleBar* bar_;
    FluentControl* control_;
    bool nativeHovered_ = false;
    bool nativePressed_ = false;
};

FluentTitleBar::FluentTitleBar(QWidget* parent)
    : QWidget(parent), leading_(new QWidget(this)), trailing_(new QHBoxLayout),
      minimize_(new CaptionButton(CaptionButton::Minimize, this)),
      maximize_(new CaptionButton(CaptionButton::Maximize, this)), close_(new CaptionButton(CaptionButton::Close, this))
{
    setAccessibleName(tr("Window title bar"));
    setFixedHeight(T::controlHeight(FluentSize::Large));
    leading_->setAttribute(Qt::WA_TransparentForMouseEvents);
    leading_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(0);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(2, 1);
    grid->addWidget(leading_, 0, 0);

    trailing_->setSpacing(space(S::Xs));
    auto* right = new QHBoxLayout;
    right->setSpacing(0);
    right->addStretch();
    right->addLayout(trailing_);
    for (auto* button : {minimize_, maximize_, close_})
        right->addWidget(button);
    grid->addLayout(right, 0, 2);

    minimize_->setGlyph(CaptionButton::Minimize, tr("Minimize"));
    close_->setGlyph(CaptionButton::Close, tr("Close"));
    syncWindowState();
    connect(minimize_, &QAbstractButton::clicked, this, [this] {
        QPointer<FluentTitleBar> guard(this);
        emit minimizeRequested();
        if (guard && target_)
            target_->showMinimized();
    });
    connect(maximize_, &QAbstractButton::clicked, this, &FluentTitleBar::toggleMaximize);
    connect(close_, &QAbstractButton::clicked, this, [this] {
        QPointer<FluentTitleBar> guard(this);
        emit closeRequested();
        if (guard && target_)
            target_->close();
    });
    const auto applyTheme = [this] {
        setPalette(tokens().widgetPalette());
        update();
    };
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, applyTheme);
    applyTheme();
}

void FluentTitleBar::setTitle(const QString& title)
{
    if (title_ == title)
        return;
    title_ = title;
    setAccessibleDescription(title);
    update();
    emit titleChanged(title);
}

void FluentTitleBar::setIcon(const QIcon& icon)
{
    icon_ = icon;
    update();
}

void FluentTitleBar::setCenterWidget(QWidget* widget)
{
    if (center_ == widget)
        return;
    if (center_) {
        layout()->removeWidget(center_);
        center_->hide();
        center_->deleteLater();
    }
    center_ = widget;
    if (widget)
        static_cast<QGridLayout*>(layout())->addWidget(widget, 0, 1, Qt::AlignVCenter);
}

void FluentTitleBar::addTrailingWidget(QWidget* widget)
{
    if (widget) {
        if (center_ == widget)
            center_.clear();
        trailing_->addWidget(widget, 0, Qt::AlignVCenter);
    }
}

void FluentTitleBar::setTargetWindow(QWidget* window)
{
    if (target_ == window)
        return;
    if (target_)
        target_->removeEventFilter(this);
    target_ = window;
    if (target_)
        target_->installEventFilter(this);
    syncWindowState();
}

void FluentTitleBar::setWindowButtonsVisible(bool visible)
{
    buttonsVisible_ = visible;
    for (auto* button : {minimize_, maximize_, close_})
        button->setVisible(visible);
}

QAbstractButton* FluentTitleBar::minimizeButton() const { return minimize_; }
QAbstractButton* FluentTitleBar::maximizeButton() const { return maximize_; }
QAbstractButton* FluentTitleBar::closeButton() const { return close_; }

bool FluentTitleBar::isCaptionPoint(const QPoint& point) const
{
    return rect().contains(point) && !childAt(point);
}

bool FluentTitleBar::isTargetActive() const
{
    return !target_ || target_->isActiveWindow();
}

void FluentTitleBar::syncWindowState()
{
    const bool maximized = target_ && target_->isMaximized();
    maximize_->setGlyph(maximized ? CaptionButton::Restore : CaptionButton::Maximize,
                        maximized ? tr("Restore") : tr("Maximize"));
    minimize_->update();
    close_->update();
    update();
}

void FluentTitleBar::toggleMaximize()
{
    QPointer<FluentTitleBar> guard(this);
    emit maximizeRequested();
    if (guard && target_) {
        if (target_->isMaximized())
            target_->showNormal();
        else
            target_->showMaximized();
    }
}

void FluentTitleBar::setNativeMaximizeState(bool hovered, bool pressed)
{
    maximize_->setNativeState(hovered, pressed);
}

bool FluentTitleBar::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == target_ && (event->type() == QEvent::WindowStateChange || event->type() == QEvent::ActivationChange))
        syncWindowState();
    return QWidget::eventFilter(watched, event);
}

void FluentTitleBar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const bool active = isTargetActive();
    p.fillRect(rect(), color(active ? C::NeutralBackground2 : C::NeutralBackground3));
    const auto area = leading_->geometry();
    const int padding = space(S::M);
    int start = padding;
    const int edge = T::iconSize(FluentSize::Medium);
    if (!icon_.isNull() && area.width() >= padding + edge) {
        const auto iconRect = QRect(area.x() + start, area.y() + (area.height() - edge) / 2, edge, edge);
        icon_.paint(&p, QStyle::visualRect(layoutDirection(), area, iconRect));
        start += edge + space(S::S);
    }
    if (area.width() <= start + padding)
        return;
    const auto textRect = area.adjusted(start, 0, -padding, 0);
    p.setFont(T::font(FluentTextStyle::Body1Strong));
    p.setPen(color(active ? C::NeutralForeground1 : C::NeutralForeground3));
    p.drawText(QStyle::visualRect(layoutDirection(), area, textRect),
               QStyle::visualAlignment(layoutDirection(), Qt::AlignLeft) | Qt::AlignVCenter,
               Draw::elide(p.fontMetrics(), title_, textRect.width()));
}

void FluentTitleBar::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (buttonsVisible_ && event->button() == Qt::LeftButton && isCaptionPoint(event->pos())) {
        event->accept();
        toggleMaximize();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

}} // namespace vizkit::fluent
