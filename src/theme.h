// Tema: folder sa theme.toml → promenljive dostupne QML-u kao `theme.<ime>`.
#pragma once

#include <QObject>
#include <QQmlPropertyMap>
#include <QVariantMap>

namespace wp {

struct ThemeInfo {
    QString name;       // ime foldera
    QString title;      // [meta] name
    QString dir;
    bool dark = true;
    bool user = false;
};

class Theme : public QObject
{
    Q_OBJECT
public:
    explicit Theme(QObject *parent = nullptr);

    // Učita temu po imenu; kod greške ostaje prethodna i vraća false.
    bool load(const QString &name, QString *error, bool quiet = false);

    QQmlPropertyMap *vars() { return &m_vars; }
    QVariantMap geometry() const { return m_geometry; }   // [panel]
    QString name() const { return m_name; }
    QString title() const { return m_title; }
    QString dir() const { return m_dir; }

    static QString findDir(const QString &name);
    static QList<ThemeInfo> list();

private:
    QQmlPropertyMap m_vars;
    QVariantMap m_geometry;
    QString m_name, m_title, m_dir;
};

}  // namespace wp
