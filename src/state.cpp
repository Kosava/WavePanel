#include "state.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

namespace wp {

State &State::instance()
{
    static State state;
    return state;
}

State::State()
{
    QString dir = qEnvironmentVariable("XDG_STATE_HOME");
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/.local/state");
    m_path = dir + QStringLiteral("/wavepanel-qt/state.json");
    QFile file(m_path);
    if (file.open(QIODevice::ReadOnly))
        m_data = QJsonDocument::fromJson(file.readAll()).object();
}

QVariant State::get(const QString &key, const QVariant &fallback) const
{
    const auto it = m_data.constFind(key);
    return it == m_data.constEnd() || it->isNull() ? fallback : it->toVariant();
}

void State::set(const QString &key, const QVariant &value)
{
    const QJsonValue json = QJsonValue::fromVariant(value);
    if (m_data.value(key) == json)
        return;
    m_data.insert(key, json);
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile file(m_path);     // upis preko privremenog fajla: nema polovično upisanog stanja
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(m_data).toJson());
        file.commit();
    }
}

}  // namespace wp
