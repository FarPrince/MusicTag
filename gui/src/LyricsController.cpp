#include "LyricsController.h"

#include "Application.h"

#include <KLocalizedString>
#include <QJsonArray>

namespace MusicTag {

LyricsController::LyricsController(Application *app, QObject *parent)
    : QObject(parent)
    , m_app(app)
{
    connect(app->client(), &CoreHostClient::notificationReceived,
            this, &LyricsController::onNotification);
}

void LyricsController::search(const QStringList &directories)
{
    if (m_running)
        return;
    if (directories.isEmpty()) {
        Q_EMIT noDirectoriesConfigured();
        return;
    }

    m_running = true;
    m_current = 0;
    m_total = 0;
    m_results.clear();
    m_summary.clear();
    m_status = i18n("Scanning for audio files…");
    Q_EMIT changed();

    QJsonArray dirs;
    for (const QString &d : directories)
        dirs.append(d);

    m_app->client()->call(QStringLiteral("searchLyrics"),
                          {{QStringLiteral("directories"), dirs}},
                          [this](const QJsonValue &result, const RpcError &error) {
        m_running = false;
        if (error.isError()) {
            m_status = error.dataCode == QLatin1String("cancelled") ? i18n("Cancelled") : i18n("Failed");
            m_summary = error.message;
        } else {
            const QJsonObject o = result.toObject();
            m_status = i18n("Done");
            m_summary = i18n("Downloaded: %1   Already had lyrics: %2   No match: %3   Errors: %4",
                             o.value(QStringLiteral("downloaded")).toInt(),
                             o.value(QStringLiteral("alreadyHadLyrics")).toInt(),
                             o.value(QStringLiteral("noMatch")).toInt(),
                             o.value(QStringLiteral("errors")).toInt());
        }
        Q_EMIT changed();
    });
}

void LyricsController::cancel()
{
    if (m_running)
        m_app->client()->call(QStringLiteral("cancelLyricsSearch"), CoreHostClient::Callback());
}

void LyricsController::onNotification(const QString &method, const QJsonObject &params)
{
    if (method != QLatin1String("lyrics/progress"))
        return;
    m_current = params.value(QStringLiteral("current")).toInt();
    m_total = params.value(QStringLiteral("total")).toInt();
    m_status = i18n("Searching lyrics: %1/%2", m_current, m_total);
    m_results.prepend(QVariantMap{
        {QStringLiteral("fileName"), params.value(QStringLiteral("fileName")).toString()},
        {QStringLiteral("outcome"), params.value(QStringLiteral("outcome")).toString()},
    });
    Q_EMIT changed();
}

} // namespace MusicTag
