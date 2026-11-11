#include "configedit.h"

#include "config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>

namespace wp::configedit {

namespace {

bool bareKey(const QString &name)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9_-]+$"));
    return re.match(name).hasMatch();
}

// TOML "basic string"
QString quoted(const QString &s)
{
    QString out = QStringLiteral("\"");
    for (const QChar ch : s) {
        switch (ch.unicode()) {
        case '"': out += QStringLiteral("\\\""); break;
        case '\\': out += QStringLiteral("\\\\"); break;
        case '\n': out += QStringLiteral("\\n"); break;
        case '\r': out += QStringLiteral("\\r"); break;
        case '\t': out += QStringLiteral("\\t"); break;
        default:
            if (ch.unicode() < 0x20 || ch.unicode() == 0x7f)
                out += QStringLiteral("\\u") + QString::number(uint(ch.unicode()), 16).rightJustified(4, QLatin1Char('0'));
            else
                out += ch;
        }
    }
    return out + QLatin1Char('"');
}

QString keyText(const QString &name)
{
    return bareKey(name) ? name : quoted(name);
}

// Kraj vrednosti koja počinje na pos (bez komentara iza nje).
qsizetype valueEnd(const QString &text, qsizetype pos)
{
    int depth = 0;
    qsizetype i = pos;
    const qsizetype n = text.size();
    while (i < n) {
        const QChar ch = text[i];
        if (ch == QLatin1Char('"') || ch == QLatin1Char('\'')) {
            const bool triple = text.mid(i, 3) == QString(3, ch);
            const QString quote = triple ? QString(3, ch) : QString(ch);
            i += quote.size();
            while (i < n && text.mid(i, quote.size()) != quote) {
                if (ch == QLatin1Char('"') && text[i] == QLatin1Char('\\'))
                    ++i;
                else if (!triple && text[i] == QLatin1Char('\n'))
                    break;
                ++i;
            }
            i += quote.size();
            continue;
        }
        if (ch == QLatin1Char('#')) {
            if (depth == 0)
                break;
            while (i < n && text[i] != QLatin1Char('\n'))
                ++i;
            continue;
        }
        if (ch == QLatin1Char('[') || ch == QLatin1Char('{')) {
            ++depth;
        } else if (ch == QLatin1Char(']') || ch == QLatin1Char('}')) {
            if (--depth == 0)
                return i + 1;
        } else if (ch == QLatin1Char('\n') && depth == 0) {
            break;
        }
        ++i;
    }
    qsizetype j = qMin(i, n);
    while (j > pos && (text[j - 1] == QLatin1Char(' ') || text[j - 1] == QLatin1Char('\t')))
        --j;
    return j;
}

// Ako je red "ključ = …", vrati početak vrednosti; inače -1. keyPattern prazan = bilo koji ključ.
qsizetype assignment(const QString &text, qsizetype lineStart, qsizetype lineEnd, const QString &keyPattern = {})
{
    const QString key = keyPattern.isEmpty() ? QStringLiteral(R"((?:[A-Za-z0-9_-]+|"(?:[^"\\]|\\.)*"))") : keyPattern;
    const QRegularExpression re(QStringLiteral("[ \\t]*") + key + QStringLiteral("[ \\t]*=[ \\t]*"));
    const auto m = re.match(text, lineStart, QRegularExpression::NormalMatch,
                            QRegularExpression::AnchorAtOffsetMatchOption);
    return m.hasMatch() && m.capturedEnd() <= lineEnd ? m.capturedEnd() : -1;
}

qsizetype lineEndOf(const QString &text, qsizetype i, qsizetype limit)
{
    const qsizetype nl = text.indexOf(QLatin1Char('\n'), i);
    return nl < 0 || nl > limit ? limit : nl;
}

// Kraj tela sekcije = sledeće zaglavlje "[...]" (vrednosti preskačemo cele, i kad su u više redova).
qsizetype bodyEnd(const QString &text, qsizetype start)
{
    qsizetype i = start;
    const qsizetype n = text.size();
    while (i < n) {
        const qsizetype end = lineEndOf(text, i, n);
        if (QStringView(text).mid(i, end - i).trimmed().startsWith(QLatin1Char('[')))
            return i;
        const qsizetype eq = assignment(text, i, end);
        if (eq >= 0) {
            const qsizetype nl = text.indexOf(QLatin1Char('\n'), valueEnd(text, eq));
            i = nl < 0 ? n : nl + 1;
            continue;
        }
        i = end + 1;
    }
    return n;
}

QString partPattern(const QString &part)
{
    const QString q = QRegularExpression::escape(quoted(part));
    return bareKey(part) ? QStringLiteral("(?:%1|%2)").arg(QRegularExpression::escape(part), q) : q;
}

// (početak tela, kraj tela); false ako sekcija ne postoji. {} = deo fajla pre prvog zaglavlja.
bool sectionSpan(const QString &text, const QStringList &section, qsizetype *start, qsizetype *end)
{
    if (section.isEmpty()) {
        *start = 0;
        *end = bodyEnd(text, 0);
        return true;
    }
    QStringList parts;
    for (const QString &p : section)
        parts << partPattern(p);
    const QRegularExpression re(QStringLiteral("^[ \\t]*\\[[ \\t]*%1[ \\t]*\\][ \\t]*(?:#.*)?$")
                                    .arg(parts.join(QStringLiteral("[ \\t]*\\.[ \\t]*"))),
                                QRegularExpression::MultilineOption);
    const auto m = re.match(text);
    if (!m.hasMatch())
        return false;
    const qsizetype nl = text.indexOf(QLatin1Char('\n'), m.capturedEnd());
    *start = nl < 0 ? text.size() : nl + 1;
    *end = bodyEnd(text, *start);
    return true;
}

// (početak reda, početak vrednosti, kraj vrednosti) za ključ u sekciji
bool findKey(const QString &text, qsizetype start, qsizetype end, const QString &key, qsizetype *line,
             qsizetype *vstart, qsizetype *vend)
{
    const QString pattern = QStringLiteral("(?:%1|%2)").arg(QRegularExpression::escape(key),
                                                           QRegularExpression::escape(quoted(key)));
    qsizetype i = start;
    while (i < end) {
        const qsizetype le = lineEndOf(text, i, end);
        const qsizetype mine = assignment(text, i, le, pattern);
        if (mine >= 0) {
            *line = i;
            *vstart = mine;
            *vend = valueEnd(text, mine);
            return true;
        }
        const qsizetype eq = assignment(text, i, le);
        if (eq >= 0) {
            const qsizetype nl = text.indexOf(QLatin1Char('\n'), valueEnd(text, eq));
            i = nl < 0 ? end : nl + 1;
            continue;
        }
        i = le + 1;
    }
    return false;
}

QVariant lookup(QVariantMap data, const QStringList &section)
{
    for (const QString &part : section)
        data = data.value(part).toMap();
    return data;
}

}  // namespace

QString toToml(const QVariant &value, const QString &indent)
{
    switch (value.typeId()) {
    case QMetaType::Bool: return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    case QMetaType::Int: case QMetaType::UInt: case QMetaType::LongLong: case QMetaType::ULongLong:
        return QString::number(value.toLongLong());
    case QMetaType::Double: case QMetaType::Float: {
        const double d = value.toDouble();
        if (d == qRound64(d) && qAbs(d) < 1e15)     // QML brojevi su double: 40.0 pišemo kao 40
            return QString::number(qRound64(d));
        return QString::number(d, 'g', 12);
    }
    case QMetaType::QVariantMap: {
        QStringList inner;
        const QVariantMap map = value.toMap();
        for (auto it = map.begin(); it != map.end(); ++it)
            inner << keyText(it.key()) + QStringLiteral(" = ") + toToml(it.value());
        return inner.isEmpty() ? QStringLiteral("{}") : QStringLiteral("{ ") + inner.join(QStringLiteral(", "))
                                                            + QStringLiteral(" }");
    }
    case QMetaType::QVariantList: case QMetaType::QStringList: {
        const QVariantList list = value.toList();
        if (list.isEmpty())
            return QStringLiteral("[]");
        QStringList items;
        qsizetype total = 0;
        bool tables = false;
        for (const QVariant &v : list) {
            items << toToml(v, indent + QStringLiteral("    "));
            total += items.last().size();
            tables = tables || v.typeId() == QMetaType::QVariantMap;
        }
        if (total < 60 && !tables)
            return QLatin1Char('[') + items.join(QStringLiteral(", ")) + QLatin1Char(']');
        QString out = QStringLiteral("[\n");
        for (const QString &item : items)
            out += indent + QStringLiteral("    ") + item + QStringLiteral(",\n");
        return out + indent + QLatin1Char(']');
    }
    default:
        return quoted(value.toString());
    }
}

QString setOptions(QString text, const QStringList &section, const QVariantMap &updates)
{
    qsizetype start = 0, end = 0;
    if (!sectionSpan(text, section, &start, &end)) {
        QStringList keys;
        for (const QString &p : section)
            keys << keyText(p);
        QString body;
        for (auto it = updates.begin(); it != updates.end(); ++it)
            body += keyText(it.key()) + QStringLiteral(" = ") + toToml(it.value()) + QLatin1Char('\n');
        const QString sep = text.isEmpty() || text.endsWith(QLatin1String("\n\n")) ? QString()
                          : text.endsWith(QLatin1Char('\n')) ? QStringLiteral("\n") : QStringLiteral("\n\n");
        return text + sep + QLatin1Char('[') + keys.join(QLatin1Char('.')) + QStringLiteral("]\n") + body;
    }
    for (auto it = updates.begin(); it != updates.end(); ++it) {
        sectionSpan(text, section, &start, &end);
        qsizetype line = 0, vstart = 0, vend = 0;
        if (findKey(text, start, end, it.key(), &line, &vstart, &vend)) {
            text.replace(vstart, vend - vstart, toToml(it.value()));
            continue;
        }
        // Novi ključ ide posle poslednjeg "pravog" reda sekcije: komentari na kraju sekcije
        // obično opisuju sledeću, pa ostaju ispod.
        qsizetype insert = start, offset = start;
        const QString body = text.mid(start, end - start);
        for (const QString &row : body.split(QLatin1Char('\n'))) {
            offset += row.size() + 1;
            const QString t = row.trimmed();
            if (!t.isEmpty() && !t.startsWith(QLatin1Char('#')))
                insert = offset;
        }
        insert = qMin(insert, text.size());
        if (insert > 0 && text[insert - 1] != QLatin1Char('\n')) {
            text.insert(insert, QLatin1Char('\n'));
            ++insert;
        }
        text.insert(insert, keyText(it.key()) + QStringLiteral(" = ") + toToml(it.value()) + QLatin1Char('\n'));
    }
    return text;
}

QString removeOptions(QString text, const QStringList &section, const QStringList &keys)
{
    for (const QString &key : keys) {
        qsizetype start = 0, end = 0, line = 0, vstart = 0, vend = 0;
        if (!sectionSpan(text, section, &start, &end))
            return text;
        if (!findKey(text, start, end, key, &line, &vstart, &vend))
            continue;
        const qsizetype nl = text.indexOf(QLatin1Char('\n'), vend);
        text.remove(line, (nl < 0 ? text.size() : nl + 1) - line);
    }
    return text;
}

bool update(const QString &path, const QStringList &section, const QVariantMap &updates,
            const QStringList &removeKeys, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    QString text;
    QFile file(path);
    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly))
            return fail(QStringLiteral("Ne mogu da pročitam %1: %2").arg(path, file.errorString()));
        text = QString::fromUtf8(file.readAll());
        file.close();
    }
    const QString fresh = removeOptions(setOptions(text, section, updates), section, removeKeys);
    if (fresh == text)
        return true;

    // fajl mora ostati ispravan i sadržati baš ove vrednosti
    QString parseError;
    const QVariantMap data = parseToml(fresh.toUtf8(), &parseError);
    if (!parseError.isEmpty())
        return fail(QStringLiteral("Izmena bi pokvarila fajl (%1) — ništa nije upisano").arg(parseError));
    const QVariantMap target = lookup(data, section).toMap();
    for (auto it = updates.begin(); it != updates.end(); ++it)
        if (QJsonValue::fromVariant(target.value(it.key())) != QJsonValue::fromVariant(it.value()))
            return fail(QStringLiteral("Upis '%1' nije uspeo — ništa nije upisano").arg(it.key()));
    for (const QString &key : removeKeys)
        if (target.contains(key))
            return fail(QStringLiteral("Brisanje '%1' nije uspelo — ništa nije upisano").arg(key));

    // symlink (dotfiles) ostaje symlink: pišemo u fajl na koji pokazuje
    const QFileInfo info(path);
    const QString targetPath = info.exists() ? info.canonicalFilePath() : path;
    QDir().mkpath(QFileInfo(targetPath).absolutePath());
    QSaveFile save(targetPath);
    if (!save.open(QIODevice::WriteOnly) || save.write(fresh.toUtf8()) < 0 || !save.commit())
        return fail(QStringLiteral("Ne mogu da upišem %1: %2").arg(targetPath, save.errorString()));
    return true;
}

}  // namespace wp::configedit
