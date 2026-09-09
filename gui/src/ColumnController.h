#pragma once

#include "FileTableModel.h"

#include <QObject>
#include <QVariantList>

class KRearrangeColumnsProxyModel;

namespace MusicTag {

/// Owns the column subset/order shown by the file list. Wraps FileTableModel in a
/// KRearrangeColumnsProxyModel whose source columns are driven by the per-column
/// "Show…" KConfigXT booleans (FileName is always first). The header context menu toggles
/// them; changes persist immediately. Mirrors the old app's column chooser.
///
/// Column widths and drag-reorder are view-only for now and not persisted — Qt Quick's
/// TableView/HorizontalHeaderView have no state serialisation equivalent to QHeaderView's.
class ColumnController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QAbstractItemModel *model READ model CONSTANT)
    Q_PROPERTY(QVariantList columns READ columns NOTIFY columnsChanged)

public:
    explicit ColumnController(FileTableModel *source, QObject *parent = nullptr);

    QAbstractItemModel *model() const;
    QVariantList columns() const; ///< [{ key, label, visible, alwaysOn }]

    Q_INVOKABLE void setVisible(const QString &settingKey, bool on);

Q_SIGNALS:
    void columnsChanged();

private:
    struct Def {
        FileTableModel::Column column;
        const char *settingKey;
        const char *label;
        bool alwaysOn;
    };
    static const QList<Def> &defs();
    void rebuild();

    KRearrangeColumnsProxyModel *m_proxy;
};

} // namespace MusicTag
