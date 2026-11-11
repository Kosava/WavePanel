// .desktop fajlovi: traženje, čitanje i pokretanje programa.
#pragma once

#include <QString>
#include <QVariantMap>

namespace wp {

struct DesktopEntry {
    QString id;         // npr. "firefox"
    QString path;
    QString name, comment, icon, exec, workDir, wmClass;
    bool terminal = false;
    bool valid = false;

    QVariantMap toMap() const;
};

// id: "firefox", "firefox.desktop", "org.mozilla.firefox" ili putanja do .desktop fajla
DesktopEntry findDesktopEntry(const QString &id);
bool launch(const DesktopEntry &entry);
// Ikonica za prozor po app_id (Wayland) ili WM_CLASS (X11): "ikonica|rezerva|…" za image://icon/
QString iconForAppId(const QString &appId);
// sh -c komanda, odvojena od panela
bool runCommand(const QString &command, const QString &workDir = {});

}  // namespace wp
