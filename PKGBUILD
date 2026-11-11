# Maintainer: Alen
#
# Lokalna instalacija iz ovog foldera:
#     makepkg -si
# Ažuriranje: raspakuj novu verziju preko stare i ponovo makepkg -si.
# Verzija se čita sama iz CMakeLists.txt.

pkgname=wavepanel-qt
pkgver=0.14.0
pkgrel=1
pkgdesc="Modularni, temabilni panel za labwc, Openbox i druge (Wayland i X11) — C++/Qt6/QML"
arch=('x86_64' 'aarch64')
license=('GPL-3.0-or-later')
depends=(
    'qt6-base'
    'qt6-declarative'
    'qt6-svg'               # SVG ikonice
    'qt6-wayland'
    'layer-shell-qt'        # Wayland: wlr-layer-shell
    'wayland'               # Wayland: spisak prozora za taskbar
    'libxcb'                # X11: dock prozor i strut
    'tomlplusplus'
)
makedepends=('cmake' 'ninja')
optdepends=(
    'libpulse: plugin za zvuk (pactl; radi i sa pipewire-pulse)'
    'wireplumber: plugin za zvuk preko wpctl, ako nema pactl'
    'networkmanager: ime mreže, jačina signala i Wi-Fi prekidač'
    'network-manager-applet: dugme "Uredi veze…"'
    'pavucontrol: dugme "Podešavanja zvuka…"'
    'xorg-setxkbmap: postavljanje rasporeda tastature iz plugina keyboard (X11)'
    'libnotify: obaveštenje kad je baterija skoro prazna'
    'swaylock: zaključavanje ekrana iz menija (Wayland)'
    'i3lock: zaključavanje ekrana iz menija (X11)'
    'xdg-utils: dugme "Otvori folder" u editoru tema'
    'picom: providnost i zaobljeni uglovi na X11 (Openbox)'
    'inter-font: font za većinu tema'
    'ttf-jetbrains-mono: font za temu Blocks'
    'papirus-icon-theme: lepe ikonice'
)
source=()
sha256sums=()

pkgver() {
    grep -Po 'project\(wavepanel-qt VERSION \K[0-9.]+' "$startdir/CMakeLists.txt"
}

build() {
    # gradi se u $srcdir, da build/ ne zaprlja tvoj folder
    cmake -S "$startdir" -B "$srcdir/build" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr
    cmake --build "$srcdir/build"
}

package() {
    DESTDIR="$pkgdir" cmake --install "$srcdir/build"
}
