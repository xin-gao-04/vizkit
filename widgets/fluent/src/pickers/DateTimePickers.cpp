#include <vizkit/fluent/FluentDatePicker.h>
#include <vizkit/fluent/FluentTimePicker.h>
#include <vizkit/fluent/FluentButton.h>
#include <vizkit/fluent/FluentCalendar.h>
#include <vizkit/fluent/FluentIcons.h>
#include <vizkit/fluent/FluentLabel.h>
#include <vizkit/fluent/FluentPopupSurface.h>
#include <vizkit/fluent/FluentSpinBox.h>

#include "../controls/ControlPainting.h"
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QVBoxLayout>

namespace vizkit { namespace fluent {
using namespace detail;
namespace {

bool popupKey(const QKeyEvent* event)
{
    return event->key() == Qt::Key_F4 ||
           (event->key() == Qt::Key_Down && event->modifiers().testFlag(Qt::AltModifier));
}

FluentButton* disclosure(FluentTextInput* editor, FluentIcons::Id icon, const QString& name)
{
    auto* button = new FluentButton(editor);
    button->setFocusPolicy(Qt::NoFocus);
    button->setControlSize(FluentSize::Small);
    button->setAppearance(FluentButton::Appearance::Subtle);
    button->setIconName(FluentIcons::name(icon));
    button->setAccessibleName(name);
    button->setToolTip(name);
    editor->setContentAfter(button);
    return button;
}

QVBoxLayout* popupLayout(FluentPopupSurface* popup)
{
    auto* layout = new QVBoxLayout(popup);
    const int pad = space(S::Xs);
    layout->setContentsMargins(pad, pad, pad, pad);
    return layout;
}

class PopupCalendar final : public FluentCalendar
{
public:
    explicit PopupCalendar(QWidget* parent) : FluentCalendar(parent) {}

protected:
    void paintEvent(QPaintEvent*) override {}
};

} // namespace

FluentDatePicker::FluentDatePicker(QWidget* parent)
    : FluentTextInput(parent), popup_(new FluentPopupSurface(this)), calendar_(new PopupCalendar(popup_))
{
    setAccessibleName(tr("Date"));
    setAccessibleDescription(tr("Enter a date or press Alt+Down to open the calendar."));
    setPlaceholderText(format());
    auto* button = disclosure(this, FluentIcons::Id::Calendar, tr("Open calendar"));
    popupLayout(popup_)->addWidget(calendar_);
    connect(button, &QPushButton::clicked, this, &FluentDatePicker::showPopup);
    connect(this, &QLineEdit::editingFinished, this, &FluentDatePicker::commit);
    connect(calendar_, &FluentCalendar::dateActivated, this, [this](const QDate& date) {
        popup_->hide();
        setDate(date);
        setFocus(Qt::PopupFocusReason);
        emit dateActivated(date);
    });
}

QString FluentDatePicker::format() const
{
    return locale().dateFormat(QLocale::ShortFormat).replace(
        QRegularExpression(QStringLiteral("(?<!y)yy(?!y)")), QStringLiteral("yyyy"));
}

void FluentDatePicker::setDate(const QDate& date)
{
    if (date.isValid() && (date < calendar_->minimumDate() || date > calendar_->maximumDate()))
        return;
    const bool changed = date != date_;
    date_ = date;
    if (calendar_->selectedDate() != date)
        calendar_->setSelectedDate(date);
    setValidation(FluentValidation::None);
    refreshText();
    if (changed)
        emit dateChanged(date_);
}

void FluentDatePicker::setDateRange(const QDate& first, const QDate& last)
{
    calendar_->setDateRange(first, last);
    if (date_.isValid() && (date_ < calendar_->minimumDate() || date_ > calendar_->maximumDate()))
        setDate(QDate());
}

void FluentDatePicker::refreshText()
{
    setText(date_.isValid() ? locale().toString(date_, format()) : QString());
}

void FluentDatePicker::commit()
{
    const auto input = text().trimmed();
    if (input.isEmpty()) {
        setDate(QDate());
        return;
    }
    auto parsed = locale().toDate(input, format());
    if (!parsed.isValid())
        parsed = QDate::fromString(input, Qt::ISODate);
    if (!parsed.isValid() || parsed < calendar_->minimumDate() || parsed > calendar_->maximumDate()) {
        setValidation(FluentValidation::Error);
        return;
    }
    setDate(parsed);
}

void FluentDatePicker::showPopup()
{
    if (popup_->isVisible()) {
        popup_->hide();
        setFocus(Qt::PopupFocusReason);
        return;
    }
    if (!isEnabled() || isReadOnly() || !isVisible())
        return;
    commit();
    calendar_->setSelectedDate(date_);
    calendar_->setDisplayedMonth(date_.isValid() ? date_ : QDate::currentDate());
    popup_->openBelow(this);
    popup_->activateWindow();
    calendar_->setFocus(Qt::TabFocusReason);
}

void FluentDatePicker::keyPressEvent(QKeyEvent* event)
{
    if (popupKey(event)) {
        showPopup();
        event->accept();
        return;
    }
    FluentTextInput::keyPressEvent(event);
}

void FluentDatePicker::changeEvent(QEvent* event)
{
    FluentTextInput::changeEvent(event);
    if (event->type() == QEvent::LocaleChange) {
        calendar_->setLocale(locale());
        setPlaceholderText(format());
        if (date_.isValid())
            refreshText();
    }
}

FluentTimePicker::FluentTimePicker(QWidget* parent)
    : FluentTextInput(parent), popup_(new FluentPopupSurface(this)), hours_(new FluentSpinBox(popup_)),
      minutes_(new FluentSpinBox(popup_))
{
    setAccessibleName(tr("Time"));
    setAccessibleDescription(tr("Enter a time or press Alt+Down to open the time picker."));
    setPlaceholderText(locale().timeFormat(QLocale::ShortFormat));
    auto* button = disclosure(this, FluentIcons::Id::Clock, tr("Choose time"));
    connect(button, &QPushButton::clicked, this, &FluentTimePicker::showPopup);
    connect(this, &QLineEdit::editingFinished, this, &FluentTimePicker::commit);
    auto* body = popupLayout(popup_);
    const int pad = space(S::M);
    body->setContentsMargins(pad, pad, pad, pad);
    auto* heading = new FluentLabel(tr("24-hour time"));
    heading->setTextStyle(FluentTextStyle::Body1Strong);
    body->addWidget(heading);
    auto* fields = new QHBoxLayout;
    for (auto* edit : {hours_, minutes_}) {
        const bool hour = edit == hours_;
        const auto label = hour ? tr("Hour") : tr("Minute");
        edit->setRange(0, hour ? 23 : 59);
        edit->setAccessibleName(label);
        edit->installEventFilter(this);
        if (auto* line = edit->findChild<QLineEdit*>())
            line->installEventFilter(this);
        auto* column = new QVBoxLayout;
        column->addWidget(new FluentLabel(label));
        column->addWidget(edit);
        fields->addLayout(column);
    }
    body->addLayout(fields);
    auto* apply = new FluentButton(tr("Apply"));
    apply->setAppearance(FluentButton::Appearance::Primary);
    body->addWidget(apply, 0, Qt::AlignTrailing);
    connect(apply, &QPushButton::clicked, this, &FluentTimePicker::acceptPopup);
}

void FluentTimePicker::setTime(const QTime& time)
{
    const auto minute = time.isValid() ? QTime(time.hour(), time.minute()) : QTime();
    const bool changed = time_ != minute;
    time_ = minute;
    setValidation(FluentValidation::None);
    refreshText();
    if (changed)
        emit timeChanged(time_);
}

void FluentTimePicker::refreshText()
{
    setText(time_.isValid() ? locale().toString(time_, QLocale::ShortFormat) : QString());
}

void FluentTimePicker::commit()
{
    const auto input = text().trimmed();
    if (input.isEmpty()) {
        setTime(QTime());
        return;
    }
    auto parsed = locale().toTime(input, QLocale::ShortFormat);
    if (!parsed.isValid())
        parsed = QTime::fromString(input, QStringLiteral("H:mm"));
    if (parsed.isValid())
        setTime(parsed);
    else
        setValidation(FluentValidation::Error);
}

void FluentTimePicker::showPopup()
{
    if (popup_->isVisible()) {
        popup_->hide();
        setFocus(Qt::PopupFocusReason);
        return;
    }
    if (!isEnabled() || isReadOnly() || !isVisible())
        return;
    commit();
    const auto time = time_.isValid() ? time_ : QTime::currentTime();
    hours_->setValue(time.hour());
    minutes_->setValue(time.minute());
    popup_->openBelow(this);
    popup_->activateWindow();
    hours_->setFocus(Qt::TabFocusReason);
}

void FluentTimePicker::acceptPopup()
{
    hours_->interpretText();
    minutes_->interpretText();
    popup_->hide();
    setTime(QTime(hours_->value(), minutes_->value()));
    setFocus(Qt::PopupFocusReason);
    emit timeActivated(time_);
}

bool FluentTimePicker::eventFilter(QObject* watched, QEvent* event)
{
    if (popup_->isVisible() && event->type() == QEvent::KeyPress) {
        const auto key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            acceptPopup();
            return true;
        }
    }
    return FluentTextInput::eventFilter(watched, event);
}

void FluentTimePicker::keyPressEvent(QKeyEvent* event)
{
    if (popupKey(event)) {
        showPopup();
        event->accept();
        return;
    }
    FluentTextInput::keyPressEvent(event);
}

void FluentTimePicker::changeEvent(QEvent* event)
{
    FluentTextInput::changeEvent(event);
    if (event->type() == QEvent::LocaleChange) {
        setPlaceholderText(locale().timeFormat(QLocale::ShortFormat));
        if (time_.isValid())
            refreshText();
    }
}

}} // namespace vizkit::fluent
