// X11: panel je "dock" prozor (EWMH) koji rezerviše ivicu ekrana preko _NET_WM_STRUT.
// Radi sa Openboxom, xfwm4, i3, bspwm i ostalim menadžerima koji poštuju EWMH.
#include "platform.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QScreen>
#include <QWindow>

#include <xcb/xcb.h>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <initializer_list>

Q_DECLARE_LOGGING_CATEGORY(lcPlatform)

namespace wp::platform::x11 {

static xcb_connection_t *connection()
{
    auto *x = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    return x ? x->connection() : nullptr;
}

static xcb_atom_t atom(xcb_connection_t *c, const char *name)
{
    xcb_intern_atom_reply_t *reply =
        xcb_intern_atom_reply(c, xcb_intern_atom(c, 0, uint16_t(strlen(name)), name), nullptr);
    if (!reply)
        return XCB_ATOM_NONE;
    const xcb_atom_t a = reply->atom;
    free(reply);
    return a;
}

bool composited()
{
    xcb_connection_t *c = connection();
    if (!c)
        return false;
    // kompozitor (picom, xfwm4…) drži vlasništvo nad selekcijom _NET_WM_CM_S0
    const QByteArray name = "_NET_WM_CM_S0";
    xcb_get_selection_owner_reply_t *reply =
        xcb_get_selection_owner_reply(c, xcb_get_selection_owner(c, atom(c, name.constData())), nullptr);
    const bool owned = reply && reply->owner != XCB_WINDOW_NONE;
    free(reply);
    return owned;
}

static void setCardinals(xcb_connection_t *c, xcb_window_t w, const char *prop, const uint32_t *values, uint32_t n)
{
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, w, atom(c, prop), XCB_ATOM_CARDINAL, 32, n, values);
}

static void setAtoms(xcb_connection_t *c, xcb_window_t w, const char *prop, std::initializer_list<const char *> names)
{
    QList<xcb_atom_t> atoms;
    for (const char *n : names)
        atoms << atom(c, n);
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, w, atom(c, prop), XCB_ATOM_ATOM, 32,
                        uint32_t(atoms.size()), atoms.constData());
}

static QRect panelRect(QWindow *window, const PanelSpec &spec)
{
    const QRect screen = spec.screen ? spec.screen->geometry() : QRect(0, 0, 1920, 1080);
    QSize size = window->size();
    const int s = spec.fullWidth ? spec.marginSide : 0;
    if (spec.vertical())
        size = QSize(spec.thickness, spec.fullWidth ? screen.height() - 2 * s : size.height());
    else
        size = QSize(spec.fullWidth ? screen.width() - 2 * s : size.width(), spec.thickness);
    return QRect(screen.topLeft() + panelOrigin(spec, size), size);
}

static void applyStrut(QWindow *window, const PanelSpec &spec, const QRect &rect)
{
    xcb_connection_t *c = connection();
    if (!c || !window->handle())
        return;
    const xcb_window_t w = xcb_window_t(window->winId());
    // strut se zadaje u fizičkim pikselima, od ivice celog X ekrana (svi monitori zajedno)
    const qreal dpr = window->devicePixelRatio();
    const QRect all = spec.screen ? spec.screen->virtualGeometry() : rect;
    auto px = [dpr](int v) { return uint32_t(qMax(0, qRound(v * dpr))); };

    // left, right, top, bottom, pa početak i kraj zauzetog dela za svaku ivicu
    uint32_t strut[12] = {0};
    if (spec.exclusive) {
        if (spec.position == QLatin1String("top")) {
            strut[2] = px(rect.bottom() + 1 - all.top());       // uključuje i marginu od ivice
            strut[8] = px(rect.left());
            strut[9] = px(rect.right());
        } else if (spec.position == QLatin1String("left")) {
            strut[0] = px(rect.right() + 1 - all.left());
            strut[4] = px(rect.top());
            strut[5] = px(rect.bottom());
        } else if (spec.position == QLatin1String("right")) {
            strut[1] = px(all.right() + 1 - rect.left());
            strut[6] = px(rect.top());
            strut[7] = px(rect.bottom());
        } else {
            strut[3] = px(all.bottom() + 1 - rect.top());
            strut[10] = px(rect.left());
            strut[11] = px(rect.right());
        }
    }
    setCardinals(c, w, "_NET_WM_STRUT", strut, 4);
    setCardinals(c, w, "_NET_WM_STRUT_PARTIAL", strut, 12);
    xcb_flush(c);
}

static void applyHints(QWindow *window)
{
    xcb_connection_t *c = connection();
    if (!c)
        return;
    const xcb_window_t w = xcb_window_t(window->winId());
    setAtoms(c, w, "_NET_WM_WINDOW_TYPE", {"_NET_WM_WINDOW_TYPE_DOCK"});
    setAtoms(c, w, "_NET_WM_STATE", {"_NET_WM_STATE_STICKY", "_NET_WM_STATE_SKIP_TASKBAR",
                                     "_NET_WM_STATE_SKIP_PAGER", "_NET_WM_STATE_ABOVE"});
    const uint32_t allDesktops = 0xFFFFFFFF;
    setCardinals(c, w, "_NET_WM_DESKTOP", &allDesktops, 1);
    xcb_flush(c);
}

void setupPanel(QWindow *window, const PanelSpec &spec)
{
    window->setFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus);
    if (spec.screen)
        window->setScreen(spec.screen);
    const QRect rect = panelRect(window, spec);
    window->setGeometry(rect);
    window->create();           // napravi X prozor da bismo mu postavili svojstva pre mapiranja
    applyHints(window);
    applyStrut(window, spec, rect);
}

void updatePanel(QWindow *window, const PanelSpec &spec)
{
    const QRect rect = panelRect(window, spec);
    if (window->geometry() != rect)
        window->setGeometry(rect);
    applyStrut(window, spec, rect);
}

QPoint showPopup(QWindow *popup, const PopupSpec &spec)
{
    // Bez dekoracija i bez mešanja menadžera prozora: sami biramo mesto.
    Qt::WindowFlags flags = Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
        | Qt::X11BypassWindowManagerHint;
    if (!spec.keyboard)
        flags |= Qt::WindowDoesNotAcceptFocus;
    popup->setFlags(flags);
    // Popup sa tastaturom "hvata" miša i tastaturu čim se prikaže (PopupWindow::exposeEvent),
    // pa klik sa strane stiže njemu i zatvara ga — kao meniji na X11.
    popup->setProperty("wpGrab", spec.keyboard);
    const QRect screen = spec.panelSpec.screen ? spec.panelSpec.screen->geometry() : QRect();
    popup->setGeometry(QRect(screen.topLeft() + popupOrigin(spec, spec.panel->size()), spec.size));
    popup->show();
    popup->raise();
    return {};
}

}  // namespace wp::platform::x11
