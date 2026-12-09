// App — drži config, temu i panele; QML ga vidi kao `app`.
#pragma once

#include "config.h"
#include "theme.h"

#include <QDBusAbstractAdaptor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QUrl>
#include <QHash>

namespace wp {

class PanelWindow;
class WindowModel;
class AppCatalog;
class Tray;
class Volume;
class Network;
class Battery;
class Keyboard;

inline constexpr const char *kDBusService = "org.wavepanel.WavePanelQt";
inline constexpr const char *kDBusPath = "/org/wavepanel/WavePanelQt";
inline constexpr const char *kDBusInterface = "org.wavepanel.Panel";

struct Options {
    QString configPath;
    QString themeOverride;
};

class App : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool composited READ composited CONSTANT)   // false = X11 bez kompozitora
    Q_PROPERTY(QObject *windows READ windows CONSTANT)     // otvoreni prozori (taskbar)
    Q_PROPERTY(QObject *apps READ apps CONSTANT)           // instalirani programi (meni)
    Q_PROPERTY(QObject *tray READ tray CONSTANT)           // sistemska traka (StatusNotifierItem)
    Q_PROPERTY(QObject *volume READ volume CONSTANT)
    Q_PROPERTY(QObject *network READ network CONSTANT)
    Q_PROPERTY(QObject *battery READ battery CONSTANT)
    Q_PROPERTY(QObject *keyboard READ keyboard CONSTANT)
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)   // en | sr — jezik programa
    Q_PROPERTY(int firstDayOfWeek READ firstDayOfWeek CONSTANT)       // 1 = ponedeljak … 7 = nedelja (sistem)

public:
    explicit App(const Options &options, QObject *parent = nullptr);
    ~App() override;

    bool start();
    QString version() const { return QStringLiteral(WAVEPANEL_VERSION); }
    bool composited() const;
    QObject *windows();
    QObject *apps();
    QString themeName() const { return m_theme.name(); }
    QObject *tray();
    QObject *volume();
    QObject *network();
    QObject *battery();
    QObject *keyboard();
    QString language() const;
    int firstDayOfWeek() const;

    // ─── za QML ───
    Q_INVOKABLE QString strftime(const QString &format) const;     // isti format kao u Python verziji
    Q_INVOKABLE bool run(const QString &command) const;            // sh -c, odvojeno od panela
    Q_INVOKABLE QVariantMap desktopEntry(const QString &id) const; // {} ako nije instaliran
    Q_INVOKABLE bool launch(const QString &id) const;
    Q_INVOKABLE QUrl pluginUrl(const QString &name) const;
    // image://icon/…; sa bojom se simbolička ikonica oboji (statusne ikonice u boji teme)
    Q_INVOKABLE QString iconUrl(const QString &name, const QString &color = {}) const;
    // trajno stanje plugina (state.json): npr. izabrano mesto za prognozu
    Q_INVOKABLE QVariant stateGet(const QString &key, const QVariant &fallback = {}) const;
    Q_INVOKABLE void stateSet(const QString &key, const QVariant &value);
    Q_INVOKABLE QString env(const QString &name) const;
    // Podešavanja u zasebnom prozoru; strana: panel | layout | plugins | themes
    Q_INVOKABLE void openSettings(const QString &page = {}) const;
    // Upiši opciju plugina u config.toml (panel se posle sam osveži).
    Q_INVOKABLE bool setPluginOption(const QString &instance, const QString &key, const QVariant &value);
    // Quick launch: dodaj/ukloni/pomeri program (menja items prvog launcher plugina).
    Q_INVOKABLE bool launcherHas(const QString &id) const;
    Q_INVOKABLE void launcherAdd(const QString &id);
    Q_INVOKABLE void launcherRemove(int index);
    Q_INVOKABLE void launcherRemoveId(const QString &id);
    Q_INVOKABLE void launcherMove(int index, int delta);
    Q_INVOKABLE QVariantList themeList() const;         // [{name, title, dark}] za brzi izbor teme
    Q_INVOKABLE void chooseTheme(const QString &name);  // upiše temu u config
    Q_PROPERTY(QString themeName READ themeName NOTIFY themeNameChanged)
    Q_INVOKABLE QString latin(const QString &text) const;         // ćirilica → latinica
    Q_INVOKABLE QVariantMap userInfo() const;                      // {name, login, host, face}
    // Promenljive neke druge teme (meni može da ima svoju temu); {} ako tema ne postoji.
    Q_INVOKABLE QVariantMap themeVars(const QString &name);
    // podrazumevane komande za zaključavanje i odjavu, prema okruženju
    Q_INVOKABLE QString defaultCommand(const QString &action) const;

public slots:
    void reload();
    void quit();
    void setTheme(const QString &name);
    void toggleMenu();

signals:
    void themeNameChanged();
    void languageChanged();
    // Meni plugin na ekranu `screen` treba da otvori/zatvori meni (Super taster, --toggle-menu).
    void menuToggleRequested(const QString &screen);

private:
    void scheduleReload();
    void watchFiles();
    QString pluginSignature() const;
    void rebuildPanels();
    void updateSuperKey();
    bool applyTheme(const QString &name);
    bool applyLanguage();       // true = jezik se promenio
    QVariantMap geometry() const;

    Options m_options;
    Config m_config;
    Theme m_theme;
    QQmlEngine m_engine;
    QList<PanelWindow *> m_panels;
    QFileSystemWatcher m_watcher;
    QTimer m_reloadTimer;
    QVariantMap m_lastGeometry;
    QString m_pluginSignature;
    WindowModel *m_windows = nullptr;
    QObject *m_superKey = nullptr;      // X11: praćenje Super tastera
    AppCatalog *m_apps = nullptr;
    Tray *m_tray = nullptr;
    Volume *m_volume = nullptr;
    Network *m_network = nullptr;
    Battery *m_battery = nullptr;
    Keyboard *m_keyboard = nullptr;
    QHash<QString, QVariantMap> m_themeVarsCache;
};

// D-Bus: wavepanel-qt --reload / --quit / --theme iz drugog procesa
class Adaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.wavepanel.Panel")
public:
    explicit Adaptor(App *app) : QDBusAbstractAdaptor(app), m_app(app) {}
public slots:
    void Reload() { m_app->reload(); }
    void Quit() { m_app->quit(); }
    void SetTheme(const QString &name) { m_app->setTheme(name); }
    void ToggleMenu() { m_app->toggleMenu(); }
    QString Version() { return m_app->version(); }
private:
    App *m_app;
};

}  // namespace wp
