#pragma once

#include <QDialog>
#include <QPointer>

class QVBoxLayout;

namespace vizkit { namespace fluent {

class FluentButton;
class FluentLabel;

class FluentDialog : public QDialog
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)

public:
    enum Result { Secondary = 2 };
    Q_ENUM(Result)
    explicit FluentDialog(QWidget* parent = nullptr);
    ~FluentDialog() override;
    QString title() const;
    void setTitle(const QString& title);
    QWidget* contentWidget() const { return content_; }
    void setContentWidget(QWidget* widget);
    FluentButton* primaryButton() const { return primary_; }
    FluentButton* secondaryButton() const { return secondary_; }
    FluentButton* closeButton() const { return close_; }
    void setPrimaryText(const QString& text);
    void setSecondaryText(const QString& text);
    void setCloseText(const QString& text);

signals:
    void titleChanged(const QString& title);

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QVBoxLayout* body_;
    FluentLabel* title_;
    FluentButton* primary_;
    FluentButton* secondary_;
    FluentButton* close_;
    QPointer<QWidget> content_;
    QPointer<QWidget> owner_;
    QPointer<QWidget> scrim_;
    QPointer<QWidget> previousFocus_;
};

}} // namespace vizkit::fluent
