#include "app/WindowController.hpp"

#include <QGuiApplication>

#if defined(Q_OS_WIN)
#include <windows.h>
#endif

#if defined(Q_OS_LINUX) && defined(SMP_HAS_X11)
#include <X11/Xlib.h>
#endif

namespace smp {

WindowController::WindowController(QObject *parent)
    : QObject(parent)
{
}

QString WindowController::platformName() const
{
    return QGuiApplication::platformName();
}

bool WindowController::nativeAlwaysOnTopSupported() const
{
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    return true;
#elif defined(Q_OS_LINUX) && defined(SMP_HAS_X11)
    return QGuiApplication::platformName() == QLatin1String("xcb");
#else
    return false;
#endif
}

bool WindowController::setAlwaysOnTop(QWindow *window, bool enabled)
{
    if (window == nullptr) {
        return false;
    }

#if defined(Q_OS_WIN)
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd == nullptr) {
        return false;
    }
    return SetWindowPos(
               hwnd,
               enabled ? HWND_TOPMOST : HWND_NOTOPMOST,
               0,
               0,
               0,
               0,
               SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) != 0;
#elif defined(Q_OS_MACOS)
    window->setFlag(Qt::WindowStaysOnTopHint, enabled);
    return true;
#elif defined(Q_OS_LINUX) && defined(SMP_HAS_X11)
    if (QGuiApplication::platformName() != QLatin1String("xcb")) {
        return false;
    }

    auto *x11App = qGuiApp != nullptr
        ? qGuiApp->nativeInterface<QNativeInterface::QX11Application>()
        : nullptr;
    if (x11App == nullptr || x11App->display() == nullptr) {
        return false;
    }

    Display *dpy = x11App->display();
    const Atom wmState = XInternAtom(dpy, "_NET_WM_STATE", False);
    const Atom wmAbove = XInternAtom(dpy, "_NET_WM_STATE_ABOVE", False);
    if (wmState == 0 || wmAbove == 0) {
        return false;
    }

    XEvent event{};
    event.xclient.type = ClientMessage;
    event.xclient.window = static_cast<::Window>(window->winId());
    event.xclient.message_type = wmState;
    event.xclient.format = 32;
    event.xclient.data.l[0] = enabled ? 1L : 0L;
    event.xclient.data.l[1] = static_cast<long>(wmAbove);
    event.xclient.data.l[2] = 0L;
    event.xclient.data.l[3] = 1L;
    event.xclient.data.l[4] = 0L;

    XSendEvent(
        dpy,
        DefaultRootWindow(dpy),
        False,
        SubstructureRedirectMask | SubstructureNotifyMask,
        &event);
    XFlush(dpy);
    return true;
#else
    Q_UNUSED(enabled);
    return false;
#endif
}

} // namespace smp
