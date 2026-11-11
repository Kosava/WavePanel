#include "wmsetup.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QXmlStreamReader>

namespace wp {

namespace {

const QString kMark = QStringLiteral("--toggle-menu");

// Delovi teksta koji su unutar <!-- komentara -->: tamo ništa ne tražimo i ništa ne upisujemo.
QList<QPair<qsizetype, qsizetype>> commentSpans(const QString &text)
{
    QList<QPair<qsizetype, qsizetype>> spans;
    static const QRegularExpression re(QStringLiteral("<!--.*?-->"), QRegularExpression::DotMatchesEverythingOption);
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        spans.append({m.capturedStart(), m.capturedEnd()});
    }
    return spans;
}

bool inside(const QList<QPair<qsizetype, qsizetype>> &spans, qsizetype pos)
{
    for (const auto &s : spans)
        if (pos >= s.first && pos < s.second)
            return true;
    return false;
}

// prvi pogodak koji nije u komentaru
QRegularExpressionMatch findLive(const QRegularExpression &re, const QString &text,
                                 const QList<QPair<qsizetype, qsizetype>> &spans, qsizetype from = 0)
{
    auto it = re.globalMatch(text, from);
    while (it.hasNext()) {
        const auto m = it.next();
        if (!inside(spans, m.capturedStart()))
            return m;
    }
    return {};
}

bool validXml(const QString &text)
{
    QXmlStreamReader xml(text);
    while (!xml.atEnd())
        xml.readNext();
    return !xml.hasError();
}

QString rcPath()
{
    QString dir = qEnvironmentVariable("WAVEPANEL_LABWC_DIR");     // za testove
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/labwc");
    return dir + QStringLiteral("/rc.xml");
}

QString markerPath()
{
    QString dir = qEnvironmentVariable("XDG_STATE_HOME");
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/.local/state");
    return dir + QStringLiteral("/wavepanel-qt/labwc-super-key");
}

}  // namespace

KeybindResult addLabwcKeybind(const QString &rcXml, const QString &command)
{
    const auto spans = commentSpans(rcXml);

    static const QRegularExpression markRe(QRegularExpression::escape(kMark));
    if (findLive(markRe, rcXml, spans).hasMatch())
        return {{}, QStringLiteral("Super taster je već podešen."), false};
    static const QRegularExpression superRe(QStringLiteral(R"(<keybind[^>]*\bkey\s*=\s*"Super_[LR]")"));
    if (findLive(superRe, rcXml, spans).hasMatch())
        return {{}, QStringLiteral("U rc.xml već postoji prečica za Super taster — ne diram je. "
                                   "Ako želiš meni na njoj, stavi komandu: %1").arg(command), false};

    const QString bind = QStringLiteral(
        "    <!-- WavePanel: Super taster otvara meni -->\n"
        "    <keybind key=\"Super_L\" onRelease=\"yes\">\n"
        "      <action name=\"Execute\" command=\"%1\" />\n"
        "    </keybind>\n").arg(command.toHtmlEscaped());
    // Čim postoji bar jedna prečica, labwc više ne učitava podrazumevane — zato <default />.
    const QString withDefaults = QStringLiteral("    <default />\n") + bind;

    QString out = rcXml;
    static const QRegularExpression openRe(QStringLiteral(R"(<keyboard(\s[^>]*?)?(/?)>)"));
    const auto open = findLive(openRe, rcXml, spans);
    if (open.hasMatch()) {
        if (!open.captured(2).isEmpty()) {
            // <keyboard /> — zatvoren u istoj oznaci; otvaramo ga da prečica bude unutra
            out.replace(open.capturedStart(), open.capturedLength(),
                        QStringLiteral("<keyboard%1>\n%2  </keyboard>").arg(open.captured(1).trimmed().isEmpty()
                                                                               ? QString() : open.captured(1),
                                                                           withDefaults));
        } else {
            static const QRegularExpression closeRe(QStringLiteral("</keyboard\\s*>"));
            const auto close = findLive(closeRe, rcXml, spans, open.capturedEnd());
            if (!close.hasMatch())
                return {{}, QStringLiteral("rc.xml: <keyboard> nije zatvoren — ne menjam fajl."), true};
            // ima li unutra već neka prečica ili <default />?
            bool hasBinds = false;
            static const QRegularExpression innerRe(QStringLiteral("<(keybind|default)\\b"));
            auto it = innerRe.globalMatch(rcXml, open.capturedEnd());
            while (it.hasNext()) {
                const auto m = it.next();
                if (m.capturedStart() >= close.capturedStart())
                    break;
                hasBinds = hasBinds || !inside(spans, m.capturedStart());
            }
            out.insert(open.capturedEnd(), QLatin1Char('\n') + (hasBinds ? bind : withDefaults).chopped(1));
        }
    } else {
        static const QRegularExpression rootRe(QStringLiteral("</labwc_config\\s*>"));
        const auto root = findLive(rootRe, rcXml, spans);
        if (!root.hasMatch())
            return {{}, QStringLiteral("rc.xml nema </labwc_config> — ne menjam fajl."), true};
        out.insert(root.capturedStart(), QStringLiteral("  <keyboard>\n%1  </keyboard>\n").arg(withDefaults));
    }
    if (!validXml(out))
        return {{}, QStringLiteral("rc.xml ne bi bio ispravan XML posle izmene — ne menjam fajl."), true};
    return {out, QStringLiteral("Super taster sada otvara meni."), false};
}

bool runningUnderLabwc()
{
    return !qEnvironmentVariableIsEmpty("LABWC_PID")
        || qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(QLatin1String("labwc"), Qt::CaseInsensitive);
}

QString setupLabwcSuperKey(bool force)
{
    const QString marker = markerPath();
    if (!force && QFileInfo::exists(marker))
        return {};      // već jednom urađeno; ako je korisnik obrisao prečicu, to je njegova odluka

    // onRelease postoji od labwc 0.7.3; bez njega bi meni iskakao na svaki Super+nešto
    QProcess version;
    version.start(QStringLiteral("labwc"), {QStringLiteral("--version")});
    if (version.waitForFinished(1500)) {
        static const QRegularExpression re(QStringLiteral(R"((\d+)\.(\d+)(?:\.(\d+))?)"));
        const auto m = re.match(QString::fromUtf8(version.readAllStandardOutput()));
        if (m.hasMatch()) {
            const int v = m.captured(1).toInt() * 10000 + m.captured(2).toInt() * 100 + m.captured(3).toInt();
            if (v < 703)
                return QStringLiteral("labwc %1 nema onRelease prečice (treba 0.7.3 ili noviji) — Super taster "
                                      "nije podešen. Meni možeš da vežeš za drugu prečicu: wavepanel-qt --toggle-menu")
                    .arg(m.captured(0));
        }
    }

    const QString path = rcPath();
    QString text;
    QFile file(path);
    const bool existed = file.exists();
    if (existed) {
        if (!file.open(QIODevice::ReadOnly))
            return QStringLiteral("Ne mogu da pročitam %1: %2").arg(path, file.errorString());
        text = QString::fromUtf8(file.readAll());
        file.close();
    } else {
        text = QStringLiteral("<?xml version=\"1.0\"?>\n<labwc_config>\n</labwc_config>\n");
    }

    QString command = QStringLiteral("wavepanel-qt --toggle-menu");
    if (QStandardPaths::findExecutable(QStringLiteral("wavepanel-qt")).isEmpty())
        command = QCoreApplication::applicationFilePath() + QStringLiteral(" --toggle-menu");

    const KeybindResult result = addLabwcKeybind(text, command);
    if (result.error)
        return result.message;
    if (!result.text.isEmpty()) {
        // rc.xml može biti symlink (dotfiles): pišemo u pravi fajl, da veza ostane veza
        const QString target = existed ? QFileInfo(path).canonicalFilePath() : path;
        QDir().mkpath(QFileInfo(target).absolutePath());
        if (existed) {
            const QString backup = target + QStringLiteral(".wavepanel.bak");
            QFile::remove(backup);
            QFile::copy(target, backup);
        }
        QSaveFile save(target);
        if (!save.open(QIODevice::WriteOnly) || save.write(result.text.toUtf8()) < 0 || !save.commit())
            return QStringLiteral("Ne mogu da upišem %1: %2").arg(target, save.errorString());
        QProcess::startDetached(QStringLiteral("labwc"), {QStringLiteral("--reconfigure")});
    }
    QDir().mkpath(QFileInfo(marker).absolutePath());
    QFile done(marker);
    if (done.open(QIODevice::WriteOnly))
        done.write("1\n");
    return result.message + (result.text.isEmpty() ? QString()
                                                   : QStringLiteral(" (%1; kopija: rc.xml.wavepanel.bak)").arg(path));
}

}  // namespace wp
