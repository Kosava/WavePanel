#include "platform.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QScreen>
#include <QWindow>

Q_LOGGING_CATEGORY(lcPlatform, "wavepanel.platform")

namespace wp::platform {

static bool g_windowed = false;

void preInit(bool windowed)
{
    g_windowed = windowed;
    if (windowed)
        return;
#ifdef WAVEPANEL_HAVE_WAYLAND
    const QByteArray forced = qgetenv("QT_QPA_PLATFORM");
    const bool wantsWayland = forced.isEmpty() ? !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
                                               : forced.startsWith("wayland");
    if (wantsWayland)
        wayland::preInit();
#endif
}

Kind kind()
{
    if (g_windowed)
        return Kind::Windowed;
    const QString name = QGuiApplication::platformName();
#ifdef WAVEPANEL_HAVE_WAYLAND
    if (name.startsWith(QLatin1String("wayland")))
        return Kind::Wayland;
#endif
#ifdef WAVEPANEL_HAVE_X11
    if (name == QLatin1String("xcb"))
        return Kind::X11;
#endif
    return Kind::Windowed;
}

bool composited()
{
#ifdef WAVEPANEL_HAVE_X11
    if (kind() == Kind::X11)
        return x11::composited();
#endif
    return true;
}

QPoint panelOrigin(const PanelSpec &spec, const QSize &panelSize)
{
    const QSize screen = spec.screen ? spec.screen->geometry().size() : QSize(1920, 1080);
    int x = 0, y = 0;
    if (spec.vertical()) {
        x = spec.position == QLatin1String("left") ? spec.margin : screen.width() - spec.margin - panelSize.width();
        y = spec.fullWidth ? spec.marginSide : (screen.height() - panelSize.height()) / 2;
    } else {
        y = spec.position == QLatin1String("top") ? spec.margin : screen.height() - spec.margin - panelSize.height();
        x = spec.fullWidth ? spec.marginSide : (screen.width() - panelSize.width()) / 2;
    }
    return {x, y};
}

QPoint popupOrigin(const PopupSpec &spec, const QSize &panelSize)
{
    const PanelSpec &p = spec.panelSpec;
    const QSize screen = p.screen ? p.screen->geometry().size() : QSize(1920, 1080);
    const QPoint origin = panelOrigin(p, panelSize);
    const QPoint center = origin + spec.anchor.center();
    const int edge = 4;     // popup ne ide baš do ivice ekrana
    if (spec.centered)
        return {qMax(edge, (screen.width() - spec.size.width()) / 2),
                qMax(edge, (screen.height() - spec.size.height()) / 2)};
    int x, y;
    if (p.vertical()) {
        y = center.y() - spec.size.height() / 2;
        x = p.position == QLatin1String("left") ? origin.x() + panelSize.width() + spec.gap
                                                : origin.x() - spec.gap - spec.size.width();
    } else {
        x = center.x() - spec.size.width() / 2;
        y = p.position == QLatin1String("top") ? origin.y() + panelSize.height() + spec.gap
                                               : origin.y() - spec.gap - spec.size.height();
    }
    x = qBound(edge, x, qMax(edge, screen.width() - spec.size.width() - edge));
    y = qBound(edge, y, qMax(edge, screen.height() - spec.size.height() - edge));
    return {x, y};
}

static void setupWindowed(QWindow *window, const PanelSpec &spec)
{
    window->setFlags(Qt::Window);
    window->setTitle(QStringLiteral("WavePanel (--windowed)"));
    if (spec.vertical())
        window->resize(spec.thickness, 600);
    else
        window->resize(spec.fullWidth ? 1100 : window->width(), spec.thickness);
}

void setupPanel(QWindow *window, const PanelSpec &spec)
{
    switch (kind()) {
#ifdef WAVEPANEL_HAVE_WAYLAND
    case Kind::Wayland: wayland::setupPanel(window, spec); return;
#endif
#ifdef WAVEPANEL_HAVE_X11
    case Kind::X11: x11::setupPanel(window, spec); return;
#endif
    default: setupWindowed(window, spec); return;
    }
}

void updatePanel(QWindow *window, const PanelSpec &spec)
{
    switch (kind()) {
#ifdef WAVEPANEL_HAVE_WAYLAND
    case Kind::Wayland: wayland::updatePanel(window, spec); return;
#endif
#ifdef WAVEPANEL_HAVE_X11
    case Kind::X11: x11::updatePanel(window, spec); return;
#endif
    default: return;
    }
}

QPoint showPopup(QWindow *popup, const PopupSpec &spec)
{
    switch (kind()) {
#ifdef WAVEPANEL_HAVE_WAYLAND
    case Kind::Wayland: return wayland::showPopup(popup, spec);
#endif
#ifdef WAVEPANEL_HAVE_X11
    case Kind::X11: return x11::showPopup(popup, spec);
#endif
    default: {
        // probni režim: popup kao običan prozor bez okvira iznad/ispod dugmeta
        popup->setFlags(Qt::ToolTip | Qt::FramelessWindowHint);
        popup->resize(spec.size);
        const QPoint local = popupOrigin(spec, spec.panel->size()) - panelOrigin(spec.panelSpec, spec.panel->size());
        popup->setPosition(spec.panel->mapToGlobal(QPoint(0, 0)) + local);
        popup->show();
        return {};
    }
    }
}

}  // namespace wp::platform
