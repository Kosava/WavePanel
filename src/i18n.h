// Jezik programa. Izvorni tekst u kodu je na engleskom (podrazumevani jezik); ostali jezici
// su prevodi u i18n/wavepanel_<kod>.ts, koji se pri buildu pretvaraju u .qm i ugrađuju.
//
// U configu:  language = "en" | "sr" | "auto"   (auto = jezik sistema, ako postoji prevod)
#pragma once

#include <QCoreApplication>
#include <QLocale>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace wp {

// Prevod u funkcijama van klasa: Tr::tr("Text"). U klasama sa Q_OBJECT dovoljno je tr("Text").
class Tr
{
    Q_DECLARE_TR_FUNCTIONS(wavepanel)
};

}  // namespace wp

namespace wp::i18n {

// Kodovi jezika koji postoje: "en" i svi ugrađeni prevodi.
QStringList codes();
// [{code, name}] — za izbor u podešavanjima; ime je na tom jeziku ("English", "Srpski").
QVariantList available();
// Vrednost iz configa → kod jezika koji postoji ("auto" i nepoznato → engleski).
QString resolve(const QString &setting);
// Jezik zapisan u config.toml (pre nego što se config potpuno učita); "" ako ga nema.
QString configured(const QString &configPath);
// Uključi jezik na postojećem QCoreApplication (stari prevod se skida). Vraća kod.
QString apply(const QString &setting);
// Trenutni kod jezika ("en", "sr").
QString current();
// Locale za imena dana i meseci na jeziku programa.
QLocale locale();
// Sufiksi za lokalizovane ključeve .desktop fajla (Name[sr@latin]…), od najboljeg.
QStringList desktopSuffixes();
// Tekst iz .desktop fajla na jeziku programa (srpski: ćirilica → latinica).
QString desktopText(const QString &text);
// ćirilica → latinica
QString toLatin(const QString &text);

}  // namespace wp::i18n
