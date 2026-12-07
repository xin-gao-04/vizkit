#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QLabel>

namespace vizkit { namespace fluent {

class FluentLabel : public QLabel
{
    Q_OBJECT
    Q_PROPERTY(FluentTextStyle textStyle READ textStyle WRITE setTextStyle NOTIFY textStyleChanged)
    Q_PROPERTY(Tone tone READ tone WRITE setTone NOTIFY toneChanged)

public:
    enum class Tone { Default, Secondary, Muted, Brand };
    Q_ENUM(Tone)

    explicit FluentLabel(QWidget* parent = nullptr);
    explicit FluentLabel(const QString& text, QWidget* parent = nullptr);
    FluentTextStyle textStyle() const { return style_; }
    void setTextStyle(FluentTextStyle style);
    Tone tone() const { return tone_; }
    void setTone(Tone tone);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void textStyleChanged(FluentTextStyle style);
    void toneChanged(Tone tone);

private:
    void applyPalette();
    FluentTextStyle style_ = FluentTextStyle::Body1;
    Tone tone_ = Tone::Default;
};

}} // namespace vizkit::fluent
