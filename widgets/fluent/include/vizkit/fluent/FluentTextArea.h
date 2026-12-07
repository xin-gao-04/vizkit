#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QPlainTextEdit>

namespace vizkit { namespace fluent {

class FluentControl;

class FluentTextArea : public QPlainTextEdit
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(FluentFieldAppearance appearance READ appearance WRITE setAppearance NOTIFY appearanceChanged)
    Q_PROPERTY(FluentValidation validation READ validation WRITE setValidation NOTIFY validationChanged)

public:
    explicit FluentTextArea(QWidget* parent = nullptr);
    explicit FluentTextArea(const QString& text, QWidget* parent = nullptr);
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    FluentFieldAppearance appearance() const { return appearance_; }
    void setAppearance(FluentFieldAppearance appearance);
    FluentValidation validation() const { return validation_; }
    void setValidation(FluentValidation validation);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void controlSizeChanged(FluentSize size);
    void appearanceChanged(FluentFieldAppearance appearance);
    void validationChanged(FluentValidation validation);

protected:
    bool event(QEvent* event) override;

private:
    void applyMetrics();

    FluentControl* control_;
    FluentSize size_ = FluentSize::Medium;
    FluentFieldAppearance appearance_ = FluentFieldAppearance::Outline;
    FluentValidation validation_ = FluentValidation::None;
};

}} // namespace vizkit::fluent
