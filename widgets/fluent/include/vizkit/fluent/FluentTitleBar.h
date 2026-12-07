#pragma once

#include <QIcon>
#include <QPointer>
#include <QWidget>

class QAbstractButton;
class QHBoxLayout;

namespace vizkit { namespace fluent {

class FluentFramelessWindow;

class FluentTitleBar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(bool windowButtonsVisible READ windowButtonsVisible WRITE setWindowButtonsVisible)

public:
    explicit FluentTitleBar(QWidget* parent = nullptr);

    QString title() const { return title_; }
    void setTitle(const QString& title);
    QIcon icon() const { return icon_; }
    void setIcon(const QIcon& icon);

    // Takes ownership. Replacing the center widget schedules the old one for deletion.
    QWidget* centerWidget() const { return center_.data(); }
    void setCenterWidget(QWidget* widget);
    void addTrailingWidget(QWidget* widget);

    // With no target, the buttons only emit requests.
    QWidget* targetWindow() const { return target_.data(); }
    void setTargetWindow(QWidget* window);
    bool windowButtonsVisible() const { return buttonsVisible_; }
    void setWindowButtonsVisible(bool visible);
    QAbstractButton* minimizeButton() const;
    QAbstractButton* maximizeButton() const;
    QAbstractButton* closeButton() const;

signals:
    void titleChanged(const QString& title);
    void minimizeRequested();
    void maximizeRequested();
    void closeRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    friend class FluentFramelessWindow;
    class CaptionButton;

    bool isCaptionPoint(const QPoint& point) const;
    bool isTargetActive() const;
    void syncWindowState();
    void toggleMaximize();
    void setNativeMaximizeState(bool hovered, bool pressed);

    QWidget* leading_;
    QHBoxLayout* trailing_;
    CaptionButton* minimize_;
    CaptionButton* maximize_;
    CaptionButton* close_;
    QPointer<QWidget> center_;
    QPointer<QWidget> target_;
    QString title_;
    QIcon icon_;
    bool buttonsVisible_ = true;
};

}} // namespace vizkit::fluent
