#include <vizkit/fluent/FluentFramelessWindow.h>
#include <vizkit/fluent/FluentTitleBar.h>

#include "WindowChromeMetrics.h"
#include <QAbstractButton>
#include <QEvent>
#include <QGuiApplication>
#include <QTimer>
#include <QWindow>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <dwmapi.h>
#include <windowsx.h>
#endif

namespace vizkit { namespace fluent {
namespace {

using Hit = FluentFramelessWindow::HitTest;
constexpr int defaultBorder = 8; // Standard Windows resize thickness at 96 DPI.
constexpr unsigned baseDpi = 96;

Hit hitTestWithBorder(const QPoint& point, const QSize& size, const QSize& border, bool maximized, Hit titleArea)
{
    if (!QRect(QPoint(), size).contains(point))
        return Hit::Client;
    if (!maximized) {
        const bool left = point.x() < border.width();
        const bool right = point.x() >= size.width() - border.width();
        if (point.y() < border.height())
            return left ? Hit::TopLeft : right ? Hit::TopRight : Hit::Top;
        if (point.y() >= size.height() - border.height())
            return left ? Hit::BottomLeft : right ? Hit::BottomRight : Hit::Bottom;
        if (left || right)
            return left ? Hit::Left : Hit::Right;
    }
    return titleArea;
}

#ifdef Q_OS_WIN

constexpr LONG_PTR frameStyles = WS_THICKFRAME | WS_CAPTION | WS_MAXIMIZEBOX | WS_MINIMIZEBOX;

unsigned systemDpi()
{
    using DpiForSystem = UINT (WINAPI*)();
    static const auto getDpi = reinterpret_cast<DpiForSystem>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem"));
    if (getDpi)
        return getDpi();
    const HDC screen = GetDC(nullptr);
    if (!screen)
        return baseDpi;
    const int dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(nullptr, screen);
    return dpi > 0 ? unsigned(dpi) : baseDpi;
}

QSize resizeBorder(HWND window, qreal qtScale)
{
    using DpiForWindow = UINT (WINAPI*)(HWND);
    using MetricsForDpi = int (WINAPI*)(int, UINT);
    static const auto user32 = GetModuleHandleW(L"user32.dll");
    static const auto getDpi = reinterpret_cast<DpiForWindow>(GetProcAddress(user32, "GetDpiForWindow"));
    static const auto getMetric = reinterpret_cast<MetricsForDpi>(GetProcAddress(user32, "GetSystemMetricsForDpi"));
    UINT dpi = getDpi ? getDpi(window) : 0;
    if (!dpi)
        dpi = UINT(qRound(qtScale * baseDpi));
    if (getMetric) {
        const int padding = getMetric(SM_CXPADDEDBORDER, dpi);
        return {getMetric(SM_CXSIZEFRAME, dpi) + padding, getMetric(SM_CYSIZEFRAME, dpi) + padding};
    }
    const int padding = GetSystemMetrics(SM_CXPADDEDBORDER);
    const QSize border(GetSystemMetrics(SM_CXSIZEFRAME) + padding, GetSystemMetrics(SM_CYSIZEFRAME) + padding);
    return detail::scaleResizeBorder(border, systemDpi(), dpi);
}

long nativeHit(Hit hit)
{
    switch (hit) {
    case Hit::Client: return HTCLIENT;
    case Hit::Caption: return HTCAPTION;
    case Hit::MaximizeButton: return HTMAXBUTTON;
    case Hit::Left: return HTLEFT;
    case Hit::Top: return HTTOP;
    case Hit::Right: return HTRIGHT;
    case Hit::Bottom: return HTBOTTOM;
    case Hit::TopLeft: return HTTOPLEFT;
    case Hit::TopRight: return HTTOPRIGHT;
    case Hit::BottomLeft: return HTBOTTOMLEFT;
    case Hit::BottomRight: return HTBOTTOMRIGHT;
    }
    return HTCLIENT;
}

void updateShadow(HWND window, bool enabled)
{
    // Keeping a small DWM frame gives the captionless window its system shadow.
    const MARGINS margins{0, 0, enabled && !IsZoomed(window) ? 1 : 0, 0};
    DwmExtendFrameIntoClientArea(window, &margins);
}

void insetMaximizedClient(RECT& client, const QSize& border)
{
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfoW(MonitorFromRect(&client, MONITOR_DEFAULTTONEAREST), &monitor)) {
        RECT visible;
        if (IntersectRect(&visible, &client, &monitor.rcWork)) {
            client = visible;
            return;
        }
    }
    InflateRect(&client, -border.width(), -border.height());
}

#endif

} // namespace

FluentFramelessWindow::FluentFramelessWindow(QWidget* window, FluentTitleBar* titleBar)
    : QObject(window), window_(window), titleBar_(titleBar)
{
    if (window_)
        window_->installEventFilter(this);
    if (titleBar_) {
        watchTitleBarParents();
        connect(titleBar_, &QObject::destroyed, this, [this] {
            titleBar_.clear();
            watchTitleBarParents();
            QTimer::singleShot(0, this, &FluentFramelessWindow::syncFrame);
        });
    }
    syncTitleBar();
    // SetWindowPos sends WM_NCCALCSIZE synchronously. Let the host store the
    // helper for nativeEvent forwarding before refreshing an existing HWND.
    QTimer::singleShot(0, this, &FluentFramelessWindow::syncFrame);
}

bool FluentFramelessWindow::hasAttachedTitleBar() const
{
    return window_ && titleBar_ && titleBar_->window() == window_;
}

void FluentFramelessWindow::watchTitleBarParents()
{
    for (const auto& parent : titleBarParents_) {
        if (parent)
            parent->removeEventFilter(this);
    }
    titleBarParents_.clear();
    for (auto* widget = static_cast<QWidget*>(titleBar_.data()); widget && widget != window_;
         widget = widget->parentWidget()) {
        widget->installEventFilter(this);
        titleBarParents_.append(widget);
    }
}

void FluentFramelessWindow::syncTitleBar()
{
    if (!titleBar_)
        return;
    if (hasAttachedTitleBar())
        titleBar_->setTargetWindow(window_.data());
    else if (titleBar_->targetWindow() == window_)
        titleBar_->setTargetWindow(nullptr);
    titleBar_->setWindowButtonsVisible(isActive());
}

bool FluentFramelessWindow::isActive() const
{
#ifdef Q_OS_WIN
    return enabled_ && hasAttachedTitleBar() && window_->isWindow() && !(window_->windowFlags() & Qt::FramelessWindowHint) &&
           QGuiApplication::platformName() == QLatin1String("windows");
#else
    return false;
#endif
}

void FluentFramelessWindow::setEnabled(bool enabled)
{
    if (enabled_ == enabled)
        return;
    enabled_ = enabled;
    syncTitleBar();
    syncFrame();
}

FluentFramelessWindow::HitTest FluentFramelessWindow::hitTest(const QPoint& point, const QSize& windowSize,
                                                             unsigned dpi, bool maximized, HitTest titleArea)
{
    const auto border = detail::scaleResizeBorder(QSize(defaultBorder, defaultBorder), baseDpi, dpi);
    return hitTestWithBorder(point, windowSize, border, maximized, titleArea);
}

FluentFramelessWindow::HitTest FluentFramelessWindow::titleHitTest(const QPoint& clientPoint) const
{
    if (!hasAttachedTitleBar() || !titleBar_->isVisible())
        return Hit::Client;
    const auto local = titleBar_->mapFrom(window_.data(), clientPoint);
    const auto* button = titleBar_->maximizeButton();
    if (button->isVisible() && button->isEnabled() && titleBar_->childAt(local) == button)
        return Hit::MaximizeButton;
    return titleBar_->isCaptionPoint(local) ? Hit::Caption : Hit::Client;
}

bool FluentFramelessWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::ParentChange) {
        watchTitleBarParents();
        syncTitleBar();
        syncFrame();
    } else if (watched == window_) {
        switch (event->type()) {
        case QEvent::Show:
        case QEvent::WinIdChange:
            syncTitleBar();
            syncFrame();
            break;
#ifdef Q_OS_WIN
        case QEvent::WindowStateChange:
            if (nativeId_ && isActive())
                updateShadow(reinterpret_cast<HWND>(nativeId_), true);
            break;
#endif
        default:
            break;
        }
    }
    return QObject::eventFilter(watched, event);
}

void FluentFramelessWindow::syncFrame()
{
#ifdef Q_OS_WIN
    const auto id = window_ ? window_->internalWinId() : WId(0);
    const auto hwnd = reinterpret_cast<HWND>(id);
    const bool active = hwnd && isActive();
    const bool hadCapture = maximizePressed_;
    if (nativeId_ != id || !active) {
        maximizeHovered_ = maximizePressed_ = false;
        if (titleBar_)
            titleBar_->setNativeMaximizeState(false, false);
    }
    if (active && nativeId_ != id) {
        nativeId_ = id;
        const auto style = GetWindowLongPtrW(hwnd, GWL_STYLE);
        addedStyles_ = long(frameStyles & ~style);
        SetWindowLongPtrW(hwnd, GWL_STYLE, style | frameStyles);
        updateShadow(hwnd, true);
    } else if (!active && nativeId_ && nativeId_ == id) {
        nativeId_ = 0;
        if (hadCapture && GetCapture() == hwnd)
            ReleaseCapture();
        const auto style = GetWindowLongPtrW(hwnd, GWL_STYLE);
        SetWindowLongPtrW(hwnd, GWL_STYLE, style & ~LONG_PTR(addedStyles_));
        addedStyles_ = 0;
        updateShadow(hwnd, false);
    } else {
        if (!active)
            nativeId_ = 0;
        return;
    }
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#endif
}

bool FluentFramelessWindow::nativeEvent(const QByteArray& eventType, void* message, long* result)
{
#ifdef Q_OS_WIN
    if (!nativeId_ || eventType != "windows_generic_MSG" || !message || !result)
        return false;
    const auto* msg = static_cast<const MSG*>(message);
    const auto hwnd = msg->hwnd;
    if (hwnd != reinterpret_cast<HWND>(nativeId_))
        return false;

    // Qt handles WM_DPICHANGED and its suggested geometry. Read both scales from
    // the current window when needed: native DPI for the frame, Qt DPR for widgets.
    const auto qtScale = [this] {
        const auto* handle = window_->windowHandle();
        return handle ? handle->devicePixelRatio() : window_->devicePixelRatioF();
    };
    const auto hitAt = [this, hwnd, &qtScale](POINT screen) {
        RECT outer;
        if (window_->isFullScreen() || !GetWindowRect(hwnd, &outer))
            return Hit::Client;
        const QSize size(outer.right - outer.left, outer.bottom - outer.top);
        const QPoint relative(screen.x - outer.left, screen.y - outer.top);
        const qreal scale = qtScale();
        const auto border = resizeBorder(hwnd, scale);
        const auto edge = hitTestWithBorder(relative, size, border, IsZoomed(hwnd) != FALSE, Hit::Client);
        if (edge != Hit::Client || !ScreenToClient(hwnd, &screen))
            return edge;
        const QPoint client(qFloor(screen.x / scale), qFloor(screen.y / scale));
        return titleHitTest(client);
    };
    const auto setMaximizeState = [this](bool hovered, bool pressed) {
        maximizeHovered_ = hovered;
        maximizePressed_ = pressed;
        if (titleBar_)
            titleBar_->setNativeMaximizeState(hovered, hovered && pressed);
    };

    switch (msg->message) {
    case WM_NCCALCSIZE:
        if (IsZoomed(hwnd)) {
            auto& client = msg->wParam ? reinterpret_cast<NCCALCSIZE_PARAMS*>(msg->lParam)->rgrc[0] :
                                         *reinterpret_cast<RECT*>(msg->lParam);
            insetMaximizedClient(client, resizeBorder(hwnd, qtScale()));
        }
        *result = 0;
        return true;
    case WM_NCHITTEST:
        *result = nativeHit(hitAt({GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam)}));
        return true;
    case WM_DWMCOMPOSITIONCHANGED:
        updateShadow(hwnd, true);
        break;
    case WM_NCMOUSEMOVE:
        if (msg->wParam == HTMAXBUTTON && !maximizeHovered_) {
            TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE | TME_NONCLIENT, hwnd, 0};
            TrackMouseEvent(&tracking);
        }
        setMaximizeState(msg->wParam == HTMAXBUTTON, maximizePressed_);
        break; // Windows still receives the non-client hover for Snap Layouts.
    case WM_NCMOUSELEAVE:
        setMaximizeState(false, maximizePressed_);
        break;
    case WM_NCLBUTTONDOWN:
    case WM_NCLBUTTONDBLCLK:
        if (msg->wParam == HTMAXBUTTON && titleBar_) {
            SetCapture(hwnd);
            setMaximizeState(true, true);
            *result = 0;
            return true;
        }
        break;
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
    case WM_NCLBUTTONUP:
        if (maximizePressed_) {
            POINT screen{GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam)};
            if (msg->message != WM_NCLBUTTONUP)
                ClientToScreen(hwnd, &screen);
            const bool hovered = hitAt(screen) == Hit::MaximizeButton;
            const bool moving = msg->message == WM_MOUSEMOVE;
            setMaximizeState(moving && hovered, moving);
            *result = 0;
            if (!moving) {
                if (GetCapture() == hwnd)
                    ReleaseCapture();
                if (hovered && titleBar_)
                    titleBar_->maximizeButton()->click();
            }
            return true;
        }
        break;
    case WM_CANCELMODE:
        if (maximizePressed_ && GetCapture() == hwnd)
            ReleaseCapture();
        setMaximizeState(false, false);
        break;
    case WM_CAPTURECHANGED:
        if (maximizePressed_)
            setMaximizeState(false, false);
        break;
    default:
        break;
    }
#else
    Q_UNUSED(eventType)
    Q_UNUSED(message)
    Q_UNUSED(result)
#endif
    return false;
}

}} // namespace vizkit::fluent
