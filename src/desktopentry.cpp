#include "desktopentry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLocale>
#include <QLoggingCategory>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>
#include <QStringList>

Q_LOGGING_CATEGORY(lcApps, "wavepanel.apps")

namespace wp {

QVariantMap DesktopEntry::toMap() const
{
    if (!valid)
        return {};
    return {{QStringLiteral("id"), id}, {QStringLiteral("path"), path}, {QStringLiteral("name"), name},
            {QStringLiteral("comment"), comment}, {QStringLiteral("icon"), icon}};
}

static DesktopEntry parse(const QString &path)
{
    DesktopEntry entry;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return entry;

    const QString locale = QLocale().name();                     // sr_RS
    const QString lang = locale.section(QLatin1Char('_'), 0, 0); // sr
    QHash<QString, QString> keys;
    bool inMain = false;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (line.startsWith(QLatin1Char('['))) {
            if (inMain)
                break;      // akcije i ostale grupe nas ne zanimaju
            inMain = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (inMain && eq > 0)
            keys.insert(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
    }
    if (keys.value(QStringLiteral("Type"), QStringLiteral("Application")) != QLatin1String("Application")
        || keys.value(QStringLiteral("Exec")).isEmpty())
        return entry;

    auto localized = [&](const QString &key) {
        for (const QString &suffix : QStringList{locale, lang, lang + QStringLiteral("@latin")}) {
            const QString v = keys.value(QStringLiteral("%1[%2]").arg(key, suffix));
            if (!v.isEmpty())
                return v;
        }
        return keys.value(key);
    };
    entry.path = path;
    entry.id = QFileInfo(path).completeBaseName();
    entry.name = localized(QStringLiteral("Name"));
    entry.comment = localized(QStringLiteral("Comment"));
    entry.icon = keys.value(QStringLiteral("Icon"));
    entry.exec = keys.value(QStringLiteral("Exec"));
    entry.workDir = keys.value(QStringLiteral("Path"));
    entry.wmClass = keys.value(QStringLiteral("StartupWMClass"));
    entry.terminal = keys.value(QStringLiteral("Terminal")) == QLatin1String("true");
    entry.valid = true;
    return entry;
}

DesktopEntry findDesktopEntry(const QString &rawId)
{
    QString id = rawId.trimmed();
    if (id.startsWith(QLatin1String("file://")))
        id = id.mid(7);
    if (id.startsWith(QLatin1Char('~')))
        id = QDir::homePath() + id.mid(1);
    if (id.startsWith(QLatin1Char('/')))
        return parse(id);
    if (id.isEmpty() || id.contains(QLatin1Char('/')))
        return {};
    if (id.endsWith(QLatin1String(".desktop")))
        id.chop(8);

    const QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &dir : dirs) {
        const QString path = dir + QLatin1Char('/') + id + QStringLiteral(".desktop");
        if (QFileInfo::exists(path)) {
            const DesktopEntry e = parse(path);
            if (e.valid)
                return e;
        }
    }
    // "firefox" → org.mozilla.firefox.desktop, Firefox.desktop…
    const QString lower = id.toLower();
    for (const QString &dir : dirs) {
        const QStringList files = QDir(dir).entryList({QStringLiteral("*.desktop")}, QDir::Files);
        for (const QString &file : files) {
            const QString base = file.chopped(8).toLower();
            if (base == lower || base.endsWith(QLatin1Char('.') + lower)) {
                const DesktopEntry e = parse(dir + QLatin1Char('/') + file);
                if (e.valid)
                    return e;
            }
        }
    }
    return {};
}

QString iconForAppId(const QString &appId)
{
    static QHash<QString, QString> cache;
    static QHash<QString, QString> byClass;      // StartupWMClass → ikonica
    static bool indexed = false;
    const QString key = appId.toLower();
    if (key.isEmpty())
        return QStringLiteral("application-x-executable");
    const auto hit = cache.constFind(key);
    if (hit != cache.constEnd())
        return *hit;

    QString icon;
    const DesktopEntry entry = findDesktopEntry(appId);
    if (entry.valid && !entry.icon.isEmpty())
        icon = entry.icon;
    if (icon.isEmpty()) {
        if (!indexed) {     // jednom pročitamo StartupWMClass svih programa
            indexed = true;
            for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
                const QStringList files = QDir(dir).entryList({QStringLiteral("*.desktop")}, QDir::Files);
                for (const QString &file : files) {
                    const DesktopEntry e = parse(dir + QLatin1Char('/') + file);
                    if (e.valid && !e.wmClass.isEmpty() && !e.icon.isEmpty()
                        && !byClass.contains(e.wmClass.toLower()))
                        byClass.insert(e.wmClass.toLower(), e.icon);
                }
            }
        }
        icon = byClass.value(key);
    }
    // rezerve: samo ime programa je često i ime ikonice
    QStringList names;
    if (!icon.isEmpty())
        names << icon;
    names << appId << key << key.section(QLatin1Char('.'), -1) << QStringLiteral("application-x-executable");
    names.removeDuplicates();
    const QString result = names.join(QLatin1Char('|'));
    cache.insert(key, result);
    return result;
}

// Exec iz .desktop fajla: izbaci %f, %U… (panel ne prosleđuje fajlove)
static QString cleanExec(const QString &exec)
{
    QString out;
    for (int i = 0; i < exec.size(); ++i) {
        if (exec[i] == QLatin1Char('%') && i + 1 < exec.size()) {
            if (exec[i + 1] == QLatin1Char('%'))
                out += QLatin1Char('%');
            ++i;
            continue;
        }
        out += exec[i];
    }
    return out.simplified();
}

bool runCommand(const QString &command, const QString &workDir)
{
    if (command.trimmed().isEmpty())
        return false;
    QProcess proc;
    proc.setProgram(QStringLiteral("sh"));
    proc.setArguments({QStringLiteral("-c"), command});
    proc.setWorkingDirectory(!workDir.isEmpty() && QFileInfo(workDir).isDir() ? workDir : QDir::homePath());
    // izlaz pokrenutih programa ne treba da puni log panela
    proc.setStandardOutputFile(QProcess::nullDevice());
    proc.setStandardErrorFile(QProcess::nullDevice());
    const bool ok = proc.startDetached();
    if (!ok)
        qCWarning(lcApps).noquote() << "Ne mogu da pokrenem:" << command;
    return ok;
}

bool launch(const DesktopEntry &entry)
{
    if (!entry.valid)
        return false;
    QString command = cleanExec(entry.exec);
    if (entry.terminal) {
        QString term = qEnvironmentVariable("TERMINAL");
        if (term.isEmpty()) {
            for (const char *t : {"foot", "alacritty", "kitty", "wezterm", "konsole", "xfce4-terminal",
                                  "lxterminal", "xterm"}) {
                if (!QStandardPaths::findExecutable(QString::fromLatin1(t)).isEmpty()) {
                    term = QString::fromLatin1(t);
                    break;
                }
            }
        }
        if (term.isEmpty()) {
            qCWarning(lcApps).noquote() << entry.name << "traži terminal, a nijedan nije nađen ($TERMINAL)";
            return false;
        }
        command = term + QStringLiteral(" -e ") + command;
    }
    qCDebug(lcApps).noquote() << "Pokrećem" << entry.id << "→" << command;
    return runCommand(command, entry.workDir);
}

}  // namespace wp
