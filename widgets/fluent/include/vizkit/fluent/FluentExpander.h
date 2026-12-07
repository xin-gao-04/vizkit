#pragma once

#include <QPointer>
#include <QWidget>

namespace vizkit { namespace fluent {

class FluentAnimation;
class FluentButton;

class FluentExpander : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(bool expanded READ isExpanded WRITE setExpanded NOTIFY expandedChanged)
public:
    explicit FluentExpander(QWidget* parent = nullptr);
    QString title() const;
    void setTitle(const QString& title);
    bool isExpanded() const { return expanded_; }
    void setExpanded(bool expanded);
    QWidget* contentWidget() const { return content_; }
    void setContentWidget(QWidget* widget);

signals:
    void titleChanged(const QString& title);
    void expandedChanged(bool expanded);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void reveal(qreal progress);
    FluentButton* toggle_;
    QWidget* clip_;
    QPointer<QWidget> content_;
    FluentAnimation* motion_;
    qreal progress_ = 0;
    bool expanded_ = false;
};

}} // namespace vizkit::fluent
