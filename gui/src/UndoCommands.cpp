#include "UndoCommands.h"

#include <KLocalizedString>

namespace MusicTag {

// ---- FieldEditCommand ------------------------------------------------------------------

FieldEditCommand::FieldEditCommand(FileTableModel *model, const QString &fieldLabel, QList<RowEdit> edits)
    : m_model(model)
    , m_edits(std::move(edits))
{
    setText(m_edits.size() == 1
                ? i18nc("@action:inmenu undo step", "Edit %1", fieldLabel)
                : i18ncp("@action:inmenu undo step", "Edit %2 on %1 file", "Edit %2 on %1 files",
                         int(m_edits.size()), fieldLabel));
}

void FieldEditCommand::redo()
{
    for (const auto &e : std::as_const(m_edits))
        m_model->setPendingTagSet(e.row, e.after);
}

void FieldEditCommand::undo()
{
    for (const auto &e : std::as_const(m_edits))
        m_model->setPendingTagSet(e.row, e.before);
}

// ---- AlbumArtCommand -----------------------------------------------------------------

AlbumArtCommand::AlbumArtCommand(FileTableModel *model, const QString &label, QList<RowEdit> edits)
    : m_model(model)
    , m_edits(std::move(edits))
{
    setText(label);
}

void AlbumArtCommand::redo()
{
    for (const auto &e : std::as_const(m_edits))
        m_model->setArtEdit(e.row, e.afterAction, e.afterBytes);
}

void AlbumArtCommand::undo()
{
    for (const auto &e : std::as_const(m_edits))
        m_model->setArtEdit(e.row, e.beforeAction, e.beforeBytes);
}

// ---- RenameCommand -----------------------------------------------------------------

RenameCommand::RenameCommand(FileTableModel *model, RenameFn fn, int row,
                             const QString &beforeName, const QString &afterName)
    : m_model(model)
    , m_fn(std::move(fn))
    , m_row(row)
    , m_before(beforeName)
    , m_after(afterName)
{
    setText(i18nc("@action:inmenu undo step", "Rename %1 to %2", beforeName, afterName));
}

void RenameCommand::applyName(const QString &name)
{
    const QString newPath = m_fn(m_row, name);
    if (newPath.isEmpty()) {
        setObsolete(true); // the disk move failed; drop this command from the stack
        return;
    }
    m_model->applyRename(m_row, name, newPath);
}

void RenameCommand::redo()
{
    // The first redo() runs when the command is pushed. The disk rename was already done by
    // Application before constructing this command, so skip re-doing it that once.
    if (!m_firstRedoDone) {
        m_firstRedoDone = true;
        return;
    }
    applyName(m_after);
}

void RenameCommand::undo()
{
    applyName(m_before);
}

} // namespace MusicTag
