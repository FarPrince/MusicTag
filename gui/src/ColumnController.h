#pragma once

#include "FileTableModel.h"

#include <QObject>
#include <QStringList>
#include <QVariantList>

class KRearrangeColumnsProxyModel;
class QSortFilterProxyModel;

namespace MusicTag {

/// Owns the file list's proxy chain and everything about its columns:
///
///   FileTableModel → QSortFilterProxyModel (row sort) → KRearrangeColumnsProxyModel
///   (visible subset + display order) → the model QML binds to.
///
/// Show/hide is driven by the per-column "Show…" KConfigXT booleans; display order by the
/// `ColumnOrder` key (a list of those same keys, File Name always first); sort by
/// `SortColumn`/`SortOrder`. All three persist immediately. The header handles the UI:
/// left-click a heading to cycle its sort (ascending → descending → unsorted), right-click
/// for the show/hide menu and Move Left / Move Right, drag a heading to reorder.
class ColumnController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QAbstractItemModel *model READ model CONSTANT)
    Q_PROPERTY(QVariantList columns READ columns NOTIFY columnsChanged)
    /// Visible column index currently sorted on, or -1 when unsorted or the sorted column
    /// is hidden. For the header's sort indicator.
    Q_PROPERTY(int sortColumn READ sortColumn NOTIFY sortChanged)
    Q_PROPERTY(int sortOrder READ sortOrder NOTIFY sortChanged) ///< 0 ascending, 1 descending

public:
    explicit ColumnController(FileTableModel *source, QObject *parent = nullptr);

    QAbstractItemModel *model() const;
    QVariantList columns() const; ///< [{ key, label, visible, alwaysOn }], canonical order

    int sortColumn() const;
    int sortOrder() const { return m_sortOrder; }

    Q_INVOKABLE void setVisible(const QString &settingKey, bool on);
    /// Cycle the sort on the given visible column: unsorted → ascending → descending →
    /// unsorted. Persists.
    Q_INVOKABLE void toggleSort(int visibleColumn);
    /// Move the column at visible index `fromVisible` to visible index `toVisible`
    /// (both 0-based, index 0 = File Name and is pinned). Persists.
    Q_INVOKABLE void moveColumn(int fromVisible, int toVisible);
    /// FileTableModel column index behind a visible column, for width bookkeeping.
    Q_INVOKABLE int sourceColumnAt(int visibleColumn) const;
    /// FileTableModel row behind a row index into model() (what QML's selection operates on),
    /// i.e. maps through the sort proxy back to the unsorted source row.
    int sourceRowForProxyRow(int proxyRow) const;

    Q_INVOKABLE QString columnWidthsJson() const;
    Q_INVOKABLE void setColumnWidthsJson(const QString &json);

    /// The grid writes the model on every keystroke. Sorting is applied manually (not
    /// dynamically) so a row never re-sorts out from under an open editor: the grid brackets
    /// an edit with beginCellEdit()/endCellEdit(), and any edit made in between is re-sorted
    /// once, after the editor has closed.
    Q_INVOKABLE void beginCellEdit();
    Q_INVOKABLE void endCellEdit();

Q_SIGNALS:
    void columnsChanged();
    void sortChanged();

private:
    struct Def {
        FileTableModel::Column column;
        const char *settingKey;
        const char *label;
        bool alwaysOn;
    };
    static const QList<Def> &defs();
    static FileTableModel::Column columnForKey(const QString &key);

    void loadOrder();
    void rebuild();
    void applySort();
    QStringList visibleKeys() const; ///< index 0 == QString() (File Name), then visible keys in order

    QSortFilterProxyModel *m_sortProxy;
    KRearrangeColumnsProxyModel *m_proxy;
    QStringList m_order;         ///< every toggleable key, in display order
    int m_sortSourceColumn = -1; ///< FileTableModel column, -1 = unsorted
    int m_sortOrder = 0;
    bool m_editing = false;      ///< a cell editor is currently open
    bool m_sortDirty = false;    ///< an edit landed while m_editing; re-sort once it closes
};

} // namespace MusicTag
