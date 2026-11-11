// Izmena TOML fajla uz očuvanje komentara i rasporeda (config.toml, theme.toml).
// Menja se samo red sa traženim ključem; sve ostalo ostaje kako je korisnik napisao.
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace wp::configedit {

// Vrednost kao TOML tekst (tekst, broj, true/false, lista, tabela u jednom redu).
QString toToml(const QVariant &value, const QString &indent = {});

// section: {} = vrh fajla, {"panel"}, {"plugins", "executor#ram"}…
QString setOptions(QString text, const QStringList &section, const QVariantMap &updates);
QString removeOptions(QString text, const QStringList &section, const QStringList &keys);

// Primeni na fajl: rezultat mora da bude ispravan TOML i da sadrži upisane vrednosti,
// inače se fajl ne dira. Upis je atomski; ako je fajl symlink, piše se u pravi fajl.
bool update(const QString &path, const QStringList &section, const QVariantMap &updates,
            const QStringList &removeKeys, QString *error);

}  // namespace wp::configedit
