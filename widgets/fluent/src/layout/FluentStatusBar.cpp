#include <vizkit/fluent/FluentStatusBar.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentProgressBar.h>

#include "../controls/StatusColors.h"
#include <QHBoxLayout>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

FluentLabel* statusLabel(const QString& text)
{
    auto* label = new FluentLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setTextStyle(FluentTextStyle::Caption1);
    label->setTone(FluentLabel::Tone::Secondary);
    return label;
}

} // namespace

FluentStatusBar::FluentStatusBar(QWidget* parent)
    : QWidget(parent), left_(new QHBoxLayout), right_(new QHBoxLayout),
      message_(new QLabel(this)), progress_(new FluentProgressBar(this))
{
    qRegisterMetaType<ProgressMode>();
    setAccessibleName(tr("Status bar"));
    setMinimumHeight(T::controlHeight(FluentSize::Medium));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    const int padding = space(S::M);
    const int inset = space(S::Xxs);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(padding, inset, padding, inset);
    row->setSpacing(padding);
    left_->setSpacing(padding);
    right_->setSpacing(padding);
    row->addLayout(left_);
    row->addWidget(message_, 1, Qt::AlignVCenter);
    row->addWidget(progress_, 0, Qt::AlignVCenter);
    row->addLayout(right_);

    message_->setTextFormat(Qt::PlainText);
    message_->setFont(T::font(FluentTextStyle::Caption1));
    message_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    progress_->setAccessibleName(tr("Progress"));
    progress_->setControlSize(FluentSize::Small);
    progress_->setFixedWidth(T::minimumFieldWidth());
    progress_->hide();
    messageTimer_.setSingleShot(true);
    connect(&messageTimer_, &QTimer::timeout, this, &FluentStatusBar::clearMessage);
    connect(&FluentTheme::instance(), &FluentTheme::themeChanged, this, &FluentStatusBar::applyTheme);
    applyTheme();
}

void FluentStatusBar::addLeftItem(QWidget* item)
{
    if (item)
        left_->addWidget(item, 0, Qt::AlignVCenter);
}

void FluentStatusBar::addRightItem(QWidget* item)
{
    if (item)
        right_->addWidget(item, 0, Qt::AlignVCenter);
}

FluentLabel* FluentStatusBar::addLeftItem(const QString& text)
{
    auto* label = statusLabel(text);
    addLeftItem(label);
    return label;
}

FluentLabel* FluentStatusBar::addRightItem(const QString& text)
{
    auto* label = statusLabel(text);
    addRightItem(label);
    return label;
}

QString FluentStatusBar::currentMessage() const { return message_->text(); }

void FluentStatusBar::showMessage(const QString& text, int timeoutMs, FluentStatus status)
{
    messageTimer_.stop();
    if (!text.isEmpty() && timeoutMs > 0)
        messageTimer_.start(timeoutMs);
    if (messageStatus_ != status) {
        messageStatus_ = status;
        applyTheme();
    }
    if (currentMessage() != text) {
        message_->setText(text);
        emit messageChanged(text);
    }
}

void FluentStatusBar::clearMessage() { showMessage(QString()); }

FluentStatusBar::ProgressMode FluentStatusBar::progressMode() const
{
    if (progress_->isHidden())
        return ProgressMode::Hidden;
    return progress_->isIndeterminate() ? ProgressMode::Indeterminate : ProgressMode::Determinate;
}

void FluentStatusBar::setProgressMode(ProgressMode mode)
{
    if (progressMode() == mode)
        return;
    progress_->setIndeterminate(mode == ProgressMode::Indeterminate);
    progress_->setVisible(mode != ProgressMode::Hidden);
    emit progressModeChanged(mode);
}

void FluentStatusBar::applyTheme()
{
    auto palette = tokens().widgetPalette();
    setPalette(palette);
    palette.setColor(QPalette::WindowText, color(statusInk(messageStatus_)));
    message_->setPalette(palette);
    update();
}

void FluentStatusBar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), color(C::NeutralBackground2));
    p.fillRect(0, 0, width(), T::stroke(FluentStroke::Thin), color(C::NeutralStroke2));
}

}} // namespace vizkit::fluent
