// X11: spisak prozora preko EWMH (_NET_CLIENT_LIST, _NET_ACTIVE_WINDOW, _NET_WM_STATE…).
// Radi sa Openboxom, xfwm4, i3, bspwm, fluxboxom i ostalim menadžerima koji poštuju EWMH.
#include "platform.h"
#include "../windows.h"
#include "../desktopentry.h"

#include <QAbstractNativeEventFilter>
#include <QGuiApplication>
#include <QHash>
#include <QLoggingCategory>
#include <QScreen>
#include <QWindow>

#include <xcb/xcb.h>
#include <cstring>
#include <cstdlib>
#include <cstdint>

Q_DECLARE_LOGGING_CATEGORY(lcWindows)

namespace wp::platform::x11 {

namespace {

class Backend : public WindowBackend, public QAbstractNativeEventFilter
{
public:
    explicit Backend(QObject *parent) : WindowBackend(parent) {}
    ~Backend() override;

    void start() override;
    bool available() const override { return m_available; }
    void activate(quint64 id) override;
    void setMinimized(quint64 id, bool on) override;
    void setMaximized(quint64 id, bool on) override;
    void close(quint64 id) override;
    bool toggleShowDesktop() override;

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

private:
    xcb_atom_t atom(const char *name);
    QList<uint32_t> cardinals(xcb_window_t w, xcb_atom_t prop, xcb_atom_t type, uint32_t max = 4096);
    QByteArray bytes(xcb_window_t w, xcb_atom_t prop);
    bool read(xcb_window_t w, WindowInfo *info);      // false = ne treba ga prikazati
    QStringList screensOf(xcb_window_t w);
    void syncList();
    void syncActive();
    void refresh(xcb_window_t w);
    void listen(xcb_window_t w);
    void message(xcb_window_t w, xcb_atom_t type, uint32_t d0, uint32_t d1 = 0, uint32_t d2 = 0, uint32_t d3 = 0);
    bool own(xcb_window_t w) const;

    xcb_connection_t *m_c = nullptr;
    xcb_window_t m_root = 0;
    bool m_available = false;
    QHash<QByteArray, xcb_atom_t> m_atoms;
    QHash<QByteArray, QString> m_appIds;        // WM_CLASS → ime programa
    QHash<xcb_window_t, WindowInfo> m_shown;     // prozori koji su objavljeni taskbaru
    QList<xcb_window_t> m_clients;               // svi iz _NET_CLIENT_LIST (pratimo im svojstva)
    xcb_window_t m_active = 0;
};

Backend::~Backend()
{
    if (m_available)
        qGuiApp->removeNativeEventFilter(this);
}

xcb_atom_t Backend::atom(const char *name)
{
    const auto it = m_atoms.constFind(name);
    if (it != m_atoms.constEnd())
        return *it;
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(m_c, xcb_intern_atom(m_c, 0, uint16_t(strlen(name)), name), nullptr);
    const xcb_atom_t a = r ? r->atom : xcb_atom_t(XCB_ATOM_NONE);
    free(r);
    m_atoms.insert(name, a);
    return a;
}

QList<uint32_t> Backend::cardinals(xcb_window_t w, xcb_atom_t prop, xcb_atom_t type, uint32_t max)
{
    QList<uint32_t> out;
    xcb_get_property_reply_t *r =
        xcb_get_property_reply(m_c, xcb_get_property(m_c, 0, w, prop, type, 0, max), nullptr);
    if (r && r->format == 32) {
        const auto *values = static_cast<const uint32_t *>(xcb_get_property_value(r));
        const int n = xcb_get_property_value_length(r) / 4;
        out.reserve(n);
        for (int i = 0; i < n; ++i)
            out << values[i];
    }
    free(r);
    return out;
}

QByteArray Backend::bytes(xcb_window_t w, xcb_atom_t prop)
{
    QByteArray out;
    xcb_get_property_reply_t *r =
        xcb_get_property_reply(m_c, xcb_get_property(m_c, 0, w, prop, XCB_GET_PROPERTY_TYPE_ANY, 0, 2048), nullptr);
    if (r && r->format == 8)
        out = QByteArray(static_cast<const char *>(xcb_get_property_value(r)), xcb_get_property_value_length(r));
    free(r);
    return out;
}

bool Backend::own(xcb_window_t w) const
{
    for (QWindow *window : QGuiApplication::allWindows())
        if (window->handle() && xcb_window_t(window->winId()) == w)
            return true;
    return false;
}

bool Backend::read(xcb_window_t w, WindowInfo *info)
{
    // vrsta prozora: dock, desktop, meniji, obaveštenja… ne idu u taskbar
    const QList<uint32_t> types = cardinals(w, atom("_NET_WM_WINDOW_TYPE"), XCB_ATOM_ATOM);
    if (!types.isEmpty() && !types.contains(atom("_NET_WM_WINDOW_TYPE_NORMAL"))
        && !types.contains(atom("_NET_WM_WINDOW_TYPE_DIALOG")))
        return false;
    const QList<uint32_t> state = cardinals(w, atom("_NET_WM_STATE"), XCB_ATOM_ATOM);
    if (state.contains(atom("_NET_WM_STATE_SKIP_TASKBAR")))
        return false;

    info->id = w;
    QByteArray title = bytes(w, atom("_NET_WM_NAME"));
    if (title.isEmpty()) {
        // stari programi: WM_NAME, ponekad kao COMPOUND_TEXT sa oznakama za prelaz na UTF-8
        title = bytes(w, XCB_ATOM_WM_NAME);
        title.replace("\x1b%G", "").replace("\x1b%@", "");
    }
    info->title = QString::fromUtf8(title);
    // WM_CLASS = "instanca\0Klasa\0"; obično klasa odgovara .desktop fajlu, ponekad instanca.
    // Odluka se pamti po WM_CLASS: traženje .desktop fajla čita folder sa programima, a naslov
    // nekih prozora (terminal, plejer) menja se više puta u sekundi.
    const QByteArray rawClass = bytes(w, XCB_ATOM_WM_CLASS);
    auto known = m_appIds.constFind(rawClass);
    if (known == m_appIds.constEnd()) {
        const QList<QByteArray> cls = rawClass.split('\0');
        const QString instance = QString::fromUtf8(cls.value(0));
        const QString klass = QString::fromUtf8(cls.value(1));
        const QString appId = klass.isEmpty() || (!findDesktopEntry(klass).valid && findDesktopEntry(instance).valid)
            ? instance : klass;
        if (m_appIds.size() > 512)
            m_appIds.clear();
        known = m_appIds.insert(rawClass, appId);
    }
    info->appId = *known;
    info->minimized = state.contains(atom("_NET_WM_STATE_HIDDEN"));
    info->maximized = state.contains(atom("_NET_WM_STATE_MAXIMIZED_VERT"))
        && state.contains(atom("_NET_WM_STATE_MAXIMIZED_HORZ"));
    info->fullscreen = state.contains(atom("_NET_WM_STATE_FULLSCREEN"));
    info->active = w == m_active;
    info->outputs = screensOf(w);
    return true;
}

QStringList Backend::screensOf(xcb_window_t w)
{
    xcb_get_geometry_reply_t *g = xcb_get_geometry_reply(m_c, xcb_get_geometry(m_c, w), nullptr);
    if (!g)
        return {};
    xcb_translate_coordinates_reply_t *t =
        xcb_translate_coordinates_reply(m_c, xcb_translate_coordinates(m_c, w, m_root, 0, 0), nullptr);
    QStringList out;
    if (t) {
        const QPoint center(t->dst_x + g->width / 2, t->dst_y + g->height / 2);
        for (QScreen *screen : QGuiApplication::screens()) {
            // geometrija ekrana je u logičkim pikselima, X koordinate u fizičkim
            const qreal dpr = screen->devicePixelRatio();
            const QRect px(screen->geometry().topLeft() * dpr, screen->geometry().size() * dpr);
            if (px.contains(center))
                out << screen->name();
        }
    }
    free(t);
    free(g);
    return out;
}

void Backend::listen(xcb_window_t w)
{
    if (own(w))
        return;     // maske za naše prozore postavlja Qt
    const uint32_t mask = XCB_EVENT_MASK_PROPERTY_CHANGE | XCB_EVENT_MASK_STRUCTURE_NOTIFY;
    xcb_change_window_attributes(m_c, w, XCB_CW_EVENT_MASK, &mask);
}

void Backend::start()
{
    auto *x = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    m_c = x ? x->connection() : nullptr;
    if (!m_c)
        return;
    m_root = xcb_setup_roots_iterator(xcb_get_setup(m_c)).data->root;

    // menadžer prozora mora da podržava EWMH spisak prozora
    const QList<uint32_t> supported = cardinals(m_root, atom("_NET_SUPPORTED"), XCB_ATOM_ATOM);
    if (!supported.contains(atom("_NET_CLIENT_LIST")))
        return;

    // Qt već sluša neke događaje na korenskom prozoru — dodajemo, ne zamenjujemo.
    uint32_t mask = XCB_EVENT_MASK_PROPERTY_CHANGE;
    if (xcb_get_window_attributes_reply_t *a =
            xcb_get_window_attributes_reply(m_c, xcb_get_window_attributes(m_c, m_root), nullptr)) {
        mask |= a->your_event_mask;
        free(a);
    }
    xcb_change_window_attributes(m_c, m_root, XCB_CW_EVENT_MASK, &mask);

    m_available = true;
    qGuiApp->installNativeEventFilter(this);
    m_active = cardinals(m_root, atom("_NET_ACTIVE_WINDOW"), XCB_ATOM_WINDOW, 1).value(0);
    syncList();
    xcb_flush(m_c);
}

void Backend::syncList()
{
    const QList<uint32_t> list = cardinals(m_root, atom("_NET_CLIENT_LIST"), XCB_ATOM_WINDOW);
    for (uint32_t w : list) {
        if (!m_clients.contains(w)) {
            listen(w);
            refresh(w);
        }
    }
    const QList<xcb_window_t> old = m_clients;
    m_clients = list;
    for (xcb_window_t w : old) {
        if (!list.contains(w) && m_shown.remove(w))
            emit removed(w);
    }
}

void Backend::refresh(xcb_window_t w)
{
    WindowInfo info;
    const bool show = read(w, &info);
    const bool shown = m_shown.contains(w);
    if (show) {
        m_shown.insert(w, info);
        if (shown)
            emit changed(info);
        else
            emit added(info);
    } else if (shown) {
        m_shown.remove(w);
        emit removed(w);
    }
}

void Backend::syncActive()
{
    const xcb_window_t active = cardinals(m_root, atom("_NET_ACTIVE_WINDOW"), XCB_ATOM_WINDOW, 1).value(0);
    if (active == m_active)
        return;
    const xcb_window_t previous = m_active;
    m_active = active;
    for (xcb_window_t w : {previous, active}) {
        auto it = m_shown.find(w);
        if (it != m_shown.end()) {
            it->active = w == m_active;
            emit changed(*it);
        }
    }
}

bool Backend::nativeEventFilter(const QByteArray &eventType, void *msg, qintptr *)
{
    if (eventType != "xcb_generic_event_t")
        return false;
    const auto *event = static_cast<const xcb_generic_event_t *>(msg);
    const uint8_t type = event->response_type & 0x7f;
    if (type == XCB_PROPERTY_NOTIFY) {
        const auto *e = reinterpret_cast<const xcb_property_notify_event_t *>(event);
        if (e->window == m_root) {
            if (e->atom == atom("_NET_CLIENT_LIST"))
                syncList();
            else if (e->atom == atom("_NET_ACTIVE_WINDOW"))
                syncActive();
        } else if (m_clients.contains(e->window)
                   && (e->atom == atom("_NET_WM_NAME") || e->atom == XCB_ATOM_WM_NAME
                       || e->atom == atom("_NET_WM_STATE") || e->atom == XCB_ATOM_WM_CLASS
                       || e->atom == atom("_NET_WM_WINDOW_TYPE"))) {
            refresh(e->window);
        }
    } else if (type == XCB_CONFIGURE_NOTIFY) {
        const auto *e = reinterpret_cast<const xcb_configure_notify_event_t *>(event);
        auto it = m_shown.find(e->window);
        if (it != m_shown.end()) {      // prozor je možda prešao na drugi ekran
            const QStringList screens = screensOf(e->window);
            if (screens != it->outputs) {
                it->outputs = screens;
                emit changed(*it);
            }
        }
    }
    return false;       // događaj ide dalje i Qt-u
}

void Backend::message(xcb_window_t w, xcb_atom_t type, uint32_t d0, uint32_t d1, uint32_t d2, uint32_t d3)
{
    xcb_client_message_event_t e = {};
    e.response_type = XCB_CLIENT_MESSAGE;
    e.format = 32;
    e.window = w;
    e.type = type;
    e.data.data32[0] = d0;
    e.data.data32[1] = d1;
    e.data.data32[2] = d2;
    e.data.data32[3] = d3;
    xcb_send_event(m_c, 0, m_root, XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                   reinterpret_cast<const char *>(&e));
    xcb_flush(m_c);
}

void Backend::activate(quint64 id)
{
    if (m_available)        // 2 = zahtev dolazi od panela/pejdžera; menadžer sam vraća minimizovan prozor
        message(xcb_window_t(id), atom("_NET_ACTIVE_WINDOW"), 2, XCB_CURRENT_TIME, 0);
}

void Backend::setMinimized(quint64 id, bool on)
{
    if (!m_available)
        return;
    if (on)
        message(xcb_window_t(id), atom("WM_CHANGE_STATE"), 3 /* IconicState */);
    else
        activate(id);
}

void Backend::setMaximized(quint64 id, bool on)
{
    if (m_available)
        message(xcb_window_t(id), atom("_NET_WM_STATE"), on ? 1 : 0, atom("_NET_WM_STATE_MAXIMIZED_VERT"),
                atom("_NET_WM_STATE_MAXIMIZED_HORZ"), 2);
}

void Backend::close(quint64 id)
{
    if (m_available)
        message(xcb_window_t(id), atom("_NET_CLOSE_WINDOW"), XCB_CURRENT_TIME, 2);
}

bool Backend::toggleShowDesktop()
{
    if (!m_available)
        return false;
    // isto što radi Super+D u Openboxu, pa se stanje ne razilazi
    if (!cardinals(m_root, atom("_NET_SUPPORTED"), XCB_ATOM_ATOM).contains(atom("_NET_SHOWING_DESKTOP")))
        return false;
    const bool showing = cardinals(m_root, atom("_NET_SHOWING_DESKTOP"), XCB_ATOM_CARDINAL, 1).value(0) != 0;
    message(m_root, atom("_NET_SHOWING_DESKTOP"), showing ? 0 : 1);
    return true;
}

}  // namespace

WindowBackend *createWindowBackend(QObject *parent)
{
    return new Backend(parent);
}

}  // namespace wp::platform::x11
