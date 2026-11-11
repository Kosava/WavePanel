#include "app.h"

#include "desktopentry.h"
#include <QCoreApplication>
#include <QProcess>
#include "configedit.h"
#include "iconprovider.h"
#include "panelwindow.h"
#include "platform/platform.h"
#include "process.h"
#include "state.h"
#include "windows.h"
#include "apps.h"
#include "wmsetup.h"
#include "keyboard.h"
#include "services.h"
#include "tray.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJSValue>
#include <QLoggingCategory>
#include <QQmlContext>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QCursor>
#include <QHostInfo>
#include <QScreen>

#include <ctime>
#include <pwd.h>
#include <unistd.h>
#include <utility>

Q_LOGGING_CATEGORY(lcApp, "wavepanel")

namespace wp {

App::App(const Options &options, QObject *parent) : QObject(parent), m_options(options)
{
    if (m_options.configPath.isEmpty())
        m_options.configPath = paths::configFile();

    qmlRegisterType<Process>("WavePanel.Native", 1, 0, "Process");
    qmlRegisterType<TaskModel>("WavePanel.Native", 1, 0, "TaskModel");
    m_engine.addImportPath(QStringLiteral("qrc:/qml"));
    m_engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
    m_engine.rootContext()->setContextProperty(QStringLiteral("theme"), m_theme.vars());
    m_engine.rootContext()->setContextProperty(QStringLiteral("app"), this);

    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(150);     // editor često snimi u više koraka
    connect(&m_reloadTimer, &QTimer::timeout, this, &App::reload);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &App::scheduleReload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &App::scheduleReload);

    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this] { QTimer::singleShot(300, this, &App::rebuildPanels); });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this] { QTimer::singleShot(300, this, &App::rebuildPanels); });
}

App::~App()
{
    qDeleteAll(m_panels);
}

bool App::start()
{
    Config::ensureDefault(m_options.configPath);
    QString error;
    if (!Config::load(m_options.configPath, &m_config, &error)) {
        qCWarning(lcApp).noquote() << "Config" << m_options.configPath << "nije ispravan (" + error
                                   + ") — krećem sa podrazumevanim podešavanjima";
        m_config = Config();
        Config::load(QStringLiteral(":/data/config.toml"), &m_config, nullptr);
        m_config.path = m_options.configPath;
    }
    for (const QString &w : std::as_const(m_config.warnings))
        qCWarning(lcApp).noquote() << "Config:" << w;

    setupIconTheme(m_config.panel.value(QStringLiteral("icon_theme")).toString());
    applyTheme(m_options.themeOverride.isEmpty() ? m_config.theme : m_options.themeOverride);
    rebuildPanels();
    m_pluginSignature = pluginSignature();
    watchFiles();

    // Super taster → meni (labwc). Jednom upiše prečicu u rc.xml; isključuje se sa super_key = false.
    if (m_config.panel.value(QStringLiteral("super_key")).toBool() && runningUnderLabwc()
        && (m_config.start + m_config.center + m_config.end).contains(QStringLiteral("menu"))) {
        const QString message = setupLabwcSuperKey(false);
        if (!message.isEmpty())
            qCInfo(lcApp).noquote() << message;
    }
    updateSuperKey();
    return !m_panels.isEmpty();
}

void App::updateSuperKey()
{
    // X11 (Openbox i ostali): kratak pritisak na Super otvara meni. Panel sam prati taster,
    // pa ne treba ništa upisivati u podešavanja menadžera prozora.
    const bool wanted = platform::kind() == platform::Kind::X11
        && m_config.panel.value(QStringLiteral("super_key")).toBool()
        && (m_config.start + m_config.center + m_config.end).contains(QStringLiteral("menu"));
    if (!wanted) {
        delete m_superKey;
        m_superKey = nullptr;
        return;
    }
#ifdef WAVEPANEL_HAVE_X11
    if (!m_superKey) {
        m_superKey = platform::x11::watchSuperKey([this] { toggleMenu(); }, this);
        if (m_superKey)
            qCInfo(lcApp) << "Super taster otvara meni (X11)";
    }
#endif
}

bool App::applyTheme(const QString &name)
{
    QString error;
    if (m_theme.load(name, &error)) {
        emit themeNameChanged();
        return true;
    }
    qCWarning(lcApp).noquote() << "Tema:" << error;
    if (m_theme.name().isEmpty() && !m_theme.load(QStringLiteral("default"), &error))
        qCCritical(lcApp).noquote() << "Ni podrazumevana tema ne može da se učita:" << error;
    return false;
}

QVariantMap App::geometry() const
{
    // tema određuje visinu, margine i razmake; [panel] u configu može da ih pregazi
    QVariantMap geo = m_theme.geometry();
    for (const char *key : {"height", "margin", "margin_side", "spacing", "padding", "icon_size"}) {
        const QString k = QString::fromLatin1(key);
        if (m_config.panel.contains(k))
            geo[k] = m_config.panel.value(k);
    }
    return geo;
}

void App::rebuildPanels()
{
    // Stari paneli se sakriju odmah, a brišu tek kad se program vrati u glavnu petlju:
    // tako se ništa ne uništava usred obrade događaja koji je pokrenuo ponovno učitavanje.
    for (PanelWindow *panel : std::as_const(m_panels)) {
        panel->closePopup();
        panel->hideTooltip();
        panel->hide();
        panel->deleteLater();
    }
    m_panels.clear();
    // Keš QML komponenti se namerno ne prazni: pražnjenje dok stari objekti još čekaju
    // brisanje ume da sruši program. Izmenjen korisnički plugin se učitava preko adrese
    // koja sadrži vreme izmene fajla (vidi pluginUrl).

    const QStringList wanted = m_config.panel.value(QStringLiteral("monitors")).toStringList();
    QList<QScreen *> screens;
    for (QScreen *screen : QGuiApplication::screens())
        if (wanted.isEmpty() || wanted.contains(screen->name()))
            screens << screen;
    if (screens.isEmpty()) {
        if (!wanted.isEmpty())
            qCWarning(lcApp).noquote() << "Nijedan monitor iz panel.monitors nije priključen ("
                                       + wanted.join(QStringLiteral(", ")) + ") — koristim glavni";
        if (QGuiApplication::primaryScreen())
            screens << QGuiApplication::primaryScreen();
    }

    m_lastGeometry = geometry();
    for (QScreen *screen : std::as_const(screens)) {
        auto *panel = new PanelWindow(&m_engine, this, screen, m_config, m_lastGeometry);
        if (panel->load())
            m_panels << panel;
        else
            delete panel;
    }
}

void App::scheduleReload()
{
    m_reloadTimer.start();
}

void App::reload()
{
    m_reloadTimer.stop();
    m_themeVarsCache.clear();
    qCInfo(lcApp) << "Ponovo učitavam…";

    Config fresh;
    QString error;
    bool layoutChanged = false;
    if (Config::load(m_options.configPath, &fresh, &error)) {
        for (const QString &w : std::as_const(fresh.warnings))
            qCWarning(lcApp).noquote() << "Config:" << w;
        layoutChanged = !fresh.sameLayoutAs(m_config);
        m_config = fresh;
    } else {
        // Greška u fajlu ne sme da skine panel sa ekrana: ostaje poslednji ispravan config.
        qCWarning(lcApp).noquote() << "Config nije ispravan (" + error + ") — zadržavam prethodni";
    }

    applyTheme(m_options.themeOverride.isEmpty() ? m_config.theme : m_options.themeOverride);
    // Boje i fontovi se menjaju uživo; panel se pravi ponovo samo kad se menja raspored ili mere.
    const QString plugins = pluginSignature();
    const bool pluginsChanged = plugins != m_pluginSignature;
    m_pluginSignature = plugins;
    if (layoutChanged || pluginsChanged || geometry() != m_lastGeometry || m_panels.isEmpty())
        rebuildPanels();
    watchFiles();
    updateSuperKey();
}

// imena i vremena izmene korisničkih plugina: kad se promeni, panel se pravi iznova
QString App::pluginSignature() const
{
    QString out;
    const QDir dir(paths::userPluginsDir());
    for (const QFileInfo &info : dir.entryInfoList({QStringLiteral("*.qml")}, QDir::Files, QDir::Name))
        out += info.fileName() + QLatin1Char(':') + QString::number(info.lastModified().toMSecsSinceEpoch())
            + QLatin1Char(';');
    return out;
}

void App::watchFiles()
{
    // Editori često snime fajl preimenovanjem, pa posle svake promene ponovo prijavljujemo putanje.
    if (!m_watcher.files().isEmpty())
        m_watcher.removePaths(m_watcher.files());
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());

    QStringList pathsToWatch{m_options.configPath, QFileInfo(m_options.configPath).absolutePath()};
    const QString themeDir = m_theme.dir();
    if (!themeDir.isEmpty() && !themeDir.startsWith(QLatin1Char(':')))
        pathsToWatch << themeDir << themeDir + QStringLiteral("/theme.toml");
    if (QFileInfo(paths::userThemesDir()).isDir())
        pathsToWatch << paths::userThemesDir();
    const QDir plugins(paths::userPluginsDir());
    if (plugins.exists()) {
        pathsToWatch << plugins.absolutePath();
        for (const QString &file : plugins.entryList({QStringLiteral("*.qml")}, QDir::Files))
            pathsToWatch << plugins.filePath(file);
    }
    for (const QString &path : std::as_const(pathsToWatch))
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);
}

bool App::composited() const
{
    return platform::composited();
}

QObject *App::windows()
{
    if (!m_windows)     // veza ka spisku prozora se pravi tek kad neki plugin zatraži
        m_windows = new WindowModel(this);
    return m_windows;
}

QObject *App::apps()
{
    if (!m_apps)
        m_apps = new AppCatalog(this);
    return m_apps;
}

QObject *App::tray()
{
    if (!m_tray) {
        m_tray = new Tray(this);
        m_engine.addImageProvider(QStringLiteral("trayicon"), new TrayIconProvider(m_tray));
    }
    return m_tray;
}

QObject *App::volume()
{
    if (!m_volume)
        m_volume = new Volume(this);
    return m_volume;
}

QObject *App::network()
{
    if (!m_network)
        m_network = new Network(this);
    return m_network;
}

QObject *App::battery()
{
    if (!m_battery)
        m_battery = new Battery(this);
    return m_battery;
}

QObject *App::keyboard()
{
    if (!m_keyboard)
        m_keyboard = new Keyboard(this);
    return m_keyboard;
}

void App::toggleMenu()
{
    // X11 zna gde je kursor; na Waylandu to klijent ne može da sazna, pa ide glavni ekran.
    QScreen *screen = nullptr;
    if (platform::kind() == platform::Kind::X11)
        screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    QString name = screen ? screen->name() : QString();
    bool hasPanel = false;
    for (PanelWindow *panel : std::as_const(m_panels))
        hasPanel = hasPanel || panel->screenName() == name;
    if (!hasPanel && !m_panels.isEmpty())
        name = m_panels.first()->screenName();
    emit menuToggleRequested(name);
}

QVariantMap App::userInfo() const
{
    QString login = qEnvironmentVariable("USER"), name;
    if (const passwd *pw = getpwuid(getuid())) {
        login = QString::fromLocal8Bit(pw->pw_name);
        name = QString::fromUtf8(pw->pw_gecos).section(QLatin1Char(','), 0, 0);
    }
    QString face;
    for (const QString &candidate : QStringList{QDir::homePath() + QStringLiteral("/.face"),
                                     QDir::homePath() + QStringLiteral("/.face.icon"),
                                     QStringLiteral("/var/lib/AccountsService/icons/") + login}) {
        if (QFileInfo(candidate).isFile()) {
            face = candidate;
            break;
        }
    }
    return {{QStringLiteral("name"), name.isEmpty() ? login : name}, {QStringLiteral("login"), login},
            {QStringLiteral("host"), QHostInfo::localHostName()}, {QStringLiteral("face"), face}};
}

QVariantMap App::themeVars(const QString &name)
{
    if (name.isEmpty())
        return {};
    const auto hit = m_themeVarsCache.constFind(name);
    if (hit != m_themeVarsCache.constEnd())
        return *hit;
    Theme other;
    QString error;
    QVariantMap vars;
    if (other.load(name, &error, true)) {
        const QStringList keys = other.vars()->keys();
        for (const QString &key : keys)
            vars.insert(key, other.vars()->value(key));
    } else {
        qCWarning(lcApp).noquote() << "Tema menija:" << error;
    }
    m_themeVarsCache.insert(name, vars);
    return vars;
}

QString App::defaultCommand(const QString &action) const
{
    const bool wayland = QGuiApplication::platformName().startsWith(QLatin1String("wayland"));
    if (action == QLatin1String("lock"))
        return wayland ? QStringLiteral("swaylock -f")
                       : QStringLiteral("i3lock -c 000000 || xscreensaver-command -lock || xdg-screensaver lock");
    if (action == QLatin1String("logout")) {
        if (runningUnderLabwc())
            return QStringLiteral("labwc --exit");
        if (!wayland && !QStandardPaths::findExecutable(QStringLiteral("openbox")).isEmpty())
            return QStringLiteral("openbox --exit || loginctl terminate-session \"$XDG_SESSION_ID\"");
        return QStringLiteral("loginctl terminate-session \"$XDG_SESSION_ID\"");
    }
    if (action == QLatin1String("suspend"))
        return QStringLiteral("systemctl suspend");
    if (action == QLatin1String("reboot"))
        return QStringLiteral("systemctl reboot");
    if (action == QLatin1String("poweroff"))
        return QStringLiteral("systemctl poweroff");
    return {};
}

void App::quit()
{
    qCInfo(lcApp) << "Gasim se";
    QGuiApplication::quit();
}

void App::setTheme(const QString &name)
{
    m_options.themeOverride = name;
    reload();
}

// ─── za QML ─────────────────────────────────────────────────────────────────

QString App::strftime(const QString &format) const
{
    if (format.isEmpty())
        return {};
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    char buffer[256];
    const QByteArray fmt = format.toLocal8Bit();
    const size_t n = std::strftime(buffer, sizeof buffer, fmt.constData(), &local);
    return QString::fromLocal8Bit(buffer, qsizetype(n));
}

bool App::run(const QString &command) const
{
    return runCommand(command);
}

QVariantMap App::desktopEntry(const QString &id) const
{
    return findDesktopEntry(id).toMap();
}

bool App::launch(const QString &id) const
{
    return wp::launch(findDesktopEntry(id));
}

QString App::iconUrl(const QString &name, const QString &color) const
{
    if (name.isEmpty())
        return {};
    QString id = name;
    if (!color.isEmpty())
        id += QStringLiteral("?color=") + color;
    return QStringLiteral("image://icon/") + QString::fromUtf8(QUrl::toPercentEncoding(id));
}

QVariant App::stateGet(const QString &key, const QVariant &fallback) const
{
    return State::instance().get(key, fallback);
}

void App::stateSet(const QString &key, const QVariant &value)
{
    // objekat iz QML-a stiže umotan u QJSValue; bez raspakivanja bi se upisao kao null
    if (value.userType() == qMetaTypeId<QJSValue>()) {
        State::instance().set(key, value.value<QJSValue>().toVariant());
        return;
    }
    State::instance().set(key, value);
}

void App::openSettings(const QString &page) const
{
    QStringList args{QStringLiteral("--settings")};
    if (!page.isEmpty())
        args << page;
    if (m_options.configPath != paths::configFile())
        args << QStringLiteral("--config") << m_options.configPath;
    QProcess::startDetached(QCoreApplication::applicationFilePath(), args);
}

bool App::setPluginOption(const QString &instance, const QString &key, const QVariant &value)
{
    QString error;
    const QVariant plain = value.userType() == qMetaTypeId<QJSValue>() ? value.value<QJSValue>().toVariant() : value;
    if (!configedit::update(m_options.configPath, {QStringLiteral("plugins"), instance}, {{key, plain}}, {}, &error)) {
        qCWarning(lcApp).noquote() << error;
        return false;
    }
    return true;
}

static QString launcherInstance(const Config &config)
{
    for (const QString &instance : config.start + config.center + config.end)
        if (instance.section(QLatin1Char('#'), 0, 0) == QLatin1String("launcher"))
            return instance;
    return QStringLiteral("launcher");
}

static QVariantList launcherItems(const Config &config)
{
    const QVariantMap cfg = config.pluginConfig(launcherInstance(config));
    return cfg.value(QStringLiteral("items")).toList();
}

bool App::launcherHas(const QString &id) const
{
    for (const QVariant &item : launcherItems(m_config))
        if (item.typeId() == QMetaType::QString && item.toString().compare(id, Qt::CaseInsensitive) == 0)
            return true;
    return false;
}

void App::launcherAdd(const QString &id)
{
    if (id.isEmpty() || launcherHas(id))
        return;
    QVariantList items = launcherItems(m_config);
    items << id;
    setPluginOption(launcherInstance(m_config), QStringLiteral("items"), items);
}

void App::launcherRemove(int index)
{
    QVariantList items = launcherItems(m_config);
    if (index < 0 || index >= items.size())
        return;
    items.removeAt(index);
    setPluginOption(launcherInstance(m_config), QStringLiteral("items"), items);
}

void App::launcherRemoveId(const QString &id)
{
    const QVariantList items = launcherItems(m_config);
    for (int i = 0; i < items.size(); ++i)
        if (items[i].typeId() == QMetaType::QString && items[i].toString().compare(id, Qt::CaseInsensitive) == 0)
            return launcherRemove(i);
}

void App::launcherMove(int index, int delta)
{
    QVariantList items = launcherItems(m_config);
    const int target = index + delta;
    if (index < 0 || index >= items.size() || target < 0 || target >= items.size())
        return;
    items.move(index, target);
    setPluginOption(launcherInstance(m_config), QStringLiteral("items"), items);
}

QVariantList App::themeList() const
{
    QVariantList out;
    for (const ThemeInfo &t : Theme::list())
        out << QVariantMap{{QStringLiteral("name"), t.name}, {QStringLiteral("title"), t.title},
                           {QStringLiteral("dark"), t.dark}};
    return out;
}

void App::chooseTheme(const QString &name)
{
    QString error;
    m_options.themeOverride.clear();
    if (!configedit::update(m_options.configPath, {}, {{QStringLiteral("theme"), name}}, {}, &error))
        qCWarning(lcApp).noquote() << error;
}

QString App::env(const QString &name) const
{
    return qEnvironmentVariable(name.toLocal8Bit().constData());
}

QString App::latin(const QString &text) const
{
    static const QHash<QChar, QString> map = {
        {u'а', "a"}, {u'б', "b"}, {u'в', "v"}, {u'г', "g"}, {u'д', "d"}, {u'ђ', "đ"}, {u'е', "e"}, {u'ж', "ž"},
        {u'з', "z"}, {u'и', "i"}, {u'ј', "j"}, {u'к', "k"}, {u'л', "l"}, {u'љ', "lj"}, {u'м', "m"}, {u'н', "n"},
        {u'њ', "nj"}, {u'о', "o"}, {u'п', "p"}, {u'р', "r"}, {u'с', "s"}, {u'т', "t"}, {u'ћ', "ć"}, {u'у', "u"},
        {u'ф', "f"}, {u'х', "h"}, {u'ц', "c"}, {u'ч', "č"}, {u'џ', "dž"}, {u'ш', "š"},
    };
    QString out;
    for (const QChar ch : text) {
        const auto it = map.constFind(ch.toLower());
        if (it == map.constEnd()) {
            out += ch;
        } else if (ch.isUpper()) {
            out += it->at(0).toUpper() + it->mid(1);    // Љ → Lj
        } else {
            out += *it;
        }
    }
    return out;
}

QUrl App::pluginUrl(const QString &name) const
{
    static const QRegularExpression re(QStringLiteral("^[a-z][a-z0-9_]*$"));
    if (!re.match(name).hasMatch())
        return {};
    const QString file = name.at(0).toUpper() + name.mid(1) + QStringLiteral(".qml");
    // korisnički plugin (~/.config/wavepanel-qt/plugins/Ime.qml) ima prednost nad ugrađenim
    for (const QString &candidate : QStringList{file, name + QStringLiteral(".qml")}) {
        const QString user = paths::userPluginsDir() + QLatin1Char('/') + candidate;
        if (QFileInfo::exists(user)) {
            // ?v=<vreme izmene>: izmenjen fajl je za QML nova adresa, pa se učita iznova
            QUrl url = QUrl::fromLocalFile(user);
            url.setQuery(QStringLiteral("v=") + QString::number(QFileInfo(user).lastModified().toMSecsSinceEpoch()));
            return url;
        }
    }
    if (QFileInfo::exists(QStringLiteral(":/qml/plugins/") + file))
        return QUrl(QStringLiteral("qrc:/qml/plugins/") + file);
    return {};
}

}  // namespace wp
