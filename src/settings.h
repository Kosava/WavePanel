// Podešavanja i editor tema (wavepanel-qt --settings). Zaseban proces: čita i menja
// config.toml i teme, a pokrenuti panel izmene pokupi sam čim se fajl snimi.
#pragma once

#include <QDBusAbstractAdaptor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QStringList>

namespace wp {

class SettingsBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap config READ config NOTIFY configChanged)    // sadržaj config.toml
    Q_PROPERTY(QString configPath READ configPath CONSTANT)
    Q_PROPERTY(int themesRevision READ themesRevision NOTIFY themesChanged)
    Q_PROPERTY(QString startPage READ startPage NOTIFY pageRequested)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)  // trenutni jezik prozora

public:
    explicit SettingsBackend(const QString &configPath, const QString &page, QObject *parent = nullptr);

    QVariantMap config() const { return m_config; }
    QString configPath() const { return m_path; }
    int themesRevision() const { return m_themesRevision; }
    QString startPage() const { return m_page; }
    QString version() const { return QStringLiteral(WAVEPANEL_VERSION); }
    void requestPage(const QString &page);

    // ─── config ───  section: [] = vrh fajla, ["panel"], ["plugins", "menu"]…
    Q_INVOKABLE bool setOption(const QVariant &section, const QString &key, const QVariant &value);
    Q_INVOKABLE bool removeOption(const QVariant &section, const QString &key);
    Q_INVOKABLE QVariant option(const QVariant &section, const QString &key, const QVariant &fallback = {}) const;

    // ─── plugini ───
    Q_INVOKABLE QVariantList availablePlugins() const;     // [{name, title, description, multi}]
    Q_INVOKABLE QVariantList pluginOptions(const QString &name) const;     // šema podešavanja

    // ─── teme ───
    Q_INVOKABLE QVariantList themes() const;               // [{name, title, description, dark, user, bg, fg, accent}]
    Q_INVOKABLE QVariantMap themeData(const QString &name) const;      // {meta, panel, vars, plugin} sa podrazumevanim
    Q_INVOKABLE QVariantMap themeOverrides(const QString &name) const; // samo ono što tema sama navodi
    Q_INVOKABLE bool setThemeValue(const QString &name, const QVariant &section, const QString &key,
                                   const QVariant &value);
    Q_INVOKABLE bool resetThemeValue(const QString &name, const QVariant &section, const QString &key);
    Q_INVOKABLE QString copyTheme(const QString &source, const QString &title);   // vraća ime nove teme ili ""
    Q_INVOKABLE bool deleteTheme(const QString &name);
    Q_INVOKABLE QString themePath(const QString &name) const;
    Q_INVOKABLE QString resolveColor(const QString &themeName, const QString &value) const;   // "$accent" → boja

    Q_INVOKABLE void openPath(const QString &path) const;
    Q_INVOKABLE bool panelRunning() const;
    Q_INVOKABLE QVariantList languages() const;            // [{code, name}]
    QString language() const;

signals:
    void configChanged();
    void themesChanged();
    void pageRequested();
    void failed(const QString &message);
    void languageChanged();

private:
    void load();
    static QStringList toSection(const QVariant &section);
    static QVariant plain(const QVariant &value);

    QString m_path, m_page;
    QVariantMap m_config;
    QFileSystemWatcher m_watcher;
    QTimer m_reload;
    int m_themesRevision = 0;
};

// Drugi poziv "wavepanel-qt --settings" samo podigne već otvoren prozor.
class SettingsAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.wavepanel.Settings")
public:
    explicit SettingsAdaptor(SettingsBackend *backend) : QDBusAbstractAdaptor(backend), m_backend(backend) {}
public slots:
    void Show(const QString &page) { m_backend->requestPage(page); }
private:
    SettingsBackend *m_backend;
};

int runSettings(int argc, char *argv[], const QString &configPath, const QString &page);

}  // namespace wp
