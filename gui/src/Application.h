#pragma once

#include "AlbumArtController.h"
#include "ColumnController.h"
#include "CoreHostClient.h"
#include "EditPanelController.h"
#include "FileTableModel.h"
#include "LyricsController.h"

#include <QObject>
#include <QUndoStack>
#include <QUrl>

namespace MusicTag {

/// The front-end orchestrator: owns the core-host client, the working-set model, and the
/// session undo stack, and drives folder open / edit / auto-save / rename. Exposed to QML as
/// a singleton (`MusicTag.App`). State that used to live in MainWindowViewModel lives here;
/// tag I/O, scanning and lyrics run in the helper.
class Application : public QObject
{
    Q_OBJECT

    Q_PROPERTY(MusicTag::FileTableModel *fileModel READ fileModel CONSTANT)
    Q_PROPERTY(MusicTag::ColumnController *columns READ columns CONSTANT)
    Q_PROPERTY(MusicTag::EditPanelController *editPanel READ editPanel CONSTANT)
    Q_PROPERTY(MusicTag::AlbumArtController *albumArt READ albumArt CONSTANT)
    Q_PROPERTY(MusicTag::LyricsController *lyrics READ lyrics CONSTANT)
    Q_PROPERTY(QString currentFolder READ currentFolder NOTIFY currentFolderChanged)
    Q_PROPERTY(int dirtyCount READ dirtyCount NOTIFY dirtyCountChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY undoStateChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY undoStateChanged)
    Q_PROPERTY(QString undoText READ undoText NOTIFY undoStateChanged)
    Q_PROPERTY(QString redoText READ redoText NOTIFY undoStateChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit Application(QObject *parent = nullptr);
    ~Application() override;

    static Application *instance() { return s_instance; }

    void startHelper();

    /// Reconciles the per-user Dolphin service menu with the FileManagerIntegration setting.
    void applyFileManagerIntegration();

    FileTableModel *fileModel() const { return m_model; }
    ColumnController *columns() const { return m_columns; }
    EditPanelController *editPanel() const { return m_editPanel; }
    AlbumArtController *albumArt() const { return m_albumArt; }
    LyricsController *lyrics() const { return m_lyrics; }
    CoreHostClient *client() const { return m_client; }
    QUndoStack *undoStack() const { return m_undo; }

    QString currentFolder() const { return m_currentFolder; }
    int dirtyCount() const;
    bool canUndo() const { return m_undo->canUndo(); }
    bool canRedo() const { return m_undo->canRedo(); }
    QString undoText() const { return m_undo->undoText(); }
    QString redoText() const { return m_undo->redoText(); }
    QString statusMessage() const { return m_statusMessage; }
    bool busy() const { return m_busy; }

    Q_INVOKABLE void openFolder(const QUrl &folder);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void undo() { m_undo->undo(); }
    Q_INVOKABLE void redo() { m_undo->redo(); }
    Q_INVOKABLE void saveAll();
    Q_INVOKABLE void normalizeSeparators();
    Q_INVOKABLE bool hasDirty() const { return dirtyCount() > 0; }
    Q_INVOKABLE void setSelection(const QList<int> &rows);

    /// True if Return/Enter was the key that produced the edit commit currently being
    /// handled (TableView's own filter swallows the key before QML editors can see it).
    /// Reading it clears it.
    Q_INVOKABLE bool consumeEnterPressed();

    /// Commit one tag field across `rows` as a single undo step (used by the grid and the
    /// edit panel). `value` is a QString or an int; an empty/zero value clears the field.
    void commitField(const QList<int> &rows, FileTableModel::Column column, const QVariant &value);
    void commitFieldSets(const QString &fieldLabel, const QList<QPair<int, TagSet>> &afters);
    void commitAlbumArt(const QList<int> &rows, FileTableModel::ArtAction action, const QByteArray &bytes);

Q_SIGNALS:
    void currentFolderChanged();
    void dirtyCountChanged();
    void undoStateChanged();
    void statusMessageChanged();
    void busyChanged();
    void helperReadyChanged(bool ready);
    void selectionChanged(const QList<int> &rows);
    void renameFailed(const QString &message);
    void scanFailed(const QString &message);
    void saveFailed(const QString &summary);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void loadFolder(const QString &path);
    void requestRename(int row, const QString &newName);
    void scheduleAutoSave();
    void doAutoSave();
    void setStatus(const QString &message);
    void setBusy(bool busy);

    static Application *s_instance;

    CoreHostClient *m_client;
    FileTableModel *m_model;
    ColumnController *m_columns;
    QUndoStack *m_undo;
    EditPanelController *m_editPanel;
    AlbumArtController *m_albumArt;
    LyricsController *m_lyrics;

    QString m_currentFolder;
    QString m_statusMessage;
    bool m_busy = false;
    bool m_autoSaveQueued = false;
    bool m_enterPressed = false;
    QList<int> m_selection;
};

} // namespace MusicTag
