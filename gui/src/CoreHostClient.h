#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QProcess>
#include <functional>

namespace MusicTag {

/// Stable machine-readable error identifier from a JSON-RPC error's `data.code`
/// (see core-host/PROTOCOL.md). Empty when the response was a success.
struct RpcError {
    int code = 0;          ///< numeric JSON-RPC code
    QString dataCode;      ///< stable string, e.g. "target-exists"
    QString message;

    bool isError() const { return code != 0 || !dataCode.isEmpty(); }
};

/// Persistent JSON-RPC 2.0 client for the `musictag-core` helper, framed as newline-
/// delimited JSON on the child process's stdin/stdout. Requests are fire-and-callback;
/// responses correlate by id. Notifications (e.g. lyrics/progress) surface via a signal.
/// The helper is respawned automatically if it exits while requests are outstanding.
class CoreHostClient : public QObject
{
    Q_OBJECT

public:
    using Callback = std::function<void(const QJsonValue &result, const RpcError &error)>;

    explicit CoreHostClient(QObject *parent = nullptr);
    ~CoreHostClient() override;

    /// `program` is the path to the musictag-core executable (or "dotnet" with the DLL as
    /// the first arg). Starts the process; safe to call once.
    void start(const QString &program, const QStringList &arguments = {});
    bool isRunning() const;

    /// Sends a request. `cb` is invoked on the Qt event loop when the response arrives, or
    /// with an error if the call cannot be delivered (helper gone). Returns the request id
    /// (for callSync's timeout bookkeeping), or -1 if `cb` was already invoked synchronously.
    int call(const QString &method, const QJsonObject &params, Callback cb);
    int call(const QString &method, Callback cb) { return call(method, QJsonObject(), std::move(cb)); }

    /// Blocking variant for discrete user actions (e.g. rename on Enter) that need a result
    /// before continuing. Spins a nested event loop with a timeout.
    struct SyncResult {
        QJsonValue result;
        RpcError error;
    };
    SyncResult callSync(const QString &method, const QJsonObject &params, int timeoutMs = 15000);

    /// Notification the other way is not used, but a bare notification (no id/response):
    void notify(const QString &method, const QJsonObject &params = {});

Q_SIGNALS:
    void notificationReceived(const QString &method, const QJsonObject &params);
    void started();
    void crashed();

private:
    void onReadyRead();
    void onFinished(int exitCode, QProcess::ExitStatus status);
    void dispatchLine(const QByteArray &line);
    void failAllPending(const RpcError &error);
    void writeMessage(const QJsonObject &message);

    QProcess m_process;
    QString m_program;
    QStringList m_arguments;
    QByteArray m_buffer;
    int m_nextId = 1;
    QHash<int, Callback> m_pending;
    bool m_stopping = false;
    QElapsedTimer m_launchTimer;
    int m_quickExits = 0;
};

} // namespace MusicTag
