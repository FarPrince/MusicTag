#include "ColumnController.h"

#include "musictagsettings.h"

#include <KLocalizedString>
#include <KRearrangeColumnsProxyModel>

#include <QSortFilterProxyModel>
#include <QTimer>

#include <algorithm>

namespace MusicTag {

const QList<ColumnController::Def> &ColumnController::defs()
{
    using C = FileTableModel;
    static const QList<Def> d = {
        {C::FileNameCol, "", QT_TR_NOOP("File Name"), true},
        {C::TitleCol, "ShowTitle", QT_TR_NOOP("Title"), false},
        {C::ArtistCol, "ShowArtist", QT_TR_NOOP("Artist"), false},
        {C::AlbumCol, "ShowAlbum", QT_TR_NOOP("Album"), false},
        {C::TrackNumberCol, "ShowTrackNumber", QT_TR_NOOP("Track"), false},
        {C::YearCol, "ShowYear", QT_TR_NOOP("Year"), false},
        {C::DurationCol, "ShowDuration", QT_TR_NOOP("Length"), false},
        {C::AlbumArtistCol, "ShowAlbumArtist", QT_TR_NOOP("Album Artist"), false},
        {C::GenreCol, "ShowGenre", QT_TR_NOOP("Genre"), false},
        {C::ComposerCol, "ShowComposer", QT_TR_NOOP("Composer"), false},
        {C::CommentCol, "ShowComment", QT_TR_NOOP("Comment"), false},
        {C::DiscNumberCol, "ShowDiscNumber", QT_TR_NOOP("Disc"), false},
        {C::CodecCol, "ShowCodec", QT_TR_NOOP("Codec"), false},
        {C::BitrateCol, "ShowBitrate", QT_TR_NOOP("Bitrate"), false},
        {C::SampleRateCol, "ShowSampleRate", QT_TR_NOOP("Sample Rate"), false},
        {C::ChannelsCol, "ShowChannels", QT_TR_NOOP("Channels"), false},
        {C::FileSizeCol, "ShowFileSize", QT_TR_NOOP("Size"), false},
        {C::TagFormatsCol, "ShowTagFormats", QT_TR_NOOP("Tag Formats"), false},
        {C::ModifiedCol, "ShowModified", QT_TR_NOOP("Modified"), false},
    };
    return d;
}

FileTableModel::Column ColumnController::columnForKey(const QString &key)
{
    for (const auto &d : defs())
        if (key == QLatin1String(d.settingKey))
            return d.column;
    return FileTableModel::FileNameCol;
}

ColumnController::ColumnController(FileTableModel *source, QObject *parent)
    : QObject(parent)
    , m_sortProxy(new QSortFilterProxyModel(this))
    , m_proxy(new KRearrangeColumnsProxyModel(this))
{
    m_sortProxy->setSourceModel(source);
    m_sortProxy->setSortRole(FileTableModel::SortRole);
    m_sortProxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    m_sortProxy->setSortLocaleAware(true);
    // Sorting is driven manually (see applySort / endCellEdit), not dynamically: a dynamic
    // re-sort mid-keystroke yanks the edited row out from under the open editor and crashes
    // TableView's edit machinery.
    m_sortProxy->setDynamicSortFilter(false);
    m_proxy->setSourceModel(m_sortProxy);

    loadOrder();
    m_sortSourceColumn = MusicTagSettings::sortColumn();
    m_sortOrder = MusicTagSettings::sortOrder() == 1 ? 1 : 0;
    rebuild();
    applySort();

    // Re-sort on model edits: immediately for external changes (undo, normalise, save
    // fold-in), but deferred until the editor closes while a cell is being edited.
    connect(source, &QAbstractItemModel::dataChanged, this, [this] {
        if (m_sortSourceColumn < 0)
            return;
        if (m_editing) {
            m_sortDirty = true;
            return;
        }
        if (m_sortDirty) // a re-sort for this batch of synchronous edits is already scheduled
            return;
        // A single logical edit can emit many dataChanged signals synchronously (a multi-row
        // undo/redo, normalizeSeparators() across the whole folder): coalesce them into one
        // re-sort after the current call stack unwinds instead of one per signal.
        m_sortDirty = true;
        QTimer::singleShot(0, this, [this] {
            m_sortDirty = false;
            applySort();
        });
    });
}

QAbstractItemModel *ColumnController::model() const
{
    return m_proxy;
}

static bool settingOn(const QString &key)
{
    if (key.isEmpty())
        return true;
    auto *item = MusicTagSettings::self()->findItem(key);
    return item && item->property().toBool();
}

void ColumnController::loadOrder()
{
    QStringList known;
    for (const auto &d : defs())
        if (d.settingKey && *d.settingKey)
            known << QString::fromLatin1(d.settingKey);

    m_order.clear();
    for (const QString &k : MusicTagSettings::columnOrder())
        if (known.contains(k) && !m_order.contains(k))
            m_order << k;
    for (const QString &k : known) // append keys the saved list didn't mention
        if (!m_order.contains(k))
            m_order << k;
}

void ColumnController::rebuild()
{
    QList<int> cols;
    cols << int(FileTableModel::FileNameCol); // always first
    for (const QString &key : std::as_const(m_order))
        if (settingOn(key))
            cols << int(columnForKey(key));
    m_proxy->setSourceColumns(cols);
    Q_EMIT columnsChanged();
    Q_EMIT sortChanged(); // the sorted column's visible index may have shifted
}

QStringList ColumnController::visibleKeys() const
{
    QStringList v{QString()}; // index 0 == File Name
    for (const QString &key : m_order)
        if (settingOn(key))
            v << key;
    return v;
}

QVariantList ColumnController::columns() const
{
    QVariantList out;
    for (const auto &d : defs()) {
        const QString key = QString::fromLatin1(d.settingKey);
        out.append(QVariantMap{
            {QStringLiteral("key"), key},
            {QStringLiteral("label"), i18n(d.label)},
            {QStringLiteral("visible"), settingOn(key)},
            {QStringLiteral("alwaysOn"), d.alwaysOn},
        });
    }
    return out;
}

void ColumnController::setVisible(const QString &settingKey, bool on)
{
    if (settingKey.isEmpty())
        return;
    auto *item = MusicTagSettings::self()->findItem(settingKey);
    if (!item)
        return;
    item->setProperty(on);
    MusicTagSettings::self()->save();
    rebuild();
}

void ColumnController::toggleSort(int visibleColumn)
{
    const int src = m_proxy->sourceColumnForProxyColumn(visibleColumn);
    if (src < 0)
        return;

    if (m_sortSourceColumn != src) {
        m_sortSourceColumn = src;
        m_sortOrder = 0;
    } else if (m_sortOrder == 0) {
        m_sortOrder = 1;
    } else {
        m_sortSourceColumn = -1; // third click: back to natural scan order
        m_sortOrder = 0;
    }

    // Same rule as the dataChanged handler below: never re-sort out from under an open editor.
    if (m_editing)
        m_sortDirty = true;
    else
        applySort();
    MusicTagSettings::setSortColumn(m_sortSourceColumn);
    MusicTagSettings::setSortOrder(m_sortOrder);
    MusicTagSettings::self()->save();
    Q_EMIT sortChanged();
}

void ColumnController::applySort()
{
    if (m_sortSourceColumn < 0)
        m_sortProxy->sort(-1);
    else
        m_sortProxy->sort(m_sortSourceColumn, m_sortOrder == 1 ? Qt::DescendingOrder : Qt::AscendingOrder);
}

int ColumnController::sortColumn() const
{
    if (m_sortSourceColumn < 0)
        return -1;
    return m_proxy->proxyColumnForSourceColumn(m_sortSourceColumn); // -1 if that column is hidden
}

void ColumnController::moveColumn(int fromVisible, int toVisible)
{
    QStringList vis = visibleKeys();
    if (fromVisible <= 0 || fromVisible >= vis.size())
        return; // 0 is File Name, pinned
    const int to = std::clamp(toVisible, 1, int(vis.size()) - 1);
    if (to == fromVisible)
        return;

    vis.move(fromVisible, to);
    vis.removeAll(QString()); // drop the File Name sentinel

    // Fold the new visible order back into m_order, leaving hidden keys where they sit.
    QStringList newOrder;
    int vi = 0;
    for (const QString &k : std::as_const(m_order)) {
        if (settingOn(k) && vi < vis.size())
            newOrder << vis.at(vi++);
        else
            newOrder << k;
    }
    m_order = newOrder;
    MusicTagSettings::setColumnOrder(m_order);
    MusicTagSettings::self()->save();
    rebuild();
}

int ColumnController::sourceColumnAt(int visibleColumn) const
{
    return m_proxy->sourceColumnForProxyColumn(visibleColumn);
}

int ColumnController::sourceRowForProxyRow(int proxyRow) const
{
    const QModelIndex proxyIdx = m_proxy->index(proxyRow, 0);
    const QModelIndex sourceIdx = m_sortProxy->mapToSource(m_proxy->mapToSource(proxyIdx));
    return sourceIdx.row();
}

QString ColumnController::columnWidthsJson() const
{
    return MusicTagSettings::columnState();
}

void ColumnController::setColumnWidthsJson(const QString &json)
{
    if (json == MusicTagSettings::columnState())
        return;
    MusicTagSettings::setColumnState(json);
    MusicTagSettings::self()->save();
}

void ColumnController::beginCellEdit()
{
    m_editing = true;
}

void ColumnController::endCellEdit()
{
    if (!m_editing)
        return;
    m_editing = false;
    // The editor may still be tearing down (Tab / Enter to the next cell). Re-sort on the
    // next event-loop tick, and only if another editor has not opened in the meantime.
    QTimer::singleShot(0, this, [this] {
        if (!m_editing && m_sortDirty && m_sortSourceColumn >= 0) {
            m_sortDirty = false;
            applySort();
        }
    });
}

} // namespace MusicTag
