// Process — QML tip za pokretanje shell komande (executor i korisnički plugini).
//
//   import WavePanel.Native 1.0
//   Process { command: "date +%H"; interval: 5; onFinished: label.text = output }
#pragma once

#include <QObject>
#include <QProcess>
#include <QQmlParserStatus>
#include <QTimer>

namespace wp {

class Process : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_PROPERTY(QString command READ command WRITE setCommand NOTIFY commandChanged)
    Q_PROPERTY(double interval READ interval WRITE setInterval NOTIFY intervalChanged)   // s; 0 = jednom
    Q_PROPERTY(double timeout READ timeout WRITE setTimeout NOTIFY timeoutChanged)       // s; 0 = bez
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString output READ output NOTIFY finished)
    Q_PROPERTY(QString errorText READ errorText NOTIFY finished)
    Q_PROPERTY(int exitCode READ exitCode NOTIFY finished)

public:
    explicit Process(QObject *parent = nullptr);
    ~Process() override;

    QString command() const { return m_command; }
    void setCommand(const QString &command);
    double interval() const { return m_interval; }
    void setInterval(double seconds);
    double timeout() const { return m_timeout; }
    void setTimeout(double seconds);
    bool active() const { return m_active; }
    void setActive(bool active);
    bool running() const { return m_proc && m_proc->state() != QProcess::NotRunning; }
    QString output() const { return m_output; }
    QString errorText() const { return m_error; }
    int exitCode() const { return m_exitCode; }

    void classBegin() override {}
    void componentComplete() override;

    Q_INVOKABLE void run();     // ne pokreće ponovo dok prethodno izvršavanje traje

signals:
    void commandChanged();
    void intervalChanged();
    void timeoutChanged();
    void activeChanged();
    void runningChanged();
    void finished();

private:
    void updateTimer();
    void done(int code, const QString &error);

    QString m_command, m_output, m_error;
    double m_interval = 0, m_timeout = 10;
    bool m_active = true, m_complete = false;
    int m_exitCode = 0;
    QProcess *m_proc = nullptr;
    QTimer m_timer, m_kill;
};

}  // namespace wp
