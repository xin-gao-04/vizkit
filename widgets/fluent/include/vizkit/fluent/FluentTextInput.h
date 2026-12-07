#pragma once

#include <vizkit/fluent/FluentTokens.h>
#include <QLineEdit>
#include <QPointer>

namespace vizkit { namespace fluent {

class FluentButton;
class FluentControl;

class FluentTextInput : public QLineEdit
{
    Q_OBJECT
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(FluentFieldAppearance appearance READ appearance WRITE setAppearance NOTIFY appearanceChanged)
    Q_PROPERTY(FluentValidation validation READ validation WRITE setValidation NOTIFY validationChanged)
    Q_PROPERTY(QWidget* contentBefore READ contentBefore WRITE setContentBefore NOTIFY contentBeforeChanged)
    Q_PROPERTY(QWidget* contentAfter READ contentAfter WRITE setContentAfter NOTIFY contentAfterChanged)
    Q_PROPERTY(bool clearButtonEnabled READ isClearButtonEnabled WRITE setClearButtonEnabled
               NOTIFY clearButtonEnabledChanged)

public:
    explicit FluentTextInput(QWidget* parent = nullptr);
    explicit FluentTextInput(const QString& text, QWidget* parent = nullptr);
    ~FluentTextInput() override;
    FluentSize controlSize() const { return size_; }
    void setControlSize(FluentSize size);
    FluentFieldAppearance appearance() const { return appearance_; }
    void setAppearance(FluentFieldAppearance appearance);
    FluentValidation validation() const { return validation_; }
    void setValidation(FluentValidation validation);
    QWidget* contentBefore() const { return before_; }
    QWidget* contentAfter() const { return after_; }
    void setContentBefore(QWidget* widget);
    void setContentAfter(QWidget* widget);
    bool isClearButtonEnabled() const { return clearEnabled_; }
    void setClearButtonEnabled(bool enabled);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void controlSizeChanged(FluentSize size);
    void appearanceChanged(FluentFieldAppearance appearance);
    void validationChanged(FluentValidation validation);
    void contentBeforeChanged(QWidget* widget);
    void contentAfterChanged(QWidget* widget);
    void clearButtonEnabledChanged(bool enabled);

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    FluentButton* makeActionButton(const QString& icon, const QString& accessibleName);

private:
    void replaceContent(QPointer<QWidget>& slot, QWidget* widget);
    void placeContent();
    int sideWidth(QWidget* widget) const;

    FluentControl* control_;
    FluentSize size_ = FluentSize::Medium;
    FluentFieldAppearance appearance_ = FluentFieldAppearance::Outline;
    FluentValidation validation_ = FluentValidation::None;
    QPointer<QWidget> before_;
    QPointer<QWidget> after_;
    FluentButton* clear_;
    bool clearEnabled_ = false;
};

}} // namespace vizkit::fluent
