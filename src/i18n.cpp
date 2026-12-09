#include "i18n.h"

#include "config.h"

#include <QCoreApplication>
#include <QDir>
#include <QHash>
#include <QLoggingCategory>
#include <QTranslator>

Q_LOGGING_CATEGORY(lcI18n, "wavepanel.i18n")

namespace wp::i18n {

namespace {
QTranslator *g_translator = nullptr;
QString g_current = QStringLiteral("en");
}

QStringList codes()
{
    QStringList out{QStringLiteral("en")};
    const QStringList files = QDir(QStringLiteral(":/i18n")).entryList({QStringLiteral("wavepanel_*.qm")}, QDir::Files,
                                                                     QDir::Name);
    for (const QString &file : files)
        out << file.mid(10).chopped(3);     // wavepanel_sr.qm → sr
    return out;
}

QVariantList available()
{
    QVariantList out;
    for (const QString &code : codes()) {
        QString name;
        if (code == QLatin1String("en"))
            name = QStringLiteral("English");
        else if (code == QLatin1String("sr"))
            name = QStringLiteral("Srpski (latinica)");
        else {
            name = QLocale(code).nativeLanguageName();
            if (!name.isEmpty())
                name[0] = name[0].toUpper();
        }
        out << QVariantMap{{QStringLiteral("code"), code}, {QStringLiteral("name"), name.isEmpty() ? code : name}};
    }
    return out;
}

QString resolve(const QString &setting)
{
    const QString wanted = setting.trimmed().toLower();
    const QStringList known = codes();
    if (wanted == QLatin1String("auto")) {
        const QString system = QLocale::system().name().section(QLatin1Char('_'), 0, 0);
        return known.contains(system) ? system : QStringLiteral("en");
    }
    return known.contains(wanted) ? wanted : QStringLiteral("en");
}

QString configured(const QString &configPath)
{
    const QVariant value = parseTomlFile(configPath, nullptr).value(QStringLiteral("language"));
    return value.typeId() == QMetaType::QString ? value.toString() : QString();
}

QLocale locale()
{
    if (g_current == QLatin1String("sr"))
        return QLocale(QLocale::Serbian, QLocale::LatinScript, QLocale::Serbia);
    if (g_current == QLatin1String("en"))
        return QLocale(QLocale::English, QLocale::UnitedStates);
    return QLocale(g_current);
}

QString apply(const QString &setting)
{
    const QString code = resolve(setting);
    if (code == g_current && (g_translator || code == QLatin1String("en")))
        return code;
    if (g_translator) {
        QCoreApplication::removeTranslator(g_translator);
        delete g_translator;
        g_translator = nullptr;
    }
    if (code != QLatin1String("en")) {
        auto *translator = new QTranslator;
        if (translator->load(QStringLiteral(":/i18n/wavepanel_%1.qm").arg(code))) {
            QCoreApplication::installTranslator(translator);
            g_translator = translator;
        } else {
            delete translator;
            qCWarning(lcI18n).noquote() << "Translation" << code << "could not be loaded — using English";
            g_current = QStringLiteral("en");
            QLocale::setDefault(locale());
            return g_current;
        }
    }
    g_current = code;
    QLocale::setDefault(locale());      // Qt.locale() u QML-u: imena dana i meseci
    return code;
}

QString current()
{
    return g_current;
}

QStringList desktopSuffixes()
{
    if (g_current == QLatin1String("sr"))
        return {QStringLiteral("sr_RS@latin"), QStringLiteral("sr@latin"), QStringLiteral("sr_RS"), QStringLiteral("sr")};
    const QString territory = locale().name();      // en_US
    return {territory, g_current};
}

QString desktopText(const QString &text)
{
    return g_current == QLatin1String("sr") ? toLatin(text) : text;
}

QString toLatin(const QString &text)
{
    static const QHash<QChar, QString> map = {
        {u'а', "a"}, {u'б', "b"}, {u'в', "v"}, {u'г', "g"}, {u'д', "d"}, {u'ђ', "đ"}, {u'е', "e"}, {u'ж', "ž"},
        {u'з', "z"}, {u'и', "i"}, {u'ј', "j"}, {u'к', "k"}, {u'л', "l"}, {u'љ', "lj"}, {u'м', "m"}, {u'н', "n"},
        {u'њ', "nj"}, {u'о', "o"}, {u'п', "p"}, {u'р', "r"}, {u'с', "s"}, {u'т', "t"}, {u'ћ', "ć"}, {u'у', "u"},
        {u'ф', "f"}, {u'х', "h"}, {u'ц', "c"}, {u'ч', "č"}, {u'џ', "dž"}, {u'ш', "š"},
    };
    QString out;
    out.reserve(text.size());
    for (const QChar ch : text) {
        const auto it = map.constFind(ch.toLower());
        if (it == map.constEnd())
            out += ch;
        else if (ch.isUpper())
            out += it->at(0).toUpper() + it->mid(1);    // Љ → Lj
        else
            out += *it;
    }
    return out;
}

}  // namespace wp::i18n
