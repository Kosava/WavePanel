# WavePanel (Qt)

*[English](README.md) · Srpski*

Modularni, temabilni panel u duhu tint2-a — **C++ / Qt6 / QML**.
Radi na **Waylandu** (labwc, sway, Hyprland… preko wlr-layer-shell) i na **X11**
(Openbox, xfwm4, i3… kao dock prozor koji rezerviše ivicu ekrana).

Ovo je prepis Python/GTK4 WavePanela. Instalira se kao `wavepanel-qt` i ima svoj
config (`~/.config/wavepanel-qt/`), pa može da stoji pored stare verzije dok ne
stigne sve što ona ima.

## Šta ima


- jezgro: config (TOML, isti format kao ranije), teme, izmene uživo bez restarta
- panel dole/gore/levo/desno, cela širina ili `width = "auto"`, više monitora
- Wayland i X11 backend, tooltipovi i popupi kao zasebni prozori
- plugini: `menu`, `launcher`, `taskbar`, `tray`, `weather`, `volume`, `network`,
  `battery`, `keyboard`, `clock` (sa kalendarom), `showdesktop`, `executor`, `separator`, `spacer`
- 17 tema (11 tamnih, 6 svetlih)
- tvoji plugini kao QML fajlovi i tvoje teme kao `theme.toml`
- podešavanja u prozoru i editor tema sa biračem boja
- jezici: engleski (podrazumevani) i srpski latinicom — vidi [Jezik](#jezik)

## Jezik

Panel i podešavanja su podrazumevano na engleskom. Srpski se uključuje na strani
**Panel → Jezik** u podešavanjima, ili u `config.toml`:

    language = "sr"         # en | sr | auto (jezik sistema, ako za njega postoji prevod)

Promena važi odmah, i za panel i za otvoren prozor podešavanja. Na jeziku programa su i
imena dana i meseci u satu i kalendaru (bez obzira na locale sistema), imena programa u
meniju (iz `.desktop` fajlova; srpski uvek latinicom) i mesta u prognozi. Prvi dan u
nedelji ide po navici sistema.

## Podešavanja i editor tema

Desni klik na prazno mesto panela → **Podešavanja panela…**, ili iz terminala
`wavepanel-qt --settings` (može i `--settings themes`, `layout`, `plugins`).

- **Panel** — ivica ekrana, širina, tema, tema ikonica, mere koje inače određuje tema
- **Raspored** — koji plugini su u kojoj sekciji; strelice menjaju redosled i sekciju
- **Plugini** — podešavanja svakog plugina, sa dugmetom za vraćanje na podrazumevano
- **Teme** — izbor teme i editor: „Kopiraj i uredi" pravi tvoju kopiju ugrađene teme,
  a boje (sa biračem i providnošću), oblik, mere i font se menjaju uživo na panelu

Podešavanja menjaju isti `config.toml` koji možeš da uređuješ i ručno: dira se samo
red sa izmenjenom opcijom, a tvoji komentari i raspored fajla ostaju. Tvoje teme su
u `~/.config/wavepanel-qt/themes/`.

Quick launch se uređuje i bez podešavanja: desni klik na program u meniju →
„Dodaj u quick launch", desni klik na ikonicu u quick launch-u → pomeri ili ukloni.

## Sistemska traka i statusni plugini

**tray** — ikonice programa po StatusNotifierItem protokolu (Qt i Electron programi,
nm-applet `--indicator`, Discord, Telegram, Steam…). Levi klik aktivira program,
desni otvara njegov meni, srednji je sekundarna akcija, točkić se prosleđuje
programu. Ako nijedan drugi program ne vodi spisak ikonica, to radi panel.
Stare XEmbed ikonice (samo X11) nisu podržane.

    [plugins.tray]
    show_passive = false    # i ikonice koje program označi kao pasivne
    hide = ["nm-applet"]    # Id-jevi koje ne želiš (vide se sa wavepanel-qt -d)

**volume** — točkić menja jačinu, srednji klik isključuje zvuk, klik otvara klizač.
Koristi `pactl` (PulseAudio ili pipewire-pulse), a ako ga nema `wpctl`.

**network** — ime veze, vrsta, adresa, jačina Wi-Fi signala i Wi-Fi prekidač preko
NetworkManagera. Bez njega prikazuje samo interfejs i adresu. `show_speed = true`
dodaje brzinu preuzimanja na panel.

**battery** — procenat i preostalo vreme; na računaru bez baterije se sam sakrije.

**keyboard** — trenutni raspored tastature (npr. `US`, `RS`). Klik ili točkić prebacuje na
sledeći, desni klik otvara spisak. Radi na X11 (Openbox); labwc ne javlja panelu koji je
raspored aktivan, pa se tamo plugin sam sakrije. Rasporede možeš da zadaš u samom pluginu
(treba `setxkbmap`), ili ostavi prazno pa koristi one koji su već podešeni u sistemu:

    [plugins.keyboard]
    layouts = ["us", "rs(latin)", "rs"]     # rs = ćirilica
    labels  = ["EN", "SR", "ЋИР"]           # opciono
Ispod `low` i `critical` procenata šalje obaveštenje (`notify-send`).

**weather** — prognoza sa Open-Meteo (bez naloga i ključa): trenutno stanje, naredni
sati i dani. Mesto se menja iz popupa ("Promeni mesto") ili u configu:

    [plugins.weather]
    city = "Beograd"        # ili latitude / longitude
    units = "celsius"
    interval = 15           # minuta
    days = 5

Plugin za prognozu šalje ime mesta servisu Open-Meteo; ako to ne želiš, izbaci
`"weather"` iz rasporeda.

## Meni

Klik na dugme, Super taster ili `wavepanel-qt --toggle-menu`.

- kucaj odmah — pretraga ide kroz ime, opis, ključne reči i ime komande, bez
  obzira na kvačice i pismo ("podesavanja" nalazi "Podešavanja" i "Подешавања")
- strelice gore/dole biraju, Enter pokreće, Tab menja kategoriju, Esc briše
  pretragu pa zatvara meni
- "Često korišćeno" se puni samo, prema tome šta pokrećeš iz menija
- odjava, restart i gašenje traže drugi klik (`confirm = false` to isključuje)

Izgled u `[plugins.menu]`:

    layout = "classic"      # classic (kategorije levo) | grid (pločice) | list (samo spisak)
    align = "button"        # button | center (sredina ekrana)
    header = "bottom"       # top | bottom — korisnik i dugmad za gašenje
    theme = "latte"         # meni u drugoj temi od panela; "" = ista kao panel

### Super taster

Na labwc-u (0.7.3 ili noviji) panel pri prvom pokretanju sam upiše prečicu u
`~/.config/labwc/rc.xml`, uz kopiju `rc.xml.wavepanel.bak`. Ako prečicu posle
obrišeš, neće je vraćati. Ručno: `wavepanel-qt --setup-labwc`. Isključivanje:
`super_key = false` u `[panel]`.

Na X11 (Openbox i ostali) panel sam prati tastaturu: kratak pritisak na Super
otvara meni, a Super+D, Super+klik i ostale kombinacije ostaju menadžeru prozora.
Ništa se ne upisuje u `rc.xml`.

Super+D (prikaži radnu površinu) je prečica samog Openboxa. Ako ne radi, u
`~/.config/openbox/rc.xml` unutar `<keyboard>` fali:

    <keybind key="W-d">
      <action name="ToggleShowDesktop"/>
    </keybind>

pa `openbox --reconfigure`. Isto radi i dugme `"showdesktop"` na panelu.

## Taskbar

Radi na Waylandu (kompozitori sa `wlr-foreign-toplevel-management`: labwc, sway,
Hyprland, wayfire, river) i na X11 (menadžeri prozora sa EWMH: Openbox, xfwm4, i3…).

- levi klik: podigni prozor, a ako je već aktivan — minimizuj
- srednji klik: zatvori
- desni klik: meni (minimizuj, maksimizuj, zatvori)
- točkić dole minimizuje prozor, točkić gore ga podiže
- kad ponestane mesta, taskovi se ravnomerno sužavaju

Sve se menja u `[plugins.taskbar]`:

    show_titles = true
    fixed_width = true          # svi taskovi iste širine
    only_current_output = false # samo prozori sa monitora ovog panela
    sort = "open"               # open | app | title
    left_click = "toggle"       # toggle | activate | minimize | maximize | close | menu | none
    middle_click = "close"
    right_click = "menu"
    scroll = "minimize"         # minimize | cycle | none

Izgled u temi: `task_width`, `task_spacing`, `task_fg_active`, `task_indicator`,
`task_indicator_height` (0 = bez crte), `task_minimized_opacity`.

## Instalacija (Arch)

    cd packaging/arch
    makepkg -si

Ručno:

    sudo pacman -S --needed qt6-base qt6-declarative qt6-svg qt6-wayland layer-shell-qt wayland libxcb tomlplusplus cmake ninja qt6-tools
    cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr
    cmake --build build
    sudo cmake --install build

Samo jedna platforma: `-DWAVEPANEL_X11=OFF` ili `-DWAVEPANEL_WAYLAND=OFF`.

## Pokretanje

    wavepanel-qt                # panel
    wavepanel-qt --theme pill   # ako već radi: promeni mu temu
    wavepanel-qt --reload       # ponovo učitaj config i temu
    wavepanel-qt --quit
    wavepanel-qt --list-themes
    wavepanel-qt --settings     # podešavanja i editor tema
    wavepanel-qt --toggle-menu  # otvori/zatvori meni
    wavepanel-qt --windowed     # običan prozor, za probu tema i plugina
    wavepanel-qt -d             # detaljan ispis

Automatski start:

- labwc — u `~/.config/labwc/autostart`:  `wavepanel-qt >/dev/null 2>&1 &`
- Openbox — u `~/.config/openbox/autostart`:  `wavepanel-qt &`

### Napomena za X11

Bez kompozitora X11 ne ume providne prozore. Panel to prepozna: plutajuće teme
(pill, latte) tada dobiju punu pozadinu, a popupi ravne uglove. Za providnost i
zaobljene uglove pokreni `picom` pre panela.

## Config

`~/.config/wavepanel-qt/config.toml` nastaje pri prvom pokretanju, sa objašnjenjem
svake opcije. Izmene važe čim snimiš fajl. Greška u fajlu ne skida panel: ostaje
poslednji ispravan config, a u ispisu piše šta nije u redu.

    theme = "default"

    [panel]
    position = "bottom"     # bottom | top | left | right
    width = "full"          # full | auto

    [layout]
    start  = ["menu", "launcher", "separator", "taskbar"]
    center = []
    end    = ["tray", "weather", "volume", "network", "battery", "separator", "clock"]

`"ime#instanca"` pravi više kopija istog plugina, svaku sa svojim
`[plugins."ime#instanca"]`.

## Teme

Tema je folder sa `theme.toml` u `~/.config/wavepanel-qt/themes/<ime>/`.
Navodiš samo ono što menjaš; ostalo dolazi iz podrazumevanih vrednosti
(`data/theme-defaults.toml` u izvornom kodu ima spisak svih promenljivih).

    [meta]
    name = "Moja"
    dark = true

    [panel]                 # mere
    height = 38
    margin = 8              # > 0 = plutajući panel
    spacing = 2

    [vars]                  # boje i oblik
    bg = "rgba(17, 20, 28, 0.94)"
    accent = "#ff8800"
    item_radius = 15
    section_bg = "#1e1e2e"  # pozadina sekcije → "pilule"
    section_radius = 19

    [plugin.clock]          # izgled jednog plugina
    bg = "#d79921"
    fg = "$accent"          # $ime = vrednost druge promenljive
    bold = true

    [plugin."executor#ram"] # ili samo jedne instance
    bg = "#458588"

Boje se menjaju uživo dok snimaš `theme.toml`.

## Tvoj plugin

QML fajl u `~/.config/wavepanel-qt/plugins/`, ime fajla je ime plugina sa velikim
početnim slovom (`Hello.qml` → `"hello"` u layout-u):

    import QtQuick 2.15
    import WavePanel 1.0
    import WavePanel.Native 1.0

    PluginBase {
        id: root
        Process {                       // shell komanda, ponavlja se na 10 s
            id: proc
            command: "uname -r"
            interval: 10
        }
        PanelButton {
            panel: root.panel
            tooltip: "Verzija kernela"
            onClicked: app.run("foot")
            PanelText { text: root.opt("prefix", "") + proc.output.trim(); color: root.fg }
        }
    }

Na raspolaganju:

- `root.opt("kljuc", podrazumevano)` — vrednost iz `[plugins.hello]`
- `root.fg`, `root.bold`, `root.tv("kljuc", …)` — izgled iz teme
- `theme.<promenljiva>` — sve iz `[vars]`
- `app.run(komanda)`, `app.launch("firefox")`, `app.desktopEntry(id)`, `app.strftime(format)`
- `panel.togglePopup(komponenta, dugme)`, `panel.vertical`, `panel.thickness`, `panel.iconSize`
- `app.apps` — instalirani programi (`search(upit, kategorija)`, `categories()`, `launch(id)`)
- `app.windows` — otvoreni prozori (`activate`, `minimize`, `close`, `toggleMaximize`)
- komponente: `PanelButton`, `PanelText`, `Icon`, `PopupFrame`, `MenuList`, `Process`, `TaskModel`

## Struktura koda

    src/            C++: config, teme, prozori panela, spisak prozora, Process, .desktop, ikonice
    src/platform/   wayland_layer.cpp + wayland_windows.cpp, x11_dock.cpp + x11_windows.cpp
    protocols/      Wayland protokol za spisak prozora
    qml/            Panel.qml, Section.qml
    qml/WavePanel/  komponente za plugine
    qml/plugins/    ugrađeni plugini
    data/           podrazumevani config, teme i šema podešavanja plugina (plugins.json)
    i18n/           prevodi (wavepanel_sr.ts); tekst u kodu je na engleskom
    tools/          update-translations.py
    packaging/arch/ PKGBUILD

Novi QML fajl ili tema ulaze u program sami pri sledećem buildu (nema više ručnog
`resources.qrc`).

## Prevodi

Tekst u kodu je na engleskom (`qsTr("…")` u QML-u, `tr("…")` u C++-u), a prevodi su u
`i18n/wavepanel_<jezik>.ts` i pri buildu se ugrađuju u program (treba `lrelease` iz
`qt6-tools`).

- posle izmene ili dodavanja teksta: `python3 tools/update-translations.py` (lupdate) —
  novi tekstovi ulaze u `.ts` kao neprevedeni
- prevod se upisuje u Qt Linguistu (`linguist6 i18n/wavepanel_sr.ts`) ili ručno
- novi jezik: kopiraj `wavepanel_sr.ts` u `wavepanel_de.ts`, promeni `language="de"`,
  obriši prevode i pokreni skriptu; posle builda se sam pojavi u izboru jezika
