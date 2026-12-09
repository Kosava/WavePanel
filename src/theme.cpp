#include "theme.h"

#include "i18n.h"

#include "config.h"

#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QRegularExpression>

Q_LOGGING_CATEGORY(lcTheme, "wavepanel.theme")

namespace wp {

static bool validName(const QString &name)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]*$"));
    return re.match(name).hasMatch() && !name.contains(QLatin1String(".."));
}

// "rgba(17, 20, 28, 0.94)" → "#f011141c" (QML ne razume rgba() tekst)
static QVariant normalize(const QVariant &value)
{
    if (value.typeId() == QMetaType::QVariantMap) {
        QVariantMap out;
        const QVariantMap in = value.toMap();
        for (auto it = in.begin(); it != in.end(); ++it)
            out.insert(it.key(), normalize(it.value()));
        return out;
    }
    if (value.typeId() != QMetaType::QString)
        return value;
    static const QRegularExpression re(QStringLiteral(
        R"(^\s*rgba?\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*(?:,\s*([0-9.]+)\s*)?\)\s*$)"));
    const auto m = re.match(value.toString());
    if (!m.hasMatch())
        return value;
    QColor c(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    if (!m.captured(4).isEmpty())
        c.setAlphaF(qBound(0.0, m.captured(4).toDouble(), 1.0));
    return c.name(QColor::HexArgb);
}

// "$accent" → vrednost promenljive accent (i unutar [plugin.*])
static QVariant resolve(const QVariant &value, const QVariantMap &vars, int depth = 0)
{
    if (value.typeId() == QMetaType::QVariantMap) {
        QVariantMap out;
        const QVariantMap in = value.toMap();
        for (auto it = in.begin(); it != in.end(); ++it)
            out.insert(it.key(), resolve(it.value(), vars, depth));
        return out;
    }
    if (value.typeId() == QMetaType::QString && depth < 8) {
        const QString s = value.toString();
        if (s.startsWith(QLatin1Char('$')) && vars.contains(s.mid(1)))
            return resolve(vars.value(s.mid(1)), vars, depth + 1);
    }
    return value;
}

Theme::Theme(QObject *parent) : QObject(parent) {}

QString Theme::findDir(const QString &name)
{
    if (!validName(name))
        return {};
    for (const QString &base : paths::themeDirs()) {
        const QString dir = base + QLatin1Char('/') + name;
        if (QFileInfo::exists(dir + QStringLiteral("/theme.toml")))
            return dir;
    }
    return {};
}

QList<ThemeInfo> Theme::list()
{
    QList<ThemeInfo> result;
    QStringList seen;
    const QString userDir = paths::userThemesDir();
    for (const QString &base : paths::themeDirs()) {
        const QStringList names = QDir(base).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &name : names) {
            const QString dir = base + QLatin1Char('/') + name;
            if (seen.contains(name) || !QFileInfo::exists(dir + QStringLiteral("/theme.toml")))
                continue;
            seen << name;
            const QVariantMap meta = parseTomlFile(dir + QStringLiteral("/theme.toml"), nullptr)
                                         .value(QStringLiteral("meta")).toMap();
            result << ThemeInfo{name, meta.value(QStringLiteral("name"), name).toString(), dir,
                                meta.value(QStringLiteral("dark"), true).toBool(), base == userDir};
        }
    }
    return result;
}

bool Theme::load(const QString &name, QString *error, bool quiet)
{
    const QString dir = findDir(name);
    if (dir.isEmpty()) {
        if (error)
            *error = Tr::tr("theme '%1' does not exist").arg(name);
        return false;
    }
    QString err;
    const QVariantMap data = parseTomlFile(dir + QStringLiteral("/theme.toml"), &err);
    if (!err.isEmpty()) {
        if (error)
            *error = QStringLiteral("%1/theme.toml: %2").arg(dir, err);
        return false;
    }
    // sve što tema ne navede dolazi iz podrazumevanih vrednosti
    const QVariantMap merged = deepMerge(
        parseTomlFile(QStringLiteral(":/data/theme-defaults.toml"), nullptr), data);

    QVariantMap vars = normalize(merged.value(QStringLiteral("vars")).toMap()).toMap();
    for (auto it = vars.begin(); it != vars.end(); ++it)
        it.value() = resolve(it.value(), vars);
    const QVariantMap meta = merged.value(QStringLiteral("meta")).toMap();

    static const QRegularExpression ident(QStringLiteral("^[a-z][A-Za-z0-9_]*$"));
    for (auto it = vars.begin(); it != vars.end(); ++it) {
        if (ident.match(it.key()).hasMatch())
            m_vars.insert(it.key(), it.value());
        else
            qCWarning(lcTheme).noquote() << Tr::tr("Theme %1: variable name %2 is not valid (lowercase letters, "
                                                   "digits, _)").arg(name, it.key());
    }
    // [plugin.<ime>] — izgled pojedinačnog plugina (bg, fg, radius, bold…)
    m_vars.insert(QStringLiteral("plugins"),
                  resolve(normalize(merged.value(QStringLiteral("plugin")).toMap()), vars));
    m_vars.insert(QStringLiteral("dark"), meta.value(QStringLiteral("dark"), true).toBool());
    m_vars.insert(QStringLiteral("name"), name);

    m_geometry = merged.value(QStringLiteral("panel")).toMap();
    m_name = name;
    m_title = meta.value(QStringLiteral("name"), name).toString();
    m_dir = dir;
    if (!quiet)
        qCInfo(lcTheme).noquote() << Tr::tr("Applied theme: %1 (%2)").arg(m_title, dir);
    return true;
}

}  // namespace wp
