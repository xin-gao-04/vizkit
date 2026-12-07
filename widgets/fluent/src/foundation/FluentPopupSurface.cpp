#include <vizkit/fluent/FluentPopupSurface.h>
#include <vizkit/fluent/FluentToolTip.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentStyleHelper.h>
#include <vizkit/fluent/FluentTheme.h>

#include <QApplication>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainterPath>
#include <QScreen>
#include <QVBoxLayout>

namespace vizkit { namespace fluent {
namespace {

int shadowMargin() { return FluentTokens::space(FluentSpace::M); }

class ToolTipSurface final : public FluentPopupSurface
{
public:
    explicit ToolTipSurface(QWidget* target) : FluentPopupSurface(target, FocusMode::Passive)
    {
        setAnchorArrowEnabled(true);
    }
};

} // namespace

FluentPopupSurface::FluentPopupSurface(QWidget* owner, bool passive)
    : FluentPopupSurface(owner, passive ? FocusMode::Passive : FocusMode::Interactive)
{
}

FluentPopupSurface::FluentPopupSurface(QWidget* owner, FocusMode mode)
    : QWidget(owner, (mode == FocusMode::Passive ? Qt::ToolTip : Qt::Tool) |
                     Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint |
                     (mode == FocusMode::KeepAnchorFocus ? Qt::WindowDoesNotAcceptFocus : Qt::WindowFlags())),
      mode_(mode), passive_(mode == FocusMode::Passive)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating, mode_ != FocusMode::Interactive);
    if (mode_ == FocusMode::KeepAnchorFocus)
        setFocusPolicy(Qt::NoFocus);
    const int margin = shadowMargin();
    setContentsMargins(margin, margin, margin, margin);
    new FluentControl(this);
}

QPoint FluentPopupSurface::fitOnScreen(const QPoint& position, const QRect& globalAnchor) const
{
    QScreen* screen = QGuiApplication::screenAt(globalAnchor.isValid() ? globalAnchor.center() : position);
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    if (!screen)
        return position;
    const QRect available = screen->availableGeometry();
    int y = position.y();
    if (globalAnchor.isValid() && y + height() > available.bottom() + 1)
        y = globalAnchor.top() - height() + shadowMargin() -
            FluentTokens::space(arrow_ ? FluentSpace::Sn : FluentSpace::Xs);
    return QPoint(qBound(available.left(), position.x(), qMax(available.left(), available.right() + 1 - width())),
                  qBound(available.top(), y, qMax(available.top(), available.bottom() + 1 - height())));
}

void FluentPopupSurface::openAt(const QPoint& globalPosition)
{
    anchor_.clear();
    globalAnchor_ = QRect();
    adjustSize();
    move(fitOnScreen(globalPosition, QRect()));
    show();
}

void FluentPopupSurface::openBelow(QWidget* anchor, const QRect& anchorRect)
{
    if (!anchor)
        return;
    anchor_ = anchor;
    adjustSize();
    const int gap = FluentTokens::space(arrow_ ? FluentSpace::Sn : FluentSpace::Xs);
    const auto area = anchorRect.isValid() ? anchorRect : anchor->rect();
    globalAnchor_ = QRect(anchor->mapToGlobal(area.topLeft()), area.size());
    const auto position = globalAnchor_.bottomLeft() + QPoint(-shadowMargin(), 1 + gap - shadowMargin());
    move(fitOnScreen(position, globalAnchor_));
    show();
}

void FluentPopupSurface::paintEvent(QPaintEvent*)
{
    using C = FluentColor;
    using T = FluentTokens;
    const auto& tokens = FluentTheme::instance().tokens();
    const QRectF surface(contentsRect());
    QPainter p(this);
    paintSurface(p, surface);
    if (!arrow_ || !globalAnchor_.isValid())
        return;
    const auto anchor = mapFromGlobal(globalAnchor_.center());
    const bool above = anchor.y() > surface.center().y();
    const auto edge = above ? surface.bottom() : surface.top();
    const int depth = T::space(FluentSpace::S);
    const int half = T::space(FluentSpace::Sn);
    const qreal inset = T::radius(FluentRadius::XLarge) + half;
    const qreal center = qBound(surface.left() + inset, qreal(anchor.x()),
                                qMax(surface.left() + inset, surface.right() - inset));
    const auto tip = QPointF(center, edge + (above ? depth : -depth));
    const auto left = QPointF(center - half, edge);
    const auto right = QPointF(center + half, edge);
    QPainterPath arrow;
    arrow.moveTo(left);
    arrow.lineTo(tip);
    arrow.lineTo(right);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillPath(arrow, tokens.color(C::NeutralBackground1));
    p.setPen(tokens.color(C::NeutralStroke2));
    p.drawPath(arrow);
}

void FluentPopupSurface::paintSurface(QPainter& painter, const QRectF& bounds)
{
    using C = FluentColor;
    const auto& tokens = FluentTheme::instance().tokens();
    const auto radius = FluentTokens::radius(FluentRadius::XLarge);
    FluentStyleHelper::shadow(painter, bounds, radius, FluentElevation::Level16, tokens);
    FluentStyleHelper::roundedRect(painter, bounds, radius, tokens.color(C::NeutralBackground1),
                                  tokens.color(C::NeutralStroke2));
}

void FluentPopupSurface::showEvent(QShowEvent* event)
{
    qApp->installEventFilter(this);
    QWidget::showEvent(event);
}

void FluentPopupSurface::hideEvent(QHideEvent* event)
{
    qApp->removeEventFilter(this);
    QWidget::hideEvent(event);
    emit dismissed();
}

bool FluentPopupSurface::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        const auto point = static_cast<QMouseEvent*>(event)->globalPos();
        const QRect area = arrow_ ? rect() : contentsRect();
        const QRect surface(mapToGlobal(area.topLeft()), area.size());
        const bool onAnchor = mode_ == FocusMode::KeepAnchorFocus && anchor_ &&
                              anchor_->rect().contains(anchor_->mapFromGlobal(point));
        if (!surface.contains(point) && !onAnchor)
            hide();
    } else if (event->type() == QEvent::ApplicationDeactivate ||
               (anchor_ && watched == anchor_ && event->type() == QEvent::Hide)) {
        hide();
    } else if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        const auto anchor = anchor_;
        hide();
        if (mode_ == FocusMode::Interactive && anchor && anchor->isVisible())
            anchor->setFocus(Qt::PopupFocusReason);
        if (!passive_)
            return true;
    }
    return false;
}

FluentToolTip::FluentToolTip(QWidget* target, const QString& text, bool automatic)
    : QObject(target), target_(target), popup_(new ToolTipSurface(target)),
      label_(new QLabel(popup_.data())), text_(text)
{
    using S = FluentSpace;
    auto* layout = new QVBoxLayout(popup_.data());
    layout->setContentsMargins(FluentTokens::space(S::Sn), FluentTokens::space(S::S),
                               FluentTokens::space(S::Sn), FluentTokens::space(S::S));
    layout->addWidget(label_);
    popup_->setAttribute(Qt::WA_TransparentForMouseEvents);
    label_->setTextFormat(Qt::PlainText);
    label_->setText(text_);
    label_->setWordWrap(true);
    label_->setMaximumWidth(FluentTokens::sliderLength() * 2);
    label_->setFont(FluentTokens::font(FluentTextStyle::Caption1));
    const auto applyTheme = [this] { label_->setPalette(FluentTheme::instance().tokens().widgetPalette()); };
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, applyTheme);
    applyTheme();
    delay_.setSingleShot(true);
    delay_.setInterval(FluentTokens::duration(FluentMotion::Slower));
    connect(&delay_, &QTimer::timeout, this, &FluentToolTip::showNow);
    if (automatic) {
        target->installEventFilter(this);
        if (target->accessibleDescription().isEmpty())
            target->setAccessibleDescription(text_);
    }
}

FluentToolTip::~FluentToolTip() { delete popup_.data(); }

void FluentToolTip::setText(const QString& text)
{
    if (text_ == text)
        return;
    if (target_->accessibleDescription() == text_ && !text_.isEmpty())
        target_->setAccessibleDescription(text);
    text_ = text;
    label_->setText(text_);
    if (isVisible()) {
        if (text_.isEmpty())
            hide();
        else
            showNear(anchorRect_);
    }
    emit textChanged(text_);
}

bool FluentToolTip::isVisible() const { return popup_ && popup_->isVisible(); }

void FluentToolTip::showNow()
{
    showNear(QRect());
}

void FluentToolTip::showNear(const QRect& anchorRect)
{
    anchorRect_ = anchorRect;
    if (popup_ && !text_.isEmpty() && target_->isVisible())
        popup_->openBelow(target_, anchorRect_);
}

void FluentToolTip::hide()
{
    delay_.stop();
    if (popup_)
        popup_->hide();
}

bool FluentToolTip::eventFilter(QObject*, QEvent* event)
{
    switch (event->type()) {
    case QEvent::FocusIn: {
        const auto reason = static_cast<QFocusEvent*>(event)->reason();
        if (reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason || reason == Qt::ShortcutFocusReason)
            delay_.start();
        break;
    }
    case QEvent::Enter:
        delay_.start();
        break;
    case QEvent::Leave:
    case QEvent::FocusOut:
    case QEvent::Hide:
    case QEvent::MouseButtonPress:
        hide();
        break;
    case QEvent::KeyPress:
        if (static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape)
            hide();
        break;
    default:
        break;
    }
    return false;
}

}} // namespace vizkit::fluent
