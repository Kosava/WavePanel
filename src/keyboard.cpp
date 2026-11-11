#include "keyboard.h"

#include "platform/platform.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QPair>
#include <QProcess>
#include <QStandardPaths>

Q_LOGGING_CATEGORY(lcKeyboard, "wavepanel.keyboard")

namespace wp {

Keyboard::Keyboard(QObject *parent) : QObject(parent)
{
#ifdef WAVEPANEL_HAVE_X11
    if (QGuiApplication::platformName() == QLatin1String("xcb"))
        m_backend = platform::x11::createKeyboardBackend(this);
#endif
    if (!m_backend) {
        qCInfo(lcKeyboard) << "Raspored tastature: na ovom sistemu nije dostupan (radi na X11)";
        return;
    }
    m_backend->changed = [this](const platform::KeyboardLayouts &state) {
        if (state.layouts == m_layouts && state.variants == m_variants && state.current == m_current)
            return;
        m_layouts = state.layouts;
        m_variants = state.variants;
        m_current = state.current;
        emit changed();
    };
    m_backend->refresh();
}

QPair<QString, QString> Keyboard::splitLayout(const QString &text)
{
    const QString t = text.trimmed();
    const int open = t.indexOf(QLatin1Char('('));
    if (open < 0)
        return {t, QString()};
    const int close = t.indexOf(QLatin1Char(')'), open);
    return {t.left(open).trimmed(), t.mid(open + 1, (close < 0 ? t.size() : close) - open - 1).trimmed()};
}

QStringList Keyboard::makeLabels(const QStringList &layouts, const QStringList &variants)
{
    QStringList out;
    for (int i = 0; i < layouts.size(); ++i) {
        QString label = layouts.at(i).toUpper();
        // isti jezik više puta (npr. srpska latinica i ćirilica) — razlikuje ih varijanta
        if (layouts.count(layouts.at(i)) > 1) {
            const QString variant = variants.value(i);
            if (!variant.isEmpty())
                label += QLatin1Char(' ') + variant.left(3);
        }
        out << label;
    }
    return out;
}

QStringList Keyboard::labels() const
{
    return makeLabels(m_layouts, m_variants);
}

QStringList Keyboard::names() const
{
    QStringList out;
    for (int i = 0; i < m_layouts.size(); ++i) {
        const QString variant = m_variants.value(i);
        out << (variant.isEmpty() ? m_layouts.at(i) : QStringLiteral("%1 (%2)").arg(m_layouts.at(i), variant));
    }
    return out;
}

void Keyboard::setCurrent(int index)
{
    if (!m_backend || index < 0 || index >= m_layouts.size() || index == m_current)
        return;
    m_backend->setGroup(index);
}

void Keyboard::step(int direction)
{
    const int count = m_layouts.size();
    if (count > 1)
        setCurrent(((m_current + direction) % count + count) % count);
}

QString Keyboard::configure(const QStringList &wanted)
{
    QStringList layouts, variants;
    for (const QString &entry : wanted) {
        const auto [layout, variant] = splitLayout(entry);
        if (layout.isEmpty())
            continue;
        layouts << layout;
        variants << variant;
    }
    if (layouts.isEmpty() || !m_backend)
        return {};
    if (layouts.size() > 4)
        return QStringLiteral("Najviše 4 rasporeda mogu da budu aktivna u isto vreme");
    QStringList have = m_variants;
    while (have.size() < m_layouts.size())
        have << QString();
    if (layouts == m_layouts && variants == have)
        return {};

    const QString tool = QStandardPaths::findExecutable(QStringLiteral("setxkbmap"));
    if (tool.isEmpty())
        return QStringLiteral("Za postavljanje rasporeda treba program setxkbmap (paket xorg-setxkbmap)");
    QProcess process;
    process.start(tool, {QStringLiteral("-layout"), layouts.join(QLatin1Char(',')),
                         QStringLiteral("-variant"), variants.join(QLatin1Char(','))});
    if (!process.waitForFinished(3000)) {
        process.kill();
        process.waitForFinished(500);
        return QStringLiteral("setxkbmap se nije završio na vreme");
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString error = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
        qCWarning(lcKeyboard) << "setxkbmap:" << error;
        return QStringLiteral("Raspored „%1“ nije prihvaćen: %2")
            .arg(wanted.join(QStringLiteral(", ")), error.section(QLatin1Char('\n'), 0, 0));
    }
    m_backend->refresh();
    return {};
}

}  // namespace wp
