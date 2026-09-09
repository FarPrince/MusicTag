#pragma once

#include <QObject>
#include <QVariantList>

namespace MusicTag {

class Application;

/// Drives the "Search Lyrics" sheet: runs the helper's long-running searchLyrics over the
/// configured directories, streams per-file progress from lyrics/progress notifications, and
/// reports the end tally. Mirrors LyricsSearchDialogViewModel.
class LyricsController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(int current READ current NOTIFY changed)
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(QVariantList results READ results NOTIFY changed) ///< newest first: {fileName, outcome}

public:
    explicit LyricsController(Application *app, QObject *parent = nullptr);

    bool running() const { return m_running; }
    int current() const { return m_current; }
    int total() const { return m_total; }
    QString status() const { return m_status; }
    QString summary() const { return m_summary; }
    QVariantList results() const { return m_results; }

    Q_INVOKABLE void search(const QStringList &directories);
    Q_INVOKABLE void cancel();

Q_SIGNALS:
    void changed();
    void noDirectoriesConfigured();

private:
    void onNotification(const QString &method, const QJsonObject &params);

    Application *m_app;
    bool m_running = false;
    int m_current = 0;
    int m_total = 0;
    QString m_status;
    QString m_summary;
    QVariantList m_results;
};

} // namespace MusicTag
