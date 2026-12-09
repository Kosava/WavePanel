// X11: kratak pritisak na Super (Windows) taster otvara meni — bez diranja podešavanja
// menadžera prozora i bez kvarenja kombinacija Super+nešto.
//
// Slušamo "sirove" događaje tastature (XInput2) na zasebnoj vezi ka X serveru. Ništa se ne
// hvata i ne presreće: Openbox i dalje dobija Super+D i ostale svoje prečice. Meni se otvara
// samo ako je Super pritisnut i pušten sam, bez drugog tastera ili klika između.
#include "platform.h"
#include "../i18n.h"

#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QObject>
#include <QSet>
#include <QSocketNotifier>

#include <xcb/xcb.h>
#include <xcb/xinput.h>
#include <cstdlib>
#include <cstdint>

Q_DECLARE_LOGGING_CATEGORY(lcPlatform)

namespace wp::platform::x11 {

namespace {

constexpr uint32_t kSuperL = 0xffeb, kSuperR = 0xffec;
constexpr int kMaxTapMs = 600;      // duže držanje nije "kucanje" tastera

class SuperKeyWatcher : public QObject
{
public:
    SuperKeyWatcher(std::function<void()> tapped, QObject *parent)
        : QObject(parent), m_tapped(std::move(tapped))
    {
        m_c = xcb_connect(nullptr, nullptr);
        if (!m_c || xcb_connection_has_error(m_c)) {
            qCWarning(lcPlatform).noquote() << Tr::tr("Super key: cannot open a connection to the X server");
            return;
        }
        const xcb_query_extension_reply_t *ext = xcb_get_extension_data(m_c, &xcb_input_id);
        if (!ext || !ext->present) {
            qCWarning(lcPlatform).noquote() << Tr::tr("Super key: the X server has no XInput2");
            return;
        }
        m_opcode = ext->major_opcode;
        // 2.1: sirovi događaji stižu i dok neko drži tastaturu (npr. naš otvoren meni)
        free(xcb_input_xi_query_version_reply(m_c, xcb_input_xi_query_version(m_c, 2, 1), nullptr));

        const xcb_setup_t *setup = xcb_get_setup(m_c);
        const xcb_window_t root = xcb_setup_roots_iterator(setup).data->root;
        findSuperKeycodes(setup);
        if (m_super.isEmpty()) {
            qCWarning(lcPlatform).noquote() << Tr::tr("Super key: the keyboard has no Super_L/Super_R");
            return;
        }

        struct {
            xcb_input_event_mask_t head;
            uint32_t mask;
        } select;
        select.head.deviceid = XCB_INPUT_DEVICE_ALL_MASTER;
        select.head.mask_len = 1;
        select.mask = XCB_INPUT_XI_EVENT_MASK_RAW_KEY_PRESS | XCB_INPUT_XI_EVENT_MASK_RAW_KEY_RELEASE
            | XCB_INPUT_XI_EVENT_MASK_RAW_BUTTON_PRESS;
        xcb_input_xi_select_events(m_c, root, 1, &select.head);
        xcb_flush(m_c);

        m_notifier = new QSocketNotifier(xcb_get_file_descriptor(m_c), QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, [this] { drain(); });
        m_ok = true;
    }

    ~SuperKeyWatcher() override
    {
        delete m_notifier;
        if (m_c)
            xcb_disconnect(m_c);
    }

    bool ok() const { return m_ok; }

private:
    void findSuperKeycodes(const xcb_setup_t *setup)
    {
        const uint8_t first = setup->min_keycode;
        const uint8_t count = uint8_t(setup->max_keycode - first + 1);
        xcb_get_keyboard_mapping_reply_t *map =
            xcb_get_keyboard_mapping_reply(m_c, xcb_get_keyboard_mapping(m_c, first, count), nullptr);
        if (!map)
            return;
        const xcb_keysym_t *syms = xcb_get_keyboard_mapping_keysyms(map);
        const int per = map->keysyms_per_keycode;
        for (int i = 0; i < count; ++i) {
            for (int j = 0; j < per; ++j) {
                const xcb_keysym_t sym = syms[i * per + j];
                if (sym == kSuperL || sym == kSuperR)
                    m_super.insert(first + i);
            }
        }
        free(map);
    }

    void drain()
    {
        while (xcb_generic_event_t *event = xcb_poll_for_event(m_c)) {
            if ((event->response_type & 0x7f) == XCB_GE_GENERIC) {
                const auto *ge = reinterpret_cast<const xcb_ge_generic_event_t *>(event);
                if (ge->extension == m_opcode)
                    handle(ge->event_type, reinterpret_cast<const xcb_input_raw_key_press_event_t *>(event)->detail);
            }
            free(event);
        }
        if (xcb_connection_has_error(m_c)) {
            delete m_notifier;      // X server je nestao; ne vrtimo se u prazno
            m_notifier = nullptr;
        }
    }

    void handle(uint16_t type, uint32_t keycode)
    {
        if (type == XCB_INPUT_RAW_BUTTON_PRESS) {
            m_clean = false;        // Super + klik (npr. pomeranje prozora) nije kucanje
            return;
        }
        const bool super = m_super.contains(keycode);
        if (type == XCB_INPUT_RAW_KEY_PRESS) {
            if (!super) {
                m_others.insert(keycode);
                m_clean = false;    // Super + D, Super + strelica…
            } else if (!m_down) {   // ponavljanje dok se drži ne računamo
                m_down = true;
                m_clean = m_others.isEmpty();   // npr. Alt je već pritisnut → nije samo Super
                m_timer.start();
            }
        } else if (type == XCB_INPUT_RAW_KEY_RELEASE) {
            if (!super) {
                m_others.remove(keycode);
            } else if (m_down) {
                m_down = false;
                if (m_clean && m_timer.elapsed() <= kMaxTapMs && m_tapped)
                    m_tapped();
            }
        }
    }

    std::function<void()> m_tapped;
    xcb_connection_t *m_c = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    uint8_t m_opcode = 0;
    QSet<uint32_t> m_super, m_others;
    bool m_down = false, m_clean = false, m_ok = false;
    QElapsedTimer m_timer;
};

}  // namespace

QObject *watchSuperKey(std::function<void()> tapped, QObject *parent)
{
    auto *watcher = new SuperKeyWatcher(std::move(tapped), parent);
    if (!watcher->ok()) {
        delete watcher;
        return nullptr;
    }
    return watcher;
}

}  // namespace wp::platform::x11
