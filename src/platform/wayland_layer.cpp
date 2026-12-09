// Wayland: panel i popupi su wlr-layer-shell površine (LayerShellQt).
#include "platform.h"
#include "../i18n.h"

#include <QLoggingCategory>
#include <QMargins>
#include <QScreen>
#include <QWindow>

#include <LayerShellQt/Window>
#if LAYERSHELLQT_MAJOR < 6
#include <LayerShellQt/Shell>
#endif

Q_DECLARE_LOGGING_CATEGORY(lcPlatform)

namespace wp::platform::wayland {

using LSWindow = LayerShellQt::Window;

void preInit()
{
#if LAYERSHELLQT_MAJOR < 6
    // Stari LayerShellQt (Plasma 5): svi prozori procesa postaju layer površine.
    LayerShellQt::Shell::useLayerShell();
#endif
    // Od verzije 6 dovoljno je LayerShellQt::Window::get(prozor) pre prikazivanja.
}

static void setScreen(QWindow *window, LSWindow *ls, QScreen *screen)
{
    if (!screen)
        return;
    window->setScreen(screen);
#if LAYERSHELLQT_MAJOR < 6
    ls->setDesiredOutput(screen);
#else
    Q_UNUSED(ls);       // v6: podrazumevano se koristi ekran QWindow-a
#endif
}

static LSWindow::Layer layerOf(const QString &name)
{
    if (name == QLatin1String("bottom"))
        return LSWindow::LayerBottom;
    if (name == QLatin1String("overlay"))
        return LSWindow::LayerOverlay;
    return LSWindow::LayerTop;
}

static void apply(QWindow *window, LSWindow *ls, const PanelSpec &spec)
{
    LSWindow::Anchors anchors;
    QMargins margins;
    const int m = spec.margin, s = spec.fullWidth ? spec.marginSide : 0;
    if (spec.position == QLatin1String("top")) {
        anchors = LSWindow::AnchorTop;
        margins = QMargins(s, m, s, 0);
    } else if (spec.position == QLatin1String("left")) {
        anchors = LSWindow::AnchorLeft;
        margins = QMargins(m, s, 0, s);
    } else if (spec.position == QLatin1String("right")) {
        anchors = LSWindow::AnchorRight;
        margins = QMargins(0, s, m, s);
    } else {
        anchors = LSWindow::AnchorBottom;
        margins = QMargins(s, 0, s, m);
    }
    if (spec.fullWidth) {       // razvuci između dve suprotne ivice
        if (spec.vertical())
            anchors |= LSWindow::Anchors(LSWindow::AnchorTop | LSWindow::AnchorBottom);
        else
            anchors |= LSWindow::Anchors(LSWindow::AnchorLeft | LSWindow::AnchorRight);
    }
    ls->setAnchors(anchors);
    ls->setMargins(margins);
    // Kompozitor sam dodaje marginu na rezervisani prostor.
    ls->setExclusiveZone(spec.exclusive ? spec.thickness : 0);

    const QSize screen = spec.screen ? spec.screen->geometry().size() : QSize(1920, 1080);
    if (spec.vertical())
        window->resize(spec.thickness, spec.fullWidth ? screen.height() - 2 * s : window->height());
    else
        window->resize(spec.fullWidth ? screen.width() - 2 * s : window->width(), spec.thickness);
}

void setupPanel(QWindow *window, const PanelSpec &spec)
{
    window->setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    LSWindow *ls = LSWindow::get(window);
    if (!ls) {
        qCWarning(lcPlatform).noquote() << Tr::tr("LayerShellQt is not available — does the compositor support wlr-layer-shell?");
        return;
    }
    ls->setScope(QStringLiteral("wavepanel"));
    ls->setLayer(layerOf(spec.layer));
    ls->setKeyboardInteractivity(LSWindow::KeyboardInteractivityNone);
    setScreen(window, ls, spec.screen);
    apply(window, ls, spec);
}

void updatePanel(QWindow *window, const PanelSpec &spec)
{
    if (LSWindow *ls = LSWindow::get(window))
        apply(window, ls, spec);
}

QPoint showPopup(QWindow *popup, const PopupSpec &spec)
{
    const PanelSpec &p = spec.panelSpec;
    if (popup->isVisible())
        popup->hide();          // nova površina sa novim merama
    popup->setFlag(Qt::FramelessWindowHint, true);

    LSWindow *ls = LSWindow::get(popup);
    if (!ls)
        return {};
    ls->setScope(QStringLiteral("wavepanel-popup"));
    ls->setLayer(LSWindow::LayerOverlay);
    setScreen(popup, ls, p.screen);
    const QPoint pos = popupOrigin(spec, spec.panel->size());

    if (spec.keyboard) {
        // Popup sa tastaturom: providna površina preko celog ekrana. Klik bilo gde van
        // sadržaja stiže nama i zatvara popup — Wayland nema drugi način da to javi.
        const QSize screen = p.screen ? p.screen->geometry().size() : QSize(1920, 1080);
        ls->setAnchors(LSWindow::Anchors(LSWindow::AnchorTop | LSWindow::AnchorBottom
                                         | LSWindow::AnchorLeft | LSWindow::AnchorRight));
        ls->setMargins(QMargins());
        ls->setExclusiveZone(-1);       // -1 = preko svega, i preko prostora panela
        ls->setKeyboardInteractivity(LSWindow::KeyboardInteractivityExclusive);
        popup->resize(screen);
        popup->show();
        return pos;
    }

    // Tooltip: mala površina tačno uz dugme, bez tastature i bez miša.
    popup->resize(spec.size);
    ls->setExclusiveZone(0);    // 0 = poštuj prostor koji je panel rezervisao
    ls->setKeyboardInteractivity(LSWindow::KeyboardInteractivityNone);
    // Ako panel rezerviše prostor, margina se već računa od njegove unutrašnje ivice.
    const int away = spec.gap + (p.exclusive ? 0 : p.thickness + p.margin);
    LSWindow::Anchors anchors;
    QMargins margins;
    if (p.position == QLatin1String("top")) {
        anchors = LSWindow::Anchors(LSWindow::AnchorTop | LSWindow::AnchorLeft);
        margins = QMargins(pos.x(), away, 0, 0);
    } else if (p.position == QLatin1String("left")) {
        anchors = LSWindow::Anchors(LSWindow::AnchorLeft | LSWindow::AnchorTop);
        margins = QMargins(away, pos.y(), 0, 0);
    } else if (p.position == QLatin1String("right")) {
        anchors = LSWindow::Anchors(LSWindow::AnchorRight | LSWindow::AnchorTop);
        margins = QMargins(0, pos.y(), away, 0);
    } else {
        anchors = LSWindow::Anchors(LSWindow::AnchorBottom | LSWindow::AnchorLeft);
        margins = QMargins(pos.x(), 0, 0, away);
    }
    ls->setAnchors(anchors);
    ls->setMargins(margins);
    popup->show();
    return {};
}

}  // namespace wp::platform::wayland
