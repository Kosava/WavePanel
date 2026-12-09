// Platformski sloj: kako se panel "zakači" za ivicu ekrana.
//   Wayland (labwc, sway, Hyprland…): wlr-layer-shell preko LayerShellQt
//   X11 (Openbox, i3, xfwm…):         dock prozor + _NET_WM_STRUT_PARTIAL
#pragma once

#include <QObject>
#include <QPointer>
#include <QScreen>
#include <QRect>
#include <QStringList>
#include <functional>
#include <QSize>
#include <QString>

class QObject;
class QWindow;
class QScreen;

namespace wp {
class WindowBackend;
}

namespace wp::platform {

enum class Kind { Wayland, X11, Windowed };

struct PanelSpec {
    QString position = QStringLiteral("bottom");   // bottom | top | left | right
    QString layer = QStringLiteral("top");
    bool exclusive = true;
    bool fullWidth = true;
    int thickness = 40;
    int margin = 0;         // odmak od ivice ekrana
    int marginSide = 0;     // odmak od krajeva
    // QPointer: kad se monitor isključi, postaje nullptr umesto da pokazuje na obrisan ekran
    QPointer<QScreen> screen;

    bool vertical() const { return position == QLatin1String("left") || position == QLatin1String("right"); }
};

struct PopupSpec {
    QWindow *panel = nullptr;
    PanelSpec panelSpec;
    QRect anchor;           // dugme, u koordinatama prozora panela
    QSize size;
    int gap = 6;            // razmak između panela i popupa
    bool keyboard = false;
    bool centered = false;  // na sredini ekrana umesto uz dugme
};

// Pre QGuiApplication: bira backend. windowed = običan prozor (za probu).
void preInit(bool windowed);
Kind kind();
// Da li prozori mogu da budu providni (Wayland: uvek; X11: samo uz kompozitor, npr. picom).
bool composited();

// Pre prvog show(): veličina, sidra, rezervisan prostor.
void setupPanel(QWindow *window, const PanelSpec &spec);
// Posle promene veličine (width = "auto").
void updatePanel(QWindow *window, const PanelSpec &spec);
// Postavi i prikaži popup/tooltip uz dugme na panelu. Vraća gde unutar prozora popupa
// treba nacrtati sadržaj: na Waylandu je popup sa tastaturom providna površina preko
// celog ekrana (da klik sa strane može da ga zatvori), pa sadržaj nije u uglu (0, 0).
QPoint showPopup(QWindow *popup, const PopupSpec &spec);

// Gde je gornji levi ugao panela unutar njegovog ekrana (Wayland to ne javlja klijentu).
QPoint panelOrigin(const PanelSpec &spec, const QSize &panelSize);
// Gornji levi ugao popupa unutar ekrana, da stane na ekran i bude centriran na dugme.
QPoint popupOrigin(const PopupSpec &spec, const QSize &panelSize);

// Raspored tastature. Backend javlja stanje kroz `changed` (i odmah posle refresh()).
struct KeyboardLayouts {
    QStringList layouts, variants;
    int current = 0;
};
class KeyboardBackend : public QObject
{
public:
    using QObject::QObject;
    virtual void setGroup(int index) = 0;
    virtual void refresh() = 0;
    std::function<void(const KeyboardLayouts &)> changed;
};

namespace wayland {
WindowBackend *createWindowBackend(QObject *parent);
void preInit();
void setupPanel(QWindow *window, const PanelSpec &spec);
void updatePanel(QWindow *window, const PanelSpec &spec);
QPoint showPopup(QWindow *popup, const PopupSpec &spec);
}
namespace x11 {
// Prati kratak pritisak na Super taster; vraća objekat (brisanjem prestaje) ili nullptr.
QObject *watchSuperKey(std::function<void()> tapped, QObject *parent);
WindowBackend *createWindowBackend(QObject *parent);
// nullptr ako X server nema XKB
KeyboardBackend *createKeyboardBackend(QObject *parent);
bool composited();
void setupPanel(QWindow *window, const PanelSpec &spec);
void updatePanel(QWindow *window, const PanelSpec &spec);
QPoint showPopup(QWindow *popup, const PopupSpec &spec);
}

}  // namespace wp::platform
