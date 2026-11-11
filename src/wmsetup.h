// Super (Windows) taster otvara meni: prečica u rc.xml labwc-a.
#pragma once

#include <QString>

namespace wp {

struct KeybindResult {
    QString text;       // novi sadržaj rc.xml; prazno = ništa ne treba menjati
    QString message;    // šta je urađeno ili zašto nije
    bool error = false;
};

// Čista funkcija (lako se testira): doda prečicu u tekst rc.xml-a.
KeybindResult addLabwcKeybind(const QString &rcXml, const QString &command);

// Upiše prečicu u ~/.config/labwc/rc.xml (uz rezervnu kopiju) i kaže labwc-u da ga ponovo učita.
// force = false: samo prvi put (posle toga se poštuje ako korisnik prečicu obriše).
QString setupLabwcSuperKey(bool force);
bool runningUnderLabwc();

}  // namespace wp
