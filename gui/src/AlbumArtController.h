#pragma once

#include "FileTableModel.h"

#include <QHash>
#include <QObject>
#include <QUrl>

namespace MusicTag {

class Application;

/// Owns album-art display + editing for the current selection, independent of the edit
/// panel. "Effective art" per row: Replaced -> the pending bytes; Removed -> none;
/// Unchanged -> whatever is embedded on disk (fetched lazily via the helper's readFile and
/// cached by path). Mirrors AlbumArtViewModel.
class AlbumArtController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool enabled READ enabled NOTIFY changed)
    Q_PROPERTY(bool mixed READ mixed NOTIFY changed)
    Q_PROPERTY(bool hasImage READ hasImage NOTIFY changed)
    Q_PROPERTY(QString imageDataUri READ imageDataUri NOTIFY changed)
    Q_PROPERTY(QString details READ details NOTIFY changed)

public:
    AlbumArtController(Application *app, FileTableModel *model, QObject *parent = nullptr);

    void setSelection(const QList<int> &rows);
    void noteDiskArt(const QString &path, const QByteArray &bytes); ///< fed by Application's readFile

    bool enabled() const { return !m_rows.isEmpty(); }
    bool mixed() const { return m_mixed; }
    bool hasImage() const { return !m_current.isEmpty(); }
    QString imageDataUri() const;
    QString details() const { return m_details; }

    Q_INVOKABLE void replaceFromFile(const QUrl &file);
    Q_INVOKABLE void removeArt();
    Q_INVOKABLE void pasteFromClipboard();
    Q_INVOKABLE void copyToClipboard();
    Q_INVOKABLE void extractToFile(const QUrl &file);

Q_SIGNALS:
    void changed();
    void needsDiskArt(const QString &path); ///< Application should readFile and call noteDiskArt

private:
    void refresh();
    QByteArray effectiveArt(const FileTableModel::Row &r, bool &known) const;
    void applyReplace(const QByteArray &bytes);

    Application *m_app;
    FileTableModel *m_model;
    QList<int> m_rows;
    QHash<QString, QByteArray> m_diskArt;
    QByteArray m_current;
    QString m_currentMime;
    QString m_details;
    bool m_mixed = false;
};

} // namespace MusicTag
