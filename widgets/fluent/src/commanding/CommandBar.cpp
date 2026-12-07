#include <vizkit/fluent/FluentCommandBar.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentControl.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentMenu.h>

#include "../controls/ControlPainting.h"
#include <QAction>
#include <QHBoxLayout>
#include <QVariant>
#include <algorithm>

namespace vizkit { namespace fluent {
using namespace detail;

FluentCommandBar::FluentCommandBar(QWidget* parent)
    : QWidget(parent), layout_(new QHBoxLayout(this)), more_(new FluentButton(this)),
      overflow_(new FluentMenu(this))
{
    const int gutter = space(S::Xs);
    layout_->setContentsMargins(gutter, gutter, gutter, gutter);
    layout_->setSpacing(gutter);
    layout_->addStretch();
    layout_->addWidget(more_);
    more_->setIconName(FluentIcons::name(FluentIcons::Id::More));
    more_->setAccessibleName(tr("More commands"));
    more_->setToolTip(more_->accessibleName());
    more_->setAppearance(FluentButton::Appearance::Subtle);
    more_->hide();
    connect(more_, &QPushButton::clicked, this, [this] { overflow_->openBelow(more_); });
    new FluentControl(this);
}

FluentCommandBar::~FluentCommandBar()
{
    for (auto* action : actions())
        disconnect(action, nullptr, this, nullptr);
}

QAction* FluentCommandBar::addPrimaryAction(const QString& text, const QString& iconName)
{
    auto* action = new QAction(text, this);
    FluentMenu::setIconName(action, iconName);
    addPrimaryAction(action);
    return action;
}

void FluentCommandBar::addPrimaryAction(QAction* action)
{
    if (!action || actions().contains(action))
        return;
    QWidget::addAction(action);
    auto* button = new FluentButton(this);
    button->setAppearance(FluentButton::Appearance::Subtle);
    button->setControlSize(size_);
    layout_->insertWidget(primary_.size(), button);
    primary_.append({action, button});
    syncButton(button, action);
    connect(button, &QPushButton::clicked, this, [this, button, command = QPointer<QAction>(action)] {
        const QPointer<FluentCommandBar> bar(this);
        command->trigger();
        if (bar && command)
            syncButton(button, command);
    });
    connect(action, &QAction::changed, this, [this, button, action] {
        syncButton(button, action);
        arrange();
    });
    connect(action, &QObject::destroyed, this, [this, button] {
        layout_->removeWidget(button);
        button->hide();
        button->deleteLater();
        for (int i = 0; i < primary_.size(); ++i) {
            if (primary_.at(i).button == button) {
                primary_.removeAt(i);
                break;
            }
        }
        arrange();
    });
    arrange();
}

QAction* FluentCommandBar::addOverflowAction(const QString& text, const QString& iconName)
{
    auto* action = new QAction(text, this);
    FluentMenu::setIconName(action, iconName);
    addOverflowAction(action);
    return action;
}

void FluentCommandBar::addOverflowAction(QAction* action)
{
    if (!action || actions().contains(action))
        return;
    QWidget::addAction(action);
    secondary_.append(action);
    connect(action, &QAction::changed, this, &FluentCommandBar::arrange);
    connect(action, &QObject::destroyed, this, &FluentCommandBar::arrange);
    arrange();
}

void FluentCommandBar::syncButton(FluentButton* button, const QAction* action)
{
    button->setText(action->text());
    button->setIcon(action->icon());
    button->setIconName(action->property("fluentIconName").toString());
    button->setCheckable(action->isCheckable());
    button->setChecked(action->isChecked());
    button->setEnabled(action->isEnabled() && !action->isSeparator());
    button->setToolTip(action->toolTip());
}

void FluentCommandBar::arrange()
{
    const auto margins = layout_->contentsMargins();
    const int gap = layout_->spacing();
    const int available = width() - margins.left() - margins.right();
    bool hasSecondary = false;
    int required = 0;
    for (const auto& action : secondary_)
        hasSecondary |= action && action->isVisible();
    for (const auto& row : primary_) {
        if (row.action && row.action->isVisible())
            required += row.button->sizeHint().width() + gap;
    }

    const bool needsOverflow = hasSecondary || required > available;
    int remaining = available - (needsOverflow ? more_->sizeHint().width() + gap : 0);
    bool hasOverflow = false;
    QList<QAction*> desired;
    for (const auto& row : primary_) {
        const bool visible = row.action && row.action->isVisible();
        const int size = row.button->sizeHint().width() + gap;
        const bool fits = visible && size <= remaining;
        row.button->setVisible(fits);
        if (fits)
            remaining -= size;
        else if (visible) {
            hasOverflow = true;
            desired.append(row.action.data());
            remaining = 0;
        }
    }
    for (const auto& action : secondary_) {
        if (action && action->isVisible())
            desired.append(action.data());
    }
    const auto current = overflow_->actions();
    if (!std::equal(current.cbegin(), current.cend(), desired.cbegin(), desired.cend())) {
        for (auto* action : current)
            overflow_->removeAction(action);
        for (auto* action : qAsConst(desired))
            overflow_->addAction(action);
    }
    more_->setVisible(hasSecondary || hasOverflow);
    if (more_->isHidden())
        overflow_->hide();
}

void FluentCommandBar::setControlSize(FluentSize size)
{
    if (size_ == size)
        return;
    size_ = size;
    more_->setControlSize(size);
    for (const auto& row : primary_)
        row.button->setControlSize(size);
    arrange();
    updateGeometry();
    emit controlSizeChanged(size);
}

QSize FluentCommandBar::minimumSizeHint() const
{
    const int edges = 2 * space(S::Xs);
    return more_->sizeHint() + QSize(edges, edges);
}

void FluentCommandBar::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    arrange();
}

void FluentCommandBar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    Draw::roundedRect(p, rect(), controlRadius(), color(C::NeutralBackground1), color(C::NeutralStroke2));
}

}} // namespace vizkit::fluent
