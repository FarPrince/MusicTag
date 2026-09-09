#pragma once

#include "FileTableModel.h"
#include "TagSet.h"

#include <QList>
#include <QUndoCommand>
#include <functional>

namespace MusicTag {

/// One undoable tag-field edit across one or more rows (a batch edit from the edit panel is
/// the N>1 case; a single grid-cell edit is N==1). Pure in-memory: redo/undo only swap which
/// TagSet each row's `pending` holds. Mirrors MusicTag.Core.History.FieldEditCommand +
/// CompositeEditCommand.
class FieldEditCommand : public QUndoCommand
{
public:
    struct RowEdit {
        int row;
        TagSet before;
        TagSet after;
    };

    FieldEditCommand(FileTableModel *model, const QString &fieldLabel, QList<RowEdit> edits);

    void undo() override;
    void redo() override;

private:
    FileTableModel *m_model;
    QList<RowEdit> m_edits;
};

/// One undoable album-art edit across the selection. Also pure in-memory until save.
class AlbumArtCommand : public QUndoCommand
{
public:
    struct RowEdit {
        int row;
        FileTableModel::ArtAction beforeAction;
        QByteArray beforeBytes;
        FileTableModel::ArtAction afterAction;
        QByteArray afterBytes;
    };

    AlbumArtCommand(FileTableModel *model, const QString &label, QList<RowEdit> edits);

    void undo() override;
    void redo() override;

private:
    FileTableModel *m_model;
    QList<RowEdit> m_edits;
};

/// A filename rename that has *already* happened on disk (via the helper) by the time this is
/// pushed. redo()/undo() perform the disk move through the supplied callback, which returns
/// the resulting path or an empty string on failure. Mirrors Core.History.RenameCommand:
/// this is the one command whose steps can fail.
class RenameCommand : public QUndoCommand
{
public:
    using RenameFn = std::function<QString(int row, const QString &toName)>;

    RenameCommand(FileTableModel *model, RenameFn fn, int row,
                  const QString &beforeName, const QString &afterName);

    void undo() override;
    void redo() override;

private:
    void applyName(const QString &name);

    FileTableModel *m_model;
    RenameFn m_fn;
    int m_row;
    QString m_before;
    QString m_after;
    bool m_firstRedoDone = false;
};

} // namespace MusicTag
