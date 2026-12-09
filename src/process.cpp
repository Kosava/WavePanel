#include "process.h"

#include <QDir>

#include <memory>

#include <csignal>
#include <unistd.h>

namespace wp {

static constexpr qsizetype kMaxOutput = 64 * 1024;

// Komanda radi u svojoj grupi procesa, pa se prekida cela (sh i sve što je pokrenuo).
static void killGroup(QProcess *proc)
{
    const qint64 pid = proc->processId();
    if (pid > 0)
        ::kill(-pid_t(pid), SIGKILL);
    proc->kill();
}

Process::Process(QObject *parent) : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &Process::run);
    m_kill.setSingleShot(true);
    connect(&m_kill, &QTimer::timeout, this, [this] {
        if (!running())
            return;
        // komanda koja visi ne sme zauvek da blokira osvežavanje
        QProcess *p = m_proc;
        m_proc = nullptr;
        p->disconnect(this);
        connect(p, &QProcess::finished, p, &QObject::deleteLater);
        killGroup(p);
        done(-1, tr("timed out after %1 s").arg(m_timeout));
        emit runningChanged();
    });
}

Process::~Process()
{
    if (m_proc) {
        m_proc->disconnect(this);
        killGroup(m_proc);
        m_proc->waitForFinished(300);
    }
}

void Process::setCommand(const QString &command)
{
    if (command == m_command)
        return;
    m_command = command;
    emit commandChanged();
    if (m_complete && m_active)
        run();
}

void Process::setInterval(double seconds)
{
    if (qFuzzyCompare(seconds + 1, m_interval + 1))
        return;
    m_interval = qMax(0.0, seconds);
    emit intervalChanged();
    updateTimer();
}

void Process::setTimeout(double seconds)
{
    m_timeout = qMax(0.0, seconds);
    emit timeoutChanged();
}

void Process::setActive(bool active)
{
    if (active == m_active)
        return;
    m_active = active;
    emit activeChanged();
    updateTimer();
    if (m_complete && m_active)
        run();
}

void Process::componentComplete()
{
    m_complete = true;
    updateTimer();
    if (m_active)
        run();
}

void Process::updateTimer()
{
    if (!m_complete || !m_active || m_interval <= 0) {
        m_timer.stop();
        return;
    }
    const int ms = qMax(100, int(m_interval * 1000));
    // cele sekunde: grublji tajmer, manje buđenja procesora
    m_timer.setTimerType(ms >= 1000 && ms % 1000 == 0 ? Qt::VeryCoarseTimer : Qt::CoarseTimer);
    m_timer.start(ms);
}

void Process::run()
{
    if (m_command.trimmed().isEmpty() || running())
        return;
    m_proc = new QProcess(this);
    m_proc->setWorkingDirectory(QDir::homePath());
    m_proc->setProgram(QStringLiteral("sh"));
    m_proc->setArguments({QStringLiteral("-c"), m_command});
    m_proc->setChildProcessModifier([] { ::setpgid(0, 0); });
    // Izlaz se čita čim stigne i zadržava se samo početak: komanda koja stalno piše (a nema
    // rok) inače bi punila memoriju sve dok ne završi.
    auto out = std::make_shared<QByteArray>(), err = std::make_shared<QByteArray>();
    auto keep = [](QByteArray &buffer, const QByteArray &chunk) {
        if (buffer.size() < kMaxOutput)
            buffer += chunk.left(kMaxOutput - buffer.size());
    };
    connect(m_proc, &QProcess::readyReadStandardOutput, this, [p = m_proc, out, keep] {
        keep(*out, p->readAllStandardOutput());
    });
    connect(m_proc, &QProcess::readyReadStandardError, this, [p = m_proc, err, keep] {
        keep(*err, p->readAllStandardError());
    });
    connect(m_proc, &QProcess::finished, this, [this, out, err, keep](int code, QProcess::ExitStatus status) {
        QProcess *p = m_proc;
        m_proc = nullptr;
        m_kill.stop();
        keep(*out, p->readAllStandardOutput());
        keep(*err, p->readAllStandardError());
        m_output = QString::fromUtf8(*out);
        const QString errText = QString::fromUtf8(*err).trimmed();
        p->deleteLater();
        done(status == QProcess::CrashExit ? -1 : code, errText);
        emit runningChanged();
    });
    connect(m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart || !m_proc)
            return;
        const QString msg = m_proc->errorString();
        m_proc->deleteLater();
        m_proc = nullptr;
        m_kill.stop();
        m_output.clear();
        done(-1, msg);
        emit runningChanged();
    });
    m_proc->start();
    if (m_timeout > 0)
        m_kill.start(int(m_timeout * 1000));
    emit runningChanged();
}

void Process::done(int code, const QString &error)
{
    m_exitCode = code;
    m_error = error;
    if (code == -1 && !error.isEmpty())
        m_output.clear();
    emit finished();
}

}  // namespace wp
