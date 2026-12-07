#pragma once

#include <QList>
#include <QPointer>
#include <QWidget>

namespace vizkit { namespace fluent {

class FluentTitleBar;

// Pair with a top-level QWidget and forward its nativeEvent override to this helper.
class FluentFramelessWindow : public QObject
{
    Q_OBJECT

public:
    enum class HitTest {
        Client, Caption, MaximizeButton, Left, Top, Right, Bottom, TopLeft, TopRight, BottomLeft, BottomRight
    };
    Q_ENUM(HitTest)

    FluentFramelessWindow(QWidget* window, FluentTitleBar* titleBar);

    bool isEnabled() const { return enabled_; }
    void setEnabled(bool enabled);
    bool isActive() const;
    bool nativeEvent(const QByteArray& eventType, void* message, long* result);

    // Coordinates are physical pixels relative to the outer window. titleArea is
    // the result under the cursor before applying the DPI-scaled resize border.
    static HitTest hitTest(const QPoint& point, const QSize& windowSize, unsigned dpi, bool maximized,
                           HitTest titleArea = HitTest::Client);

    // Point in the top-level widget's client coordinates, in Qt logical pixels.
    HitTest titleHitTest(const QPoint& clientPoint) const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool hasAttachedTitleBar() const;
    void watchTitleBarParents();
    void syncTitleBar();
    void syncFrame();

    QPointer<QWidget> window_;
    QPointer<FluentTitleBar> titleBar_;
    QList<QPointer<QWidget>> titleBarParents_;
    bool enabled_ = true;
#ifdef Q_OS_WIN
    WId nativeId_ = 0;
    long addedStyles_ = 0;
    bool maximizeHovered_ = false;
    bool maximizePressed_ = false;
#endif
};

}} // namespace vizkit::fluent
