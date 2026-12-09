// Config — ~/.config/wavepanel-qt/config.toml (isti format kao Python verzija).
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace wp {

namespace paths {
QString configDir();
QString configFile();
QString userThemesDir();
QString userPluginsDir();
QStringList themeDirs();      // redom: korisničke, sistemske, ugrađene (qrc)
}

// TOML tekst → QVariantMap. Kod greške vraća prazno i popunjava *error.
QVariantMap parseToml(const QByteArray &text, QString *error);
QVariantMap parseTomlFile(const QString &path, QString *error);
// rekurzivno spajanje: vrednosti iz `over` gaze `base`
QVariantMap deepMerge(QVariantMap base, const QVariantMap &over);

struct Config {
    QString path;
    QString theme = QStringLiteral("default");
    QString language = QStringLiteral("en");    // en | sr | auto
    QVariantMap panel;            // position, layer, monitors, width, exclusive + geometrija
    QStringList start, center, end;
    QVariantMap plugins;          // "ime" ili "ime#instanca" → tabela
    QStringList warnings;         // šta je validacija ispravila

    // podešavanja instance: [plugins.ime] pa preko toga [plugins."ime#instanca"]
    QVariantMap pluginConfig(const QString &instance) const;

    // Učitava i proverava. false = fajl ne može da se pročita/parsira (out se ne dira).
    static bool load(const QString &path, Config *out, QString *error);
    // Napravi podrazumevani config ako ga nema.
    static void ensureDefault(const QString &path);

    bool sameLayoutAs(const Config &o) const;
};

}  // namespace wp
