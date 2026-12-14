#include "CoreHostClient.h"

#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QTimer>

Q_LOGGING_CATEGORY(lcCoreHost, "musictag.corehost")

namespace MusicTag {

CoreHostClient::CoreHostClient(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::SeparateChannels);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &CoreHostClient::onReadyRead);
    connect(&m_process, &QProcess::finished, this, &CoreHostClient::onFinished);
    connect(&m_process, &QProcess::readyReadStandardError, this, [this] {
        const QByteArray err = m_process.readAllStandardError();
        if (!err.isEmpty())
            qCDebug(lcCoreHost).noquote() << "stderr:" << QString::fromUtf8(err).trimmed();
    });
}

CoreHostClient::~CoreHostClient()
{
    m_stopping = true;
    if (m_process.state() != QProcess::NotRunning) {
        m_process.closeWriteChannel(); // EOF -> clean helper shutdown
        if (!m_process.waitForFinished(2000)) {
            m_process.kill();
            m_process.waitForFinished(1000);
        }
    }
}

void CoreHostClient::start(const QString &program, const QStringList &arguments)
{
    m_program = program;
    m_arguments = arguments;
    m_stopping = false;
    m_buffer.clear();
    m_launchTimer.restart();
    qCInfo(lcCoreHost).noquote() << "starting" << program << arguments.join(QLatin1Char(' '));
    m_process.start(program, arguments);
    if (m_process.waitForStarted(5000))
        Q_EMIT started();
}

bool CoreHostClient::isRunning() const
{
    return m_process.state() == QProcess::Running;
}

int CoreHostClient::call(const QString &method, const QJsonObject &params, Callback cb)
{
    if (!isRunning()) {
        if (cb)
            cb(QJsonValue(), RpcError{-32603, QStringLiteral("internal-error"),
                                      QStringLiteral("musictag-core is not running")});
        return -1;
    }

    const int id = m_nextId++;
    if (cb)
        m_pending.insert(id, std::move(cb));

    QJsonObject msg{
        {QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
        {QStringLiteral("id"), id},
        {QStringLiteral("method"), method},
    };
    if (!params.isEmpty())
        msg.insert(QStringLiteral("params"), params);
    writeMessage(msg);
    return id;
}

CoreHostClient::SyncResult CoreHostClient::callSync(const QString &method, const QJsonObject &params, int timeoutMs)
{
    SyncResult out;
    bool done = false;
    QEventLoop loop;
    const int id = call(method, params, [&](const QJsonValue &result, const RpcError &error) {
        out.result = result;
        out.error = error;
        done = true;
        loop.quit();
    });
    if (!done) {
        QTimer::singleShot(timeoutMs, &loop, &QEventLoop::quit);
        loop.exec();
    }
    if (!done) {
        // Drop the still-registered callback: it captures `out`/`done`/`loop` by reference,
        // and this frame is about to return, so a response arriving after this point would
        // otherwise write through dangling references.
        m_pending.remove(id);
        out.error = RpcError{-32603, QStringLiteral("internal-error"), QStringLiteral("timed out")};
    }
    return out;
}

void CoreHostClient::notify(const QString &method, const QJsonObject &params)
{
    if (!isRunning())
        return;
    QJsonObject msg{
        {QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
        {QStringLiteral("method"), method},
    };
    if (!params.isEmpty())
        msg.insert(QStringLiteral("params"), params);
    writeMessage(msg);
}

void CoreHostClient::writeMessage(const QJsonObject &message)
{
    QByteArray line = QJsonDocument(message).toJson(QJsonDocument::Compact);
    line.append('\n');
    m_process.write(line);
}

void CoreHostClient::onReadyRead()
{
    m_buffer += m_process.readAllStandardOutput();
    int nl;
    while ((nl = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(nl);
        m_buffer.remove(0, nl + 1);
        if (!line.trimmed().isEmpty())
            dispatchLine(line);
    }
}

void CoreHostClient::dispatchLine(const QByteArray &line)
{
    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(line, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
        qCWarning(lcCoreHost).noquote() << "unparseable line:" << line;
        return;
    }
    const QJsonObject o = doc.object();

    if (!o.contains(QStringLiteral("id"))) {
        // Notification.
        Q_EMIT notificationReceived(o.value(QStringLiteral("method")).toString(),
                                    o.value(QStringLiteral("params")).toObject());
        return;
    }

    const int id = o.value(QStringLiteral("id")).toInt();
    const Callback cb = m_pending.take(id);
    if (!cb)
        return;

    if (o.contains(QStringLiteral("error"))) {
        const QJsonObject e = o.value(QStringLiteral("error")).toObject();
        RpcError err;
        err.code = e.value(QStringLiteral("code")).toInt();
        err.message = e.value(QStringLiteral("message")).toString();
        err.dataCode = e.value(QStringLiteral("data")).toObject().value(QStringLiteral("code")).toString();
        cb(QJsonValue(), err);
    } else {
        cb(o.value(QStringLiteral("result")), RpcError{});
    }
}

void CoreHostClient::onFinished(int exitCode, QProcess::ExitStatus status)
{
    qCWarning(lcCoreHost) << "musictag-core exited" << exitCode << status;
    failAllPending(RpcError{-32603, QStringLiteral("internal-error"),
                            QStringLiteral("musictag-core exited unexpectedly")});
    if (m_stopping)
        return;

    Q_EMIT crashed();

    // A helper that dies right after launch (missing runtime, bad install) would otherwise be
    // respawned in a tight loop, so give up after a few quick exits in a row.
    m_quickExits = m_launchTimer.isValid() && m_launchTimer.elapsed() < 3000 ? m_quickExits + 1 : 0;
    if (m_quickExits >= 3) {
        qCWarning(lcCoreHost) << "musictag-core keeps exiting right after launch; not restarting it";
        return;
    }

    // Respawn so the session survives a helper crash.
    if (!m_program.isEmpty())
        start(m_program, m_arguments);
}

void CoreHostClient::failAllPending(const RpcError &error)
{
    const auto callbacks = m_pending;
    m_pending.clear();
    for (const auto &cb : callbacks)
        cb(QJsonValue(), error);
}

} // namespace MusicTag
