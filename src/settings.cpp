#include "settings.h"

#include "app.h"
#include "config.h"
#include "configedit.h"
#include "i18n.h"
#include "iconprovider.h"
#include "theme.h"

#include <QColor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QRegularExpression>
#include <QTextStream>
#include <QUrl>

namespace wp {

static const char *kSettingsService = "org.wavepanel.WavePanelQt.Settings";
static const char *kSettingsPath = "/org/wavepanel/WavePanelQt/Settings";

SettingsBackend::SettingsBackend(const QString &configPath, const QString &page, QObject *parent)
    : QObject(parent), m_path(configPath.isEmpty() ? paths::configFile() : configPath), m_page(page)
{
    Config::ensureDefault(m_path);
    m_reload.setSingleShot(true);
    m_reload.setInterval(150);
    connect(&m_reload, &QTimer::timeout, this, &SettingsBackend::load);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_reload, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        m_reload.start();
        ++m_themesRevision;
        emit themesChanged();
    });
    QDir().mkpath(paths::userThemesDir());
    load();
}

void SettingsBackend::load()
{
    QString error;
    const QVariantMap data = parseTomlFile(m_path, &error);
    if (!error.isEmpty())
        emit failed(tr("config.toml is not valid (%1)").arg(error));
    else if (data != m_config) {
        m_config = data;
        emit configChanged();
    }
    // editori snimaju preimenovanjem, pa putanje prijavljujemo ponovo
    for (const QString &p : QStringList{m_path, QFileInfo(m_path).absolutePath(), paths::userThemesDir()})
        if (QFileInfo::exists(p) && !m_watcher.files().contains(p) && !m_watcher.directories().contains(p))
            m_watcher.addPath(p);
}

void SettingsBackend::requestPage(const QString &page)
{
    m_page = page;
    emit pageRequested();
}

QVariant SettingsBackend::plain(const QVariant &value)
{
    return value.userType() == qMetaTypeId<QJSValue>() ? value.value<QJSValue>().toVariant() : value;
}

QStringList SettingsBackend::toSection(const QVariant &section)
{
    const QVariant v = plain(section);
    if (v.typeId() == QMetaType::QString)
        return v.toString().isEmpty() ? QStringList() : QStringList{v.toString()};
    return v.toStringList();
}

bool SettingsBackend::setOption(const QVariant &section, const QString &key, const QVariant &value)
{
    QString error;
    if (!configedit::update(m_path, toSection(section), {{key, plain(value)}}, {}, &error)) {
        emit failed(error);
        return false;
    }
    load();
    return true;
}

bool SettingsBackend::removeOption(const QVariant &section, const QString &key)
{
    QString error;
    if (!configedit::update(m_path, toSection(section), {}, {key}, &error)) {
        emit failed(error);
        return false;
    }
    load();
    return true;
}

QVariant SettingsBackend::option(const QVariant &section, const QString &key, const QVariant &fallback) const
{
    QVariantMap map = m_config;
    for (const QString &part : toSection(section))
        map = map.value(part).toMap();
    return map.contains(key) ? map.value(key) : fallback;
}

// ─── plugini ────────────────────────────────────────────────────────────────

static QJsonObject schema()
{
    static QJsonObject object;
    if (object.isEmpty()) {
        QFile file(QStringLiteral(":/data/plugins.json"));
        if (file.open(QIODevice::ReadOnly))
            object = QJsonDocument::fromJson(file.readAll()).object();
    }
    return object;
}

// Tekstovi iz plugins.json su na engleskom; prevodi su u kontekstu "plugins"
// (tools/update-translations.py ih izvlači za lupdate).
static QString schemaText(const QJsonValue &value)
{
    const QByteArray text = value.toString().toUtf8();
    return text.isEmpty() ? QString() : QCoreApplication::translate("plugins", text.constData());
}

QVariantList SettingsBackend::availablePlugins() const
{
    QVariantList out;
    const QJsonObject all = schema();
    const QJsonArray order = all.value(QStringLiteral("_order")).toArray();
    QStringList known;
    for (const QJsonValue &name : order) {
        const QJsonObject p = all.value(name.toString()).toObject();
        known << name.toString();
        out << QVariantMap{{QStringLiteral("name"), name.toString()},
                           {QStringLiteral("title"), schemaText(p.value(QStringLiteral("title")))},
                           {QStringLiteral("description"), schemaText(p.value(QStringLiteral("description")))},
                           {QStringLiteral("multi"), p.value(QStringLiteral("multi")).toBool()}};
    }
    // tvoji plugini iz ~/.config/wavepanel-qt/plugins
    const QStringList files = QDir(paths::userPluginsDir()).entryList({QStringLiteral("*.qml")}, QDir::Files, QDir::Name);
    for (const QString &file : files) {
        const QString name = file.chopped(4).toLower();
        if (!known.contains(name))
            out << QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("title"), file.chopped(4)},
                               {QStringLiteral("description"), tr("Your plugin")},
                               {QStringLiteral("multi"), true}};
    }
    return out;
}

QVariantList SettingsBackend::pluginOptions(const QString &name) const
{
    QVariantList out;
    const QJsonArray options = schema().value(name).toObject().value(QStringLiteral("options")).toArray();
    for (const QJsonValue &option : options) {
        QVariantMap map = option.toObject().toVariantMap();
        for (const QString &key : QStringList{QStringLiteral("label"), QStringLiteral("hint")})
            if (map.contains(key))
                map[key] = schemaText(option.toObject().value(key));
        out << map;
    }
    return out;
}

// ─── teme ───────────────────────────────────────────────────────────────────

static QVariantMap defaults()
{
    return parseTomlFile(QStringLiteral(":/data/theme-defaults.toml"), nullptr);
}

static QString resolveIn(const QVariantMap &vars, QString value)
{
    for (int i = 0; i < 8 && value.startsWith(QLatin1Char('$')); ++i)
        value = vars.value(value.mid(1)).toString();
    static const QRegularExpression rgba(QStringLiteral(
        R"(^\s*rgba?\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*(?:,\s*([0-9.]+)\s*)?\)\s*$)"));
    const auto m = rgba.match(value);
    if (m.hasMatch()) {
        QColor c(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
        if (!m.captured(4).isEmpty())
            c.setAlphaF(qBound(0.0, m.captured(4).toDouble(), 1.0));
        return c.name(QColor::HexArgb);
    }
    return value;
}

QVariantMap SettingsBackend::themeOverrides(const QString &name) const
{
    const QString dir = Theme::findDir(name);
    return dir.isEmpty() ? QVariantMap() : parseTomlFile(dir + QStringLiteral("/theme.toml"), nullptr);
}

QVariantMap SettingsBackend::themeData(const QString &name) const
{
    return deepMerge(defaults(), themeOverrides(name));
}

QString SettingsBackend::resolveColor(const QString &themeName, const QString &value) const
{
    return resolveIn(themeData(themeName).value(QStringLiteral("vars")).toMap(), value);
}

QVariantList SettingsBackend::themes() const
{
    QVariantList out;
    for (const ThemeInfo &t : Theme::list()) {
        const QVariantMap data = deepMerge(defaults(), parseTomlFile(t.dir + QStringLiteral("/theme.toml"), nullptr));
        const QVariantMap vars = data.value(QStringLiteral("vars")).toMap();
        auto color = [&vars](const char *key) { return resolveIn(vars, vars.value(QString::fromLatin1(key)).toString()); };
        // plutajuće teme imaju providan panel: za pregled uzmi boju sekcije
        QString bg = color("bg");
        if (QColor(bg).alpha() < 40)
            bg = color("section_bg");
        out << QVariantMap{{QStringLiteral("name"), t.name}, {QStringLiteral("title"), t.title},
                           {QStringLiteral("description"), data.value(QStringLiteral("meta")).toMap().value(QStringLiteral("description"))},
                           {QStringLiteral("dark"), t.dark}, {QStringLiteral("user"), t.user},
                           {QStringLiteral("bg"), bg}, {QStringLiteral("fg"), color("fg")},
                           {QStringLiteral("dim"), color("fg_dim")}, {QStringLiteral("accent"), color("accent")}};
    }
    return out;
}

QString SettingsBackend::themePath(const QString &name) const
{
    return Theme::findDir(name);
}

bool SettingsBackend::setThemeValue(const QString &name, const QVariant &section, const QString &key,
                                    const QVariant &value)
{
    const QString dir = Theme::findDir(name);
    if (dir.isEmpty() || !dir.startsWith(paths::userThemesDir())) {
        emit failed(tr("A built-in theme cannot be changed — make a copy."));
        return false;
    }
    QString error;
    if (!configedit::update(dir + QStringLiteral("/theme.toml"), toSection(section), {{key, plain(value)}}, {}, &error)) {
        emit failed(error);
        return false;
    }
    ++m_themesRevision;
    emit themesChanged();
    return true;
}

bool SettingsBackend::resetThemeValue(const QString &name, const QVariant &section, const QString &key)
{
    const QString dir = Theme::findDir(name);
    if (dir.isEmpty() || !dir.startsWith(paths::userThemesDir()))
        return false;
    QString error;
    if (!configedit::update(dir + QStringLiteral("/theme.toml"), toSection(section), {}, {key}, &error)) {
        emit failed(error);
        return false;
    }
    ++m_themesRevision;
    emit themesChanged();
    return true;
}

QString SettingsBackend::copyTheme(const QString &source, const QString &title)
{
    const QString from = Theme::findDir(source);
    if (from.isEmpty())
        return {};
    // ime foldera: mala slova, bez razmaka i kvačica
    QString slug = title.trimmed().toLower().normalized(QString::NormalizationForm_D);
    slug.remove(QRegularExpression(QStringLiteral("[^a-z0-9 _-]")));
    slug.replace(QRegularExpression(QStringLiteral("[ _]+")), QStringLiteral("-"));
    if (slug.isEmpty())
        slug = source + QStringLiteral("-kopija");
    QString name = slug;
    for (int i = 2; !Theme::findDir(name).isEmpty(); ++i)
        name = slug + QLatin1Char('-') + QString::number(i);

    const QString dir = paths::userThemesDir() + QLatin1Char('/') + name;
    QFile in(from + QStringLiteral("/theme.toml"));
    if (!QDir().mkpath(dir) || !in.open(QIODevice::ReadOnly)) {
        emit failed(tr("Cannot create %1").arg(dir));
        return {};
    }
    QFile outFile(dir + QStringLiteral("/theme.toml"));
    if (!outFile.open(QIODevice::WriteOnly)) {
        emit failed(tr("Cannot write %1").arg(outFile.fileName()));
        return {};
    }
    outFile.write(in.readAll());
    outFile.close();
    QString error;
    configedit::update(outFile.fileName(), {QStringLiteral("meta")},
                       {{QStringLiteral("name"), title.trimmed().isEmpty() ? name : title.trimmed()},
                        {QStringLiteral("author"), qEnvironmentVariable("USER")}}, {}, &error);
    ++m_themesRevision;
    emit themesChanged();
    return name;
}

bool SettingsBackend::deleteTheme(const QString &name)
{
    const QString dir = Theme::findDir(name);
    const QString base = paths::userThemesDir() + QLatin1Char('/');
    // briše se samo pravi folder teme unutar tvog foldera sa temama, nikad veza ka nečem drugom
    if (dir.isEmpty() || !dir.startsWith(base) || QFileInfo(dir).isSymLink()
        || QFileInfo(dir).canonicalFilePath() != QFileInfo(base + name).absoluteFilePath()) {
        emit failed(tr("This theme cannot be deleted."));
        return false;
    }
    const bool ok = QDir(dir).removeRecursively();
    ++m_themesRevision;
    emit themesChanged();
    return ok;
}

void SettingsBackend::openPath(const QString &path) const
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

QVariantList SettingsBackend::languages() const
{
    return i18n::available();
}

QString SettingsBackend::language() const
{
    return i18n::current();
}

bool SettingsBackend::panelRunning() const
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    return bus.isConnected() && bus.interface()->isServiceRegistered(QString::fromLatin1(kDBusService));
}

int runSettings(int argc, char *argv[], const QString &configPath, const QString &page)
{
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    QGuiApplication gui(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("wavepanel-qt-settings"));
    QGuiApplication::setDesktopFileName(QStringLiteral("wavepanel-qt-settings"));

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && bus.interface()->isServiceRegistered(QString::fromLatin1(kSettingsService))) {
        QDBusInterface other(QString::fromLatin1(kSettingsService), QString::fromLatin1(kSettingsPath),
                             QStringLiteral("org.wavepanel.Settings"), bus);
        other.call(QStringLiteral("Show"), page);
        return 0;
    }

    SettingsBackend backend(configPath, page);
    i18n::apply(backend.option(QVariant(), QStringLiteral("language"), QStringLiteral("en")).toString());
    if (bus.isConnected()) {
        new SettingsAdaptor(&backend);
        bus.registerObject(QString::fromLatin1(kSettingsPath), &backend);
        bus.registerService(QString::fromLatin1(kSettingsService));
    }
    setupIconTheme(backend.option(QStringLiteral("panel"), QStringLiteral("icon_theme")).toString());

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    // Promena jezika (i iz samog prozora): prevod se menja odmah, bez ponovnog otvaranja.
    QObject::connect(&backend, &SettingsBackend::configChanged, &engine, [&backend, &engine] {
        const QString before = i18n::current();
        if (i18n::apply(backend.option(QVariant(), QStringLiteral("language"), QStringLiteral("en")).toString()) != before) {
            engine.retranslate();
            emit backend.languageChanged();
        }
    });
    engine.load(QUrl(QStringLiteral("qrc:/qml/settings/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        QTextStream(stderr) << Tr::tr("The settings window could not be created.") << "\n";
        return 1;
    }
    return gui.exec();
}

}  // namespace wp
