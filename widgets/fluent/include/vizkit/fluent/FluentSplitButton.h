#pragma once

#include <vizkit/fluent/FluentButton.h>
#include <QMenu>
#include <QPointer>

namespace vizkit { namespace fluent {

class FluentSplitButton : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(QMenu* menu READ menu WRITE setMenu NOTIFY menuChanged)
    Q_PROPERTY(FluentSize controlSize READ controlSize WRITE setControlSize NOTIFY controlSizeChanged)
    Q_PROPERTY(FluentButton::Appearance appearance READ appearance WRITE setAppearance NOTIFY appearanceChanged)
    Q_PROPERTY(QString iconName READ iconName WRITE setIconName NOTIFY iconNameChanged)

public:
    explicit FluentSplitButton(QWidget* parent = nullptr);
    explicit FluentSplitButton(const QString& text, QWidget* parent = nullptr);
    FluentButton* primaryButton() const { return primary_; }
    QString text() const;
    void setText(const QString& text);
    QMenu* menu() const;
    void setMenu(QMenu* menu);
    FluentSize controlSize() const;
    void setControlSize(FluentSize size);
    FluentButton::Appearance appearance() const;
    void setAppearance(FluentButton::Appearance appearance);
    QString iconName() const;
    void setIconName(const QString& name);

public slots:
    void showMenu();

signals:
    void clicked();
    void textChanged(const QString& text);
    void menuChanged(QMenu* menu);
    void controlSizeChanged(FluentSize size);
    void appearanceChanged(FluentButton::Appearance appearance);
    void iconNameChanged(const QString& name);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    FluentButton* primary_;
    FluentButton* disclosure_;
    QPointer<QMenu> menu_;
    QMetaObject::Connection menuDestroyed_;
};

}} // namespace vizkit::fluent
