#include <vizkit/fluent/FluentNavigationView.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentScrollArea.h>
#include <vizkit/fluent/FluentToolTip.h>

#include "../controls/ControlPainting.h"
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

class NavigationItem final : public QAbstractButton
{
public:
    NavigationItem(const QString& caption, const QString& icon, QWidget* parent)
        : QAbstractButton(parent), icon_(icon), control_(new FluentControl(this)),
          tip_(new FluentToolTip(this, QString()))
    {
        setText(caption);
        setAccessibleName(caption);
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override
    {
        return {T::controlHeight(FluentSize::Large), T::controlHeight(FluentSize::Medium)};
    }

    void setCompact(bool compact)
    {
        compact_ = compact;
        tip_->setText(compact ? text() : QString());
        update();
    }

protected:
    void nextCheckState() override {}

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const bool selected = isChecked();
        const auto layer = !isEnabled() ? C::SubtleBackground :
                           isDown() ? C::SubtleBackgroundPressed : control_->hovered() ? C::SubtleBackgroundHover :
                           selected ? C::SubtleBackgroundSelected : C::SubtleBackground;
        Draw::roundedRect(p, rect(), controlRadius(), color(layer));
        const int edge = T::iconSize(FluentSize::Medium);
        const int marker = T::stroke(FluentStroke::Thicker);
        const int y = (height() - edge) / 2;
        if (selected)
            Draw::roundedRect(p, logicalRect(this, QRect(0, y, marker, edge)), marker,
                              foreground(this, C::CompoundBrandBackground));

        const auto ink = foreground(this, selected ? C::NeutralForeground1 : C::NeutralForeground2);
        const int iconX = compact_ ? (width() - edge) / 2 : space(S::M);
        const QRect iconBounds = logicalRect(this, QRect(iconX, y, edge, edge));
        auto name = icon_;
        if (compact_ && name.isEmpty())
            name = FluentIcons::name(FluentIcons::Id::ChevronRight);
        FluentIcons::paint(p, iconBounds, name, selected ? foreground(this, C::BrandForeground1) : ink);
        if (!compact_) {
            p.setFont(T::font(selected ? FluentTextStyle::Body1Strong : FluentTextStyle::Body1));
            p.setPen(ink);
            const int start = icon_.isEmpty() ? space(S::M) : iconX + edge + space(S::Sn);
            const QRect caption = logicalRect(this, QRect(start, 0, width() - start - space(S::Sn), height()));
            p.drawText(caption, QStyle::visualAlignment(layoutDirection(), Qt::AlignLeft) | Qt::AlignVCenter,
                       Draw::elide(p.fontMetrics(), text(), caption.width()));
        }
        if (control_->focusVisible())
            Draw::focusRing(p, rect(), controlRadius(), tokens());
    }

private:
    QString icon_;
    FluentControl* control_;
    FluentToolTip* tip_;
    bool compact_ = false;
};

} // namespace

FluentNavigationView::FluentNavigationView(QWidget* parent)
    : QWidget(parent), pane_(new QWidget(this)), toggle_(new FluentButton(pane_)),
      itemsArea_(new FluentScrollArea(pane_)), footer_(new QWidget(pane_)),
      itemsLayout_(new QVBoxLayout), footerLayout_(new QVBoxLayout(footer_)),
      content_(new QStackedWidget(this))
{
    auto* main = new QHBoxLayout(this);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(0);
    main->addWidget(pane_);
    main->addWidget(content_, 1);
    auto* pane = new QVBoxLayout(pane_);
    const int pad = space(S::Sn);
    pane->setContentsMargins(pad, pad, pad, pad);
    pane->setSpacing(space(S::Xs));
    toggle_->setAppearance(FluentButton::Appearance::Subtle);
    toggle_->setIconName(FluentIcons::name(FluentIcons::Id::NavigationPane));
    pane->addWidget(toggle_, 0, Qt::AlignLeading);
    pane->addWidget(itemsArea_, 1);
    pane->addWidget(footer_);
    auto* entries = new QWidget;
    entries->setLayout(itemsLayout_);
    itemsArea_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    itemsArea_->setWidget(entries);
    itemsArea_->viewport()->setAutoFillBackground(false);
    for (auto* layout : {itemsLayout_, footerLayout_}) {
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(space(S::Xxs));
    }
    itemsLayout_->addStretch();
    connect(toggle_, &QPushButton::clicked, this, [this] { setPaneOpen(!paneOpen_); });
    updatePane();
}

int FluentNavigationView::addItem(const QString& text, const QString& iconName, QWidget* page)
{
    return insertItem(itemsLayout_, text, iconName, page);
}

int FluentNavigationView::addFooterItem(const QString& text, const QString& iconName, QWidget* page)
{
    return insertItem(footerLayout_, text, iconName, page);
}

int FluentNavigationView::insertItem(QVBoxLayout* layout, const QString& text, const QString& iconName, QWidget* page)
{
    auto* button = new NavigationItem(text, iconName, layout->parentWidget());
    button->setCompact(!paneOpen_);
    button->installEventFilter(this);
    const int index = items_.size();
    items_.append({button, page});
    layout->insertWidget(layout == itemsLayout_ ? layout->count() - 1 : layout->count(), button);
    if (page)
        content_->addWidget(page);
    connect(button, &QAbstractButton::clicked, this, [this, index] {
        setCurrentIndex(index);
        if (mode_ == DisplayMode::Minimal)
            setPaneOpen(false);
        emit itemInvoked(index);
    });
    if (current_ == -1)
        setCurrentIndex(index);
    return index;
}

void FluentNavigationView::addHeader(const QString& text)
{
    auto* header = new FluentLabel(text);
    header->setTextStyle(FluentTextStyle::Caption1);
    header->setTone(FluentLabel::Tone::Secondary);
    header->setContentsMargins(space(S::M), space(S::Sn), 0, space(S::Xs));
    headers_.append(header);
    itemsLayout_->insertWidget(itemsLayout_->count() - 1, header);
    header->setVisible(paneOpen_);
}

void FluentNavigationView::setItemEnabled(int index, bool enabled)
{
    if (index >= 0 && index < items_.size())
        items_.at(index).button->setEnabled(enabled);
}

void FluentNavigationView::setDisplayMode(DisplayMode mode)
{
    if (mode_ == mode)
        return;
    mode_ = mode;
    const bool open = mode == DisplayMode::Expanded;
    const bool changed = paneOpen_ != open;
    paneOpen_ = open;
    updatePane();
    if (changed)
        emit paneOpenChanged(open);
    emit displayModeChanged(mode);
}

void FluentNavigationView::setPaneOpen(bool open)
{
    if (paneOpen_ == open)
        return;
    paneOpen_ = open;
    updatePane();
    emit paneOpenChanged(open);
}

void FluentNavigationView::updatePane()
{
    const bool hasItems = paneOpen_ || mode_ != DisplayMode::Minimal;
    const int width = T::controlHeight(FluentSize::Large);
    pane_->setFixedWidth((paneOpen_ ? 5 * width : width) + 2 * space(S::Sn));
    if (!hasItems && pane_->isAncestorOf(QWidget::focusWidget()))
        toggle_->setFocus(Qt::TabFocusReason);
    itemsArea_->setVisible(hasItems);
    footer_->setVisible(hasItems);
    for (auto* header : headers_)
        header->setVisible(paneOpen_);
    for (const auto& item : items_)
        static_cast<NavigationItem*>(item.button)->setCompact(!paneOpen_);
    toggle_->setAccessibleName(paneOpen_ ? tr("Collapse navigation") : tr("Expand navigation"));
    toggle_->setToolTip(toggle_->accessibleName());
}

void FluentNavigationView::setCurrentIndex(int index)
{
    if (index < -1 || index >= items_.size() || current_ == index)
        return;
    if (current_ >= 0)
        items_.at(current_).button->setChecked(false);
    current_ = index;
    if (current_ >= 0) {
        const auto& item = items_.at(current_);
        item.button->setChecked(true);
        if (item.page)
            content_->setCurrentWidget(item.page);
    }
    emit currentChanged(index);
}

bool FluentNavigationView::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::FocusIn) {
        auto* item = qobject_cast<QWidget*>(watched);
        if (item && itemsArea_->widget()->isAncestorOf(item))
            itemsArea_->ensureWidgetVisible(item);
    }
    if (event->type() != QEvent::KeyPress)
        return QWidget::eventFilter(watched, event);
    auto* key = static_cast<QKeyEvent*>(event);
    for (int i = 0; i < items_.size(); ++i) {
        if (items_.at(i).button != watched)
            continue;
        if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
            if (!key->isAutoRepeat())
                items_.at(i).button->click();
            return true;
        }
        if (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down) {
            const int step = key->key() == Qt::Key_Up ? -1 : 1;
            for (int next = i + step; next >= 0 && next < items_.size(); next += step) {
                auto* button = items_.at(next).button;
                if (button->isEnabled() && button->isVisible()) {
                    button->setFocus(Qt::TabFocusReason);
                    break;
                }
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

}} // namespace vizkit::fluent
