// Stanje koje panel sam pamti (~/.local/state/wavepanel-qt/state.json): učestalost pokretanja,
// izabrano mesto za prognozu… Podešavanja korisnika nisu ovde, nego u config.toml.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QVariant>

namespace wp {

class State
{
public:
    static State &instance();

    QVariant get(const QString &key, const QVariant &fallback = {}) const;
    void set(const QString &key, const QVariant &value);

private:
    State();
    QString m_path;
    QJsonObject m_data;
};

}  // namespace wp
