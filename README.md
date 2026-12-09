# WavePanel (Qt)

*English · [Srpski](README.sr.md)*

A modular, themeable panel in the spirit of tint2 — **C++ / Qt6 / QML**.
It runs on **Wayland** (labwc, sway, Hyprland… through wlr-layer-shell) and on **X11**
(Openbox, xfwm4, i3… as a dock window that reserves the screen edge).

This is a rewrite of the Python/GTK4 WavePanel. It installs as `wavepanel-qt` and has its
own config (`~/.config/wavepanel-qt/`), so it can live next to the old version.

## Features

- core: TOML config, themes, live changes without a restart
- panel at the bottom/top/left/right, full width or `width = "auto"`, multiple monitors
- Wayland and X11 backends, tooltips and popups as separate windows
- plugins: `menu`, `launcher`, `taskbar`, `tray`, `weather`, `volume`, `network`,
  `battery`, `keyboard`, `clock` (with a calendar), `showdesktop`, `executor`, `separator`, `spacer`
- 17 themes (11 dark, 6 light)
- your own plugins as QML files and your own themes as `theme.toml`
- a settings window and a theme editor with a color picker
- languages: English (default) and Serbian (Latin script) — see [Language](#language)

## Language

The panel and the settings are in English by default. Change it on the
**Panel → Language** page of the settings, or in `config.toml`:

    language = "sr"         # en | sr | auto (the system language, if there is a translation)

The change applies right away, to the panel and to an open settings window. Day and month
names in the clock and calendar follow the panel language (not the system locale), as do
application names in the menu (from `.desktop` files) and place names in the forecast.
The first day of the week follows the system.

## Settings and theme editor

Right-click an empty spot on the panel → **Panel settings…**, or from a terminal
`wavepanel-qt --settings` (also `--settings themes`, `layout`, `plugins`).

- **Panel** — language, screen edge, width, theme, icon theme, sizes that normally come from the theme
- **Layout** — which plugins are in which section; arrows change the order and the section
- **Plugins** — settings for each plugin, with a button to reset to the default
- **Themes** — theme picker and editor: “Copy and edit” makes your own copy of a built-in
  theme, and colors (with a picker and opacity), shape, sizes and font change live on the panel

The settings edit the same `config.toml` you can edit by hand: only the line with the changed
option is touched, and your comments and file layout stay. Your themes are in
`~/.config/wavepanel-qt/themes/`.

Quick launch can be edited without the settings too: right-click an application in the menu →
“Add to quick launch”, right-click an icon in quick launch → move or remove.

## System tray and status plugins

**tray** — application icons using the StatusNotifierItem protocol (Qt and Electron apps,
nm-applet `--indicator`, Discord, Telegram, Steam…). Left click activates the application,
right click opens its menu, middle click is the secondary action, and the wheel is passed to
the application. If no other program keeps the list of icons, the panel does it (and takes
over if that program goes away). Old XEmbed icons (X11 only) are not supported.

    [plugins.tray]
    show_passive = false    # also icons that the application marks as passive
    hide = ["nm-applet"]    # IDs you don't want (shown by wavepanel-qt -d)

**volume** — the wheel changes the volume, middle click mutes, click opens a slider.
Uses `pactl` (PulseAudio or pipewire-pulse), or `wpctl` if there is no `pactl`.

**network** — connection name, type, address, Wi-Fi signal strength and a Wi-Fi switch through
NetworkManager (also when it starts after the panel). Without it, only the interface and
address are shown. `show_speed = true` adds the download speed to the panel.

**battery** — percentage and remaining time; hides itself on a computer without a battery.
Below `low` and `critical` percent it sends a notification (`notify-send`).

**keyboard** — the current keyboard layout (e.g. `US`, `RS`). Click or scroll switches to the
next one, right click opens the list. Works on X11 (Openbox); labwc doesn't tell the panel which
layout is active, so the plugin hides itself there. You can set the layouts in the plugin itself
(needs `setxkbmap`), or leave it empty and use the ones already set up in the system:

    [plugins.keyboard]
    layouts = ["us", "rs(latin)", "rs"]     # rs = Cyrillic
    labels  = ["EN", "SR", "ЋИР"]           # optional

**weather** — forecast from Open-Meteo (no account or key): current conditions, the next hours
and days. The place is changed from the popup (“Change place”) or in the config:

    [plugins.weather]
    city = "Belgrade"       # or latitude / longitude
    units = "celsius"
    interval = 15           # minutes
    days = 5

The weather plugin sends the place name to Open-Meteo; if you don't want that, remove
`"weather"` from the layout.

## Menu

Click the button, press the Super key or run `wavepanel-qt --toggle-menu`.

- just type — search goes through the name, description, keywords and command name, ignoring
  diacritics and script (“podesavanja” finds “Podešavanja” and “Подешавања”)
- up/down arrows select, Enter launches, Tab changes the category, Esc clears the search and
  then closes the menu
- “Frequently used” fills itself from what you launch from the menu
- logout, reboot and power off need a second click (`confirm = false` turns that off)

Style in `[plugins.menu]`:

    layout = "classic"      # classic (categories on the left) | grid (tiles) | list (just a list)
    align = "button"        # button | center (middle of the screen)
    header = "bottom"       # top | bottom — user and power buttons
    theme = "latte"         # the menu in a different theme than the panel; "" = same as the panel

### Super key

On labwc (0.7.3 or newer) the panel writes the binding to `~/.config/labwc/rc.xml` on the first
start, with a backup `rc.xml.wavepanel.bak`. If you remove the binding later, it won't bring it
back. By hand: `wavepanel-qt --setup-labwc`. To turn it off: `super_key = false` in `[panel]`.

On X11 (Openbox and others) the panel watches the keyboard itself: a short press of Super opens
the menu, while Super+D, Super+click and other combinations stay with the window manager.
Nothing is written to `rc.xml`.

Super+D (show desktop) is Openbox's own shortcut. If it doesn't work, this is missing inside
`<keyboard>` in `~/.config/openbox/rc.xml`:

    <keybind key="W-d">
      <action name="ToggleShowDesktop"/>
    </keybind>

then `openbox --reconfigure`. The `"showdesktop"` button on the panel does the same.

## Taskbar

Works on Wayland (compositors with `wlr-foreign-toplevel-management`: labwc, sway, Hyprland,
wayfire, river) and on X11 (window managers with EWMH: Openbox, xfwm4, i3…).

- left click: raise the window, or minimize it if it is already active
- middle click: close
- right click: menu (minimize, maximize, close)
- wheel down minimizes the window, wheel up raises it
- when space runs out, tasks shrink evenly

Everything is set in `[plugins.taskbar]`:

    show_titles = true
    fixed_width = true          # all tasks the same width
    only_current_output = false # only windows on this panel's monitor
    sort = "open"               # open | app | title
    left_click = "toggle"       # toggle | activate | minimize | maximize | close | menu | none
    middle_click = "close"
    right_click = "menu"
    scroll = "minimize"         # minimize | cycle | none

Theme variables: `task_width`, `task_spacing`, `task_fg_active`, `task_indicator`,
`task_indicator_height` (0 = no line), `task_minimized_opacity`.

## Installation (Arch)

    cd packaging/arch
    makepkg -si

By hand:

    sudo pacman -S --needed qt6-base qt6-declarative qt6-svg qt6-wayland layer-shell-qt wayland libxcb tomlplusplus cmake ninja qt6-tools
    cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr
    cmake --build build
    sudo cmake --install build

One platform only: `-DWAVEPANEL_X11=OFF` or `-DWAVEPANEL_WAYLAND=OFF`.

## Running

    wavepanel-qt                # the panel
    wavepanel-qt --theme pill   # if it is already running: change its theme
    wavepanel-qt --reload       # reload the config and theme
    wavepanel-qt --quit
    wavepanel-qt --list-themes
    wavepanel-qt --settings     # settings and theme editor
    wavepanel-qt --toggle-menu  # open/close the menu
    wavepanel-qt --windowed     # an ordinary window, for trying out themes and plugins
    wavepanel-qt -d             # verbose output

Autostart:

- labwc — in `~/.config/labwc/autostart`:  `wavepanel-qt >/dev/null 2>&1 &`
- Openbox — in `~/.config/openbox/autostart`:  `wavepanel-qt &`

### A note on X11

Without a compositor, X11 can't do transparent windows. The panel detects that: floating themes
(pill, latte) then get a solid background and popups get square corners. For transparency and
rounded corners, start `picom` before the panel.

## Config

`~/.config/wavepanel-qt/config.toml` is created on the first start, with an explanation of every
option. Changes apply as soon as you save the file. A mistake in the file doesn't take the panel
down: the last valid config stays, and the output says what is wrong.

    language = "en"
    theme = "default"

    [panel]
    position = "bottom"     # bottom | top | left | right
    width = "full"          # full | auto

    [layout]
    start  = ["menu", "launcher", "separator", "taskbar"]
    center = []
    end    = ["tray", "weather", "volume", "network", "battery", "separator", "clock"]

`"name#instance"` makes several copies of the same plugin, each with its own
`[plugins."name#instance"]`.

## Themes

A theme is a folder with `theme.toml` in `~/.config/wavepanel-qt/themes/<name>/`.
You only list what you change; the rest comes from the defaults
(`data/theme-defaults.toml` in the source has the list of all variables).

    [meta]
    name = "Mine"
    dark = true

    [panel]                 # sizes
    height = 38
    margin = 8              # > 0 = floating panel
    spacing = 2

    [vars]                  # colors and shape
    bg = "rgba(17, 20, 28, 0.94)"
    accent = "#ff8800"
    item_radius = 15
    section_bg = "#1e1e2e"  # section background → "pills"
    section_radius = 19

    [plugin.clock]          # the look of one plugin
    bg = "#d79921"
    fg = "$accent"          # $name = the value of another variable
    bold = true

    [plugin."executor#ram"] # or of just one instance
    bg = "#458588"

Colors change live as you save `theme.toml`.

## Your own plugin

A QML file in `~/.config/wavepanel-qt/plugins/`; the file name is the plugin name with a capital
first letter (`Hello.qml` → `"hello"` in the layout):

    import QtQuick 2.15
    import WavePanel 1.0
    import WavePanel.Native 1.0

    PluginBase {
        id: root
        Process {                       // shell command, repeated every 10 s
            id: proc
            command: "uname -r"
            interval: 10
        }
        PanelButton {
            panel: root.panel
            tooltip: qsTr("Kernel version")
            onClicked: app.run("foot")
            PanelText { text: root.opt("prefix", "") + proc.output.trim(); color: root.fg }
        }
    }

Available:

- `root.opt("key", default)` — the value from `[plugins.hello]`
- `root.fg`, `root.bold`, `root.tv("key", …)` — the look from the theme
- `theme.<variable>` — everything from `[vars]`
- `app.run(command)`, `app.launch("firefox")`, `app.desktopEntry(id)`, `app.strftime(format)`, `app.language`
- `panel.togglePopup(component, button)`, `panel.vertical`, `panel.thickness`, `panel.iconSize`
- `app.apps` — installed applications (`search(query, category)`, `categories()`, `launch(id)`)
- `app.windows` — open windows (`activate`, `minimize`, `close`, `toggleMaximize`)
- components: `PanelButton`, `PanelText`, `Icon`, `PopupFrame`, `MenuList`, `Process`, `TaskModel`

## Code layout

    src/            C++: config, themes, panel windows, window list, Process, .desktop, icons, i18n
    src/platform/   wayland_layer.cpp + wayland_windows.cpp, x11_dock.cpp + x11_windows.cpp, x11_keyboard.cpp
    protocols/      Wayland protocol for the window list
    qml/            Panel.qml, Section.qml
    qml/WavePanel/  components for plugins
    qml/plugins/    built-in plugins
    qml/settings/   the settings window
    data/           default config, themes and the plugin settings schema (plugins.json)
    i18n/           translations (wavepanel_sr.ts); the text in the code is English
    tools/          update-translations.py
    packaging/arch/ PKGBUILD

New QML files and themes are picked up automatically on the next build (there is no
hand-written `resources.qrc` any more).

## Translations

The text in the code is English (`qsTr("…")` in QML, `tr("…")` in C++); translations live in
`i18n/wavepanel_<language>.ts` and are built into the program (needs `lrelease` from `qt6-tools`).

- after changing or adding text: `python3 tools/update-translations.py` (lupdate) — new
  strings go into the `.ts` files as unfinished
- translate in Qt Linguist (`linguist6 i18n/wavepanel_sr.ts`) or by hand
- a new language: copy `wavepanel_sr.ts` to e.g. `wavepanel_de.ts`, set `language="de"`, clear the
  translations and run the script; after a build it shows up in the language choice
