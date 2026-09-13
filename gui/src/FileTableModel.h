#pragma once

#include "TagSet.h"

#include <QAbstractTableModel>
#include <QList>
#include <functional>

namespace MusicTag {

/// The working set: one row per open audio file, holding its on-disk baseline tags
/// (`original`) and the in-memory pending edits (`pending`). Filename edits are applied
/// immediately (they hit disk right away, like the previous app); tag edits stay pending
/// until an auto-save. Album-art edits are tracked per row as an action + optional bytes.
class FileTableModel : public QAbstractTableModel
{
    Q_OBJECT
    Q_PROPERTY(int rowCount READ rowCount NOTIFY rowCountChanged)

public:
    enum Column {
        FileNameCol = 0,
        TitleCol,
        ArtistCol,
        AlbumCol,
        TrackNumberCol,
        YearCol,
        DurationCol,
        AlbumArtistCol,
        GenreCol,
        ComposerCol,
        CommentCol,
        DiscNumberCol,
        CodecCol,
        BitrateCol,
        SampleRateCol,
        ChannelsCol,
        FileSizeCol,
        TagFormatsCol,
        ModifiedCol,
        ColumnCount
    };
    Q_ENUM(Column)

    enum Roles {
        PathRole = Qt::UserRole + 1,
        RowDirtyRole,      ///< bool: any field on this row differs from its baseline
        FieldDirtyRole,    ///< bool: this specific cell differs from its baseline
        HasArtRole,        ///< bool: row currently has (or would have) embedded art
        EditableRole,      ///< bool: this cell can be edited inline (filename or a tag field)
        SortRole,          ///< raw typed value for the cell, so numeric columns sort as numbers
    };

    enum class ArtAction { Unchanged, Removed, Replaced };

    struct Row {
        QString path;
        QString fileName;
        TagSet original;
        TagSet pending;
        AudioInfo audio;
        ArtAction artAction = ArtAction::Unchanged;
        QByteArray artBytes; ///< only meaningful when artAction == Replaced

        bool tagsDirty() const { return pending != original; }
        bool dirty() const { return tagsDirty() || artAction != ArtAction::Unchanged; }
    };

    explicit FileTableModel(QObject *parent = nullptr);

    // QAbstractTableModel
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    QHash<int, QByteArray> roleNames() const override;

    void setRows(QList<Row> rows);
    void clearRows();
    const Row &row(int i) const { return m_rows.at(i); }
    int rowForPath(const QString &path) const;

    /// Applies a committed tag value without going through the edit hooks (used by undo
    /// commands and by save-completion). Emits dataChanged for the row.
    void setPendingTag(int row, Column column, const QVariant &value);
    void setPendingTagSet(int row, const TagSet &tags);
    void setArtEdit(int row, ArtAction action, const QByteArray &bytes = {});
    void applyRename(int row, const QString &newFileName, const QString &newPath);
    /// After a successful save: fold pending into the baseline.
    void markSaved(int row);

    /// Whether a column holds an editable tag field (vs. filename or read-only tech info).
    static bool isTagColumn(Column c);
    static Column tagColumnForField(const QString &field);
    static QString fieldForTagColumn(Column c);

    // Hooks set by Application to route user edits through the undo stack / disk rename.
    std::function<void(int row, Column column, const QVariant &newValue)> onFieldEdit;
    std::function<void(int row, const QString &newFileName)> onRenameRequested;

Q_SIGNALS:
    void rowDirtyChanged(int row);
    void rowCountChanged();

private:
    QVariant displayForColumn(const Row &r, Column c) const;
    static QVariant sortKeyForColumn(const Row &r, Column c);
    static QVariant tagValue(const TagSet &t, Column c);
    bool fieldDirty(const Row &r, Column c) const;
    /// Emit dataChanged one cell at a time across the whole row. A single wide
    /// `dataChanged(row,0 .. row,ColumnCount-1)` gets mangled into an invalid range by
    /// KRearrangeColumnsProxyModel when some of those columns are hidden.
    void emitRowChanged(int row, const QList<int> &roles = {});

    QList<Row> m_rows;
};

} // namespace MusicTag
