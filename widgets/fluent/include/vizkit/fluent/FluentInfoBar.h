#pragma once

#include <QWidget>

class QHBoxLayout;

namespace vizkit { namespace fluent {

class FluentButton;
class FluentLabel;

class FluentInfoBar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(Severity severity READ severity WRITE setSeverity NOTIFY severityChanged)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString message READ message WRITE setMessage NOTIFY messageChanged)
    Q_PROPERTY(bool closable READ isClosable WRITE setClosable NOTIFY closableChanged)
    Q_PROPERTY(bool open READ isOpen WRITE setOpen NOTIFY openChanged)
public:
    enum class Severity { Info, Success, Warning, Error };
    Q_ENUM(Severity)

    explicit FluentInfoBar(QWidget* parent = nullptr);
    Severity severity() const { return severity_; }
    void setSeverity(Severity severity);
    QString title() const;
    void setTitle(const QString& title);
    QString message() const;
    void setMessage(const QString& message);
    bool isClosable() const;
    void setClosable(bool closable);
    bool isOpen() const { return open_; }
    void setOpen(bool open);
    void addActionWidget(QWidget* widget);

public slots:
    void dismiss();

signals:
    void severityChanged(Severity severity);
    void titleChanged(const QString& title);
    void messageChanged(const QString& message);
    void closableChanged(bool closable);
    void openChanged(bool open);
    void dismissed();

protected:
    void paintEvent(QPaintEvent* event) override;
    void setFloating(bool floating);

private:
    void updateDescription();
    QHBoxLayout* layout_;
    FluentLabel* title_;
    FluentLabel* message_;
    FluentButton* close_;
    Severity severity_ = Severity::Info;
    bool open_ = true;
    bool floating_ = false;
};

}} // namespace vizkit::fluent
