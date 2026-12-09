// Wayland: spisak prozora preko wlr-foreign-toplevel-management.
//
// Koristi zasebnu vezu ka kompozitoru (ne Qt-ovu), pa ne zavisi od verzije Qt-a
// ni od njegovih privatnih zaglavlja. Podržavaju ga labwc, sway, Hyprland, wayfire, river…
#include "platform.h"
#include "../i18n.h"
#include "../windows.h"

#include <QHash>
#include <QLoggingCategory>
#include <QSet>
#include <QSocketNotifier>

#include <wayland-client.h>
#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"
#include <cerrno>
#include <cstdint>
#include <utility>

Q_DECLARE_LOGGING_CATEGORY(lcWindows)

namespace wp::platform::wayland {

namespace {

class Backend;

struct Toplevel {
    Backend *backend = nullptr;
    zwlr_foreign_toplevel_handle_v1 *handle = nullptr;
    WindowInfo info;
    QSet<wl_output *> outputs;
    bool announced = false;
};

class Backend : public WindowBackend
{
public:
    explicit Backend(QObject *parent);
    ~Backend() override;

    void start() override;
    bool available() const override { return m_manager != nullptr; }
    void activate(quint64 id) override;
    void setMinimized(quint64 id, bool on) override;
    void setMaximized(quint64 id, bool on) override;
    void close(quint64 id) override;

    // događaji protokola
    void global(uint32_t name, const char *interface, uint32_t version);
    void globalRemove(uint32_t name);
    void newToplevel(zwlr_foreign_toplevel_handle_v1 *handle);
    void toplevelDone(Toplevel *t);
    void toplevelClosed(Toplevel *t);
    void outputName(wl_output *output, const QString &name);
    QStringList namesOf(const QSet<wl_output *> &outputs) const;

private:
    Toplevel *find(quint64 id) const;
    void flush();
    void dispatch();
    void disconnectAll();

    wl_display *m_display = nullptr;
    wl_registry *m_registry = nullptr;
    wl_seat *m_seat = nullptr;
    zwlr_foreign_toplevel_manager_v1 *m_manager = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    QHash<quint64, Toplevel *> m_toplevels;
    QHash<wl_output *, QString> m_outputNames;
    QHash<uint32_t, wl_output *> m_outputGlobals;
    quint64 m_nextId = 1;
};

// ── wl_output: zanima nas samo ime (od verzije 4) ──
void outGeometry(void *, wl_output *, int32_t, int32_t, int32_t, int32_t, int32_t, const char *, const char *, int32_t) {}
void outMode(void *, wl_output *, uint32_t, int32_t, int32_t, int32_t) {}
void outDone(void *, wl_output *) {}
void outScale(void *, wl_output *, int32_t) {}
void outName(void *data, wl_output *output, const char *name)
{
    static_cast<Backend *>(data)->outputName(output, QString::fromUtf8(name));
}
void outDescription(void *, wl_output *, const char *) {}
const wl_output_listener kOutputListener = {outGeometry, outMode, outDone, outScale, outName, outDescription};

// ── zwlr_foreign_toplevel_handle_v1 ──
void topTitle(void *data, zwlr_foreign_toplevel_handle_v1 *, const char *title)
{
    static_cast<Toplevel *>(data)->info.title = QString::fromUtf8(title);
}
void topAppId(void *data, zwlr_foreign_toplevel_handle_v1 *, const char *appId)
{
    static_cast<Toplevel *>(data)->info.appId = QString::fromUtf8(appId);
}
void topOutputEnter(void *data, zwlr_foreign_toplevel_handle_v1 *, wl_output *output)
{
    static_cast<Toplevel *>(data)->outputs.insert(output);
}
void topOutputLeave(void *data, zwlr_foreign_toplevel_handle_v1 *, wl_output *output)
{
    static_cast<Toplevel *>(data)->outputs.remove(output);
}
void topState(void *data, zwlr_foreign_toplevel_handle_v1 *, wl_array *state)
{
    WindowInfo &info = static_cast<Toplevel *>(data)->info;
    info.active = info.minimized = info.maximized = info.fullscreen = false;
    const auto *values = static_cast<const uint32_t *>(state->data);
    for (size_t i = 0; i < state->size / sizeof(uint32_t); ++i) {
        switch (values[i]) {
        case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MAXIMIZED: info.maximized = true; break;
        case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED: info.minimized = true; break;
        case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED: info.active = true; break;
        case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_FULLSCREEN: info.fullscreen = true; break;
        }
    }
}
void topDone(void *data, zwlr_foreign_toplevel_handle_v1 *)
{
    auto *t = static_cast<Toplevel *>(data);
    t->backend->toplevelDone(t);
}
void topClosed(void *data, zwlr_foreign_toplevel_handle_v1 *)
{
    auto *t = static_cast<Toplevel *>(data);
    t->backend->toplevelClosed(t);
}
void topParent(void *, zwlr_foreign_toplevel_handle_v1 *, zwlr_foreign_toplevel_handle_v1 *) {}
const zwlr_foreign_toplevel_handle_v1_listener kToplevelListener = {
    topTitle, topAppId, topOutputEnter, topOutputLeave, topState, topDone, topClosed, topParent};

// ── manager ──
void mgrToplevel(void *data, zwlr_foreign_toplevel_manager_v1 *, zwlr_foreign_toplevel_handle_v1 *handle)
{
    static_cast<Backend *>(data)->newToplevel(handle);
}
void mgrFinished(void *, zwlr_foreign_toplevel_manager_v1 *) {}
const zwlr_foreign_toplevel_manager_v1_listener kManagerListener = {mgrToplevel, mgrFinished};

// ── registry ──
void regGlobal(void *data, wl_registry *, uint32_t name, const char *interface, uint32_t version)
{
    static_cast<Backend *>(data)->global(name, interface, version);
}
void regGlobalRemove(void *data, wl_registry *, uint32_t name)
{
    static_cast<Backend *>(data)->globalRemove(name);
}
const wl_registry_listener kRegistryListener = {regGlobal, regGlobalRemove};

Backend::Backend(QObject *parent) : WindowBackend(parent) {}

void Backend::start()
{
    m_display = wl_display_connect(nullptr);
    if (!m_display) {
        qCWarning(lcWindows).noquote() << Tr::tr("Cannot connect to the Wayland compositor");
        return;
    }
    m_registry = wl_display_get_registry(m_display);
    wl_registry_add_listener(m_registry, &kRegistryListener, this);
    wl_display_roundtrip(m_display);    // globalni objekti
    wl_display_roundtrip(m_display);    // postojeći prozori i imena ekrana
    if (!m_manager)
        return;
    m_notifier = new QSocketNotifier(wl_display_get_fd(m_display), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &Backend::dispatch);
    flush();
}

Backend::~Backend()
{
    disconnectAll();
}

void Backend::disconnectAll()
{
    delete m_notifier;
    m_notifier = nullptr;
    qDeleteAll(m_toplevels);
    m_toplevels.clear();
    if (m_display)
        wl_display_disconnect(m_display);   // oslobađa i sve objekte veze
    m_display = nullptr;
    m_manager = nullptr;
    m_seat = nullptr;
}

void Backend::flush()
{
    if (m_display && wl_display_flush(m_display) < 0 && errno != EAGAIN)
        qCWarning(lcWindows).noquote() << Tr::tr("The Wayland connection for the window list was lost");
}

void Backend::dispatch()
{
    if (!m_display)
        return;
    if (wl_display_dispatch(m_display) < 0) {
        qCWarning(lcWindows).noquote() << Tr::tr("The compositor closed the connection — the taskbar is emptied");
        const QList<quint64> ids = m_toplevels.keys();
        disconnectAll();
        for (quint64 id : ids)
            emit removed(id);
        return;
    }
    flush();
}

void Backend::global(uint32_t name, const char *interface, uint32_t version)
{
    const QByteArray iface(interface);
    if (iface == zwlr_foreign_toplevel_manager_v1_interface.name) {
        m_manager = static_cast<zwlr_foreign_toplevel_manager_v1 *>(wl_registry_bind(
            m_registry, name, &zwlr_foreign_toplevel_manager_v1_interface, qMin(version, 3u)));
        zwlr_foreign_toplevel_manager_v1_add_listener(m_manager, &kManagerListener, this);
    } else if (iface == wl_seat_interface.name && !m_seat) {
        m_seat = static_cast<wl_seat *>(wl_registry_bind(m_registry, name, &wl_seat_interface, 1));
    } else if (iface == wl_output_interface.name) {
        auto *output = static_cast<wl_output *>(
            wl_registry_bind(m_registry, name, &wl_output_interface, qMin(version, 4u)));
        wl_output_add_listener(output, &kOutputListener, this);
        m_outputGlobals.insert(name, output);
    }
}

void Backend::globalRemove(uint32_t name)
{
    if (wl_output *output = m_outputGlobals.take(name)) {
        m_outputNames.remove(output);
        for (Toplevel *t : std::as_const(m_toplevels))
            t->outputs.remove(output);
        wl_output_destroy(output);
    }
}

void Backend::outputName(wl_output *output, const QString &name)
{
    m_outputNames.insert(output, name);
}

QStringList Backend::namesOf(const QSet<wl_output *> &outputs) const
{
    QStringList names;
    for (wl_output *o : outputs)
        if (m_outputNames.contains(o))
            names << m_outputNames.value(o);
    return names;
}

void Backend::newToplevel(zwlr_foreign_toplevel_handle_v1 *handle)
{
    auto *t = new Toplevel;
    t->backend = this;
    t->handle = handle;
    t->info.id = m_nextId++;
    m_toplevels.insert(t->info.id, t);
    zwlr_foreign_toplevel_handle_v1_add_listener(handle, &kToplevelListener, t);
}

void Backend::toplevelDone(Toplevel *t)
{
    t->info.outputs = namesOf(t->outputs);
    if (!t->announced) {
        t->announced = true;
        emit added(t->info);
    } else {
        emit changed(t->info);
    }
}

void Backend::toplevelClosed(Toplevel *t)
{
    const quint64 id = t->info.id;
    m_toplevels.remove(id);
    zwlr_foreign_toplevel_handle_v1_destroy(t->handle);
    const bool announced = t->announced;
    delete t;
    if (announced)
        emit removed(id);
}

Toplevel *Backend::find(quint64 id) const
{
    return m_display ? m_toplevels.value(id) : nullptr;
}

void Backend::activate(quint64 id)
{
    Toplevel *t = find(id);
    if (!t || !m_seat)
        return;
    zwlr_foreign_toplevel_handle_v1_activate(t->handle, m_seat);
    flush();
}

void Backend::setMinimized(quint64 id, bool on)
{
    Toplevel *t = find(id);
    if (!t)
        return;
    if (on)
        zwlr_foreign_toplevel_handle_v1_set_minimized(t->handle);
    else
        zwlr_foreign_toplevel_handle_v1_unset_minimized(t->handle);
    flush();
}

void Backend::setMaximized(quint64 id, bool on)
{
    Toplevel *t = find(id);
    if (!t)
        return;
    if (on)
        zwlr_foreign_toplevel_handle_v1_set_maximized(t->handle);
    else
        zwlr_foreign_toplevel_handle_v1_unset_maximized(t->handle);
    flush();
}

void Backend::close(quint64 id)
{
    if (Toplevel *t = find(id)) {
        zwlr_foreign_toplevel_handle_v1_close(t->handle);
        flush();
    }
}

}  // namespace

WindowBackend *createWindowBackend(QObject *parent)
{
    return new Backend(parent);
}

}  // namespace wp::platform::wayland
