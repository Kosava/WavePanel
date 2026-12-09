// X11: raspored tastature preko XKB proširenja, na zasebnoj vezi ka X serveru.
//
// Spisak rasporeda piše u svojstvu _XKB_RULES_NAMES na korenskom prozoru (tu ga ostavlja
// setxkbmap), a aktivni raspored je XKB "grupa". Promena grupe važi za ceo ekran.
#include "platform.h"
#include "../i18n.h"

#include <QLoggingCategory>
#include <QSocketNotifier>

#include <xcb/xcb.h>
// xkb.h koristi "explicit" kao ime polja, što je u C++-u rezervisana reč
#define explicit explicit_
#include <xcb/xkb.h>
#undef explicit
#include <cstdlib>
#include <cstring>

Q_DECLARE_LOGGING_CATEGORY(lcPlatform)

namespace wp::platform::x11 {

namespace {

class XkbKeyboard : public KeyboardBackend
{
public:
    explicit XkbKeyboard(QObject *parent) : KeyboardBackend(parent)
    {
        m_c = xcb_connect(nullptr, nullptr);
        if (!m_c || xcb_connection_has_error(m_c)) {
            qCWarning(lcPlatform).noquote() << Tr::tr("Keyboard: cannot open a connection to the X server");
            return;
        }
        const xcb_query_extension_reply_t *ext = xcb_get_extension_data(m_c, &xcb_xkb_id);
        if (!ext || !ext->present) {
            qCWarning(lcPlatform).noquote() << Tr::tr("Keyboard: the X server has no XKB");
            return;
        }
        m_firstEvent = ext->first_event;
        xcb_xkb_use_extension_reply_t *use =
            xcb_xkb_use_extension_reply(m_c, xcb_xkb_use_extension(m_c, 1, 0), nullptr);
        const bool supported = use && use->supported;
        free(use);
        if (!supported) {
            qCWarning(lcPlatform).noquote() << Tr::tr("Keyboard: XKB version is not supported");
            return;
        }

        m_root = xcb_setup_roots_iterator(xcb_get_setup(m_c)).data->root;
        m_rulesAtom = atom("_XKB_RULES_NAMES");

        // promena grupe (rasporeda) i zamena cele mape tastature
        xcb_xkb_select_events_details_t details = {};
        details.affectState = XCB_XKB_STATE_PART_GROUP_STATE | XCB_XKB_STATE_PART_GROUP_LOCK;
        details.stateDetails = details.affectState;
        const uint16_t which = XCB_XKB_EVENT_TYPE_STATE_NOTIFY | XCB_XKB_EVENT_TYPE_NEW_KEYBOARD_NOTIFY;
        xcb_xkb_select_events_aux(m_c, XCB_XKB_ID_USE_CORE_KBD, which, 0,
                                  XCB_XKB_EVENT_TYPE_NEW_KEYBOARD_NOTIFY, 0, 0, &details);
        // setxkbmap menja svojstvo na korenskom prozoru
        const uint32_t mask = XCB_EVENT_MASK_PROPERTY_CHANGE;
        xcb_change_window_attributes(m_c, m_root, XCB_CW_EVENT_MASK, &mask);
        xcb_flush(m_c);

        m_notifier = new QSocketNotifier(xcb_get_file_descriptor(m_c), QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, [this] { drain(); });
        m_ok = true;
    }

    ~XkbKeyboard() override
    {
        delete m_notifier;
        if (m_c)
            xcb_disconnect(m_c);
    }

    bool ok() const { return m_ok; }

    void setGroup(int index) override
    {
        if (!m_ok || index < 0 || index > 3)
            return;
        xcb_xkb_latch_lock_state(m_c, XCB_XKB_ID_USE_CORE_KBD, 0, 0, 1, uint8_t(index), 0, 0, 0);
        xcb_flush(m_c);
    }

    void refresh() override
    {
        if (!m_ok)
            return;
        KeyboardLayouts state;
        readNames(state);
        xcb_xkb_get_state_reply_t *reply =
            xcb_xkb_get_state_reply(m_c, xcb_xkb_get_state(m_c, XCB_XKB_ID_USE_CORE_KBD), nullptr);
        if (reply) {
            state.current = reply->group;
            free(reply);
        }
        publish(state);
    }

private:
    xcb_atom_t atom(const char *name)
    {
        xcb_intern_atom_reply_t *reply =
            xcb_intern_atom_reply(m_c, xcb_intern_atom(m_c, 0, uint16_t(strlen(name)), name), nullptr);
        const xcb_atom_t value = reply ? reply->atom : xcb_atom_t(XCB_ATOM_NONE);
        free(reply);
        return value;
    }

    // _XKB_RULES_NAMES: pravila, model, rasporedi, varijante, opcije — razdvojeni nulom
    void readNames(KeyboardLayouts &state)
    {
        xcb_get_property_reply_t *reply = xcb_get_property_reply(
            m_c, xcb_get_property(m_c, 0, m_root, m_rulesAtom, XCB_ATOM_STRING, 0, 1024), nullptr);
        if (!reply)
            return;
        const QByteArray raw(static_cast<const char *>(xcb_get_property_value(reply)),
                             xcb_get_property_value_length(reply));
        free(reply);
        const QList<QByteArray> parts = raw.split('\0');
        if (parts.size() < 3)
            return;
        const QStringList layouts = QString::fromLatin1(parts.at(2)).split(QLatin1Char(','));
        const QStringList variants = QString::fromLatin1(parts.value(3)).split(QLatin1Char(','));
        for (int i = 0; i < layouts.size() && i < 4; ++i) {
            if (layouts.at(i).isEmpty())
                continue;
            state.layouts << layouts.at(i);
            state.variants << variants.value(i);
        }
    }

    void publish(KeyboardLayouts state)
    {
        if (state.layouts.isEmpty())
            state.current = 0;
        else if (state.current >= state.layouts.size())
            state.current = state.layouts.size() - 1;
        if (changed)
            changed(state);
    }

    void drain()
    {
        bool dirty = false;
        while (xcb_generic_event_t *event = xcb_poll_for_event(m_c)) {
            const uint8_t type = event->response_type & 0x7f;
            if (type == m_firstEvent) {
                dirty = true;       // promena grupe ili nova mapa
            } else if (type == XCB_PROPERTY_NOTIFY) {
                const auto *pe = reinterpret_cast<const xcb_property_notify_event_t *>(event);
                if (pe->atom == m_rulesAtom)
                    dirty = true;
            }
            free(event);
        }
        if (xcb_connection_has_error(m_c)) {
            delete m_notifier;      // X server je nestao
            m_notifier = nullptr;
            m_ok = false;
            return;
        }
        if (dirty)
            refresh();
    }

    xcb_connection_t *m_c = nullptr;
    xcb_window_t m_root = XCB_WINDOW_NONE;
    xcb_atom_t m_rulesAtom = XCB_ATOM_NONE;
    QSocketNotifier *m_notifier = nullptr;
    uint8_t m_firstEvent = 0;
    bool m_ok = false;
};

}  // namespace

KeyboardBackend *createKeyboardBackend(QObject *parent)
{
    auto *keyboard = new XkbKeyboard(parent);
    if (keyboard->ok())
        return keyboard;
    delete keyboard;
    return nullptr;
}

}  // namespace wp::platform::x11
