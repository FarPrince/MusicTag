#include "FileTableModel.h"

#include <QLocale>
#include <QTime>

namespace MusicTag {

namespace {
QString durationLabel(qint64 ms)
{
    const qint64 totalSec = ms / 1000;
    const int h = int(totalSec / 3600);
    const int m = int((totalSec % 3600) / 60);
    const int s = int(totalSec % 60);
    return h > 0 ? QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(s, 2, 10, QLatin1Char('0'))
                 : QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QLatin1Char('0'));
}

QString sizeLabel(qint64 bytes)
{
    constexpr double kb = 1024.0;
    constexpr double mb = kb * 1024.0;
    return bytes >= mb ? QStringLiteral("%1 MB").arg(bytes / mb, 0, 'f', 1)
                       : QStringLiteral("%1 KB").arg(bytes / kb, 0, 'f', 1);
}

QString channelsLabel(int c)
{
    switch (c) {
    case 1: return QStringLiteral("Mono");
    case 2: return QStringLiteral("Stereo");
    case 0: return QStringLiteral("Unknown");
    default: return QStringLiteral("%1ch").arg(c);
    }
}
} // namespace

FileTableModel::FileTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int FileTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

int FileTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(ColumnCount);
}

bool FileTableModel::isTagColumn(Column c)
{
    switch (c) {
    case TitleCol:
    case ArtistCol:
    case AlbumCol:
    case TrackNumberCol:
    case YearCol:
    case AlbumArtistCol:
    case GenreCol:
    case ComposerCol:
    case CommentCol:
    case DiscNumberCol:
        return true;
    default:
        return false;
    }
}

FileTableModel::Column FileTableModel::tagColumnForField(const QString &field)
{
    static const QHash<QString, Column> map{
        {QStringLiteral("Title"), TitleCol},       {QStringLiteral("Artist"), ArtistCol},
        {QStringLiteral("Album"), AlbumCol},       {QStringLiteral("TrackNumber"), TrackNumberCol},
        {QStringLiteral("Year"), YearCol},         {QStringLiteral("AlbumArtist"), AlbumArtistCol},
        {QStringLiteral("Genre"), GenreCol},       {QStringLiteral("Composer"), ComposerCol},
        {QStringLiteral("Comment"), CommentCol},   {QStringLiteral("DiscNumber"), DiscNumberCol},
    };
    return map.value(field, ColumnCount);
}

QString FileTableModel::fieldForTagColumn(Column c)
{
    switch (c) {
    case TitleCol: return QStringLiteral("Title");
    case ArtistCol: return QStringLiteral("Artist");
    case AlbumCol: return QStringLiteral("Album");
    case TrackNumberCol: return QStringLiteral("TrackNumber");
    case YearCol: return QStringLiteral("Year");
    case AlbumArtistCol: return QStringLiteral("AlbumArtist");
    case GenreCol: return QStringLiteral("Genre");
    case ComposerCol: return QStringLiteral("Composer");
    case CommentCol: return QStringLiteral("Comment");
    case DiscNumberCol: return QStringLiteral("DiscNumber");
    default: return {};
    }
}

QVariant FileTableModel::tagValue(const TagSet &t, Column c)
{
    switch (c) {
    case TitleCol: return t.title;
    case ArtistCol: return t.artist;
    case AlbumCol: return t.album;
    case AlbumArtistCol: return t.albumArtist;
    case GenreCol: return t.genre;
    case ComposerCol: return t.composer;
    case CommentCol: return t.comment;
    case TrackNumberCol: return t.trackNumber ? QVariant(*t.trackNumber) : QVariant();
    case YearCol: return t.year ? QVariant(*t.year) : QVariant();
    case DiscNumberCol: return t.discNumber ? QVariant(*t.discNumber) : QVariant();
    default: return {};
    }
}

QVariant FileTableModel::displayForColumn(const Row &r, Column c) const
{
    switch (c) {
    case FileNameCol: return r.fileName;
    case DurationCol: return durationLabel(r.audio.durationMs);
    case CodecCol: return r.audio.codec;
    case BitrateCol: return QStringLiteral("%1 kbps").arg(r.audio.bitrateKbps);
    case SampleRateCol: return QStringLiteral("%1 Hz").arg(QLocale().toString(r.audio.sampleRateHz));
    case ChannelsCol: return channelsLabel(r.audio.channels);
    case FileSizeCol: return sizeLabel(r.audio.fileSizeBytes);
    case TagFormatsCol: return r.audio.tagFormatsPresent.isEmpty() ? QStringLiteral("None") : r.audio.tagFormatsPresent;
    case ModifiedCol: return r.audio.fileModifiedUtc;
    default:
        break;
    }
    if (isTagColumn(c)) {
        const QVariant v = tagValue(r.pending, c);
        return v; // may be an empty string / invalid int -> blank cell
    }
    return {};
}

QVariant FileTableModel::sortKeyForColumn(const Row &r, Column c)
{
    switch (c) {
    case FileNameCol: return r.fileName;
    case DurationCol: return r.audio.durationMs;
    case CodecCol: return r.audio.codec;
    case BitrateCol: return r.audio.bitrateKbps;
    case SampleRateCol: return r.audio.sampleRateHz;
    case ChannelsCol: return r.audio.channels;
    case FileSizeCol: return r.audio.fileSizeBytes;
    case TagFormatsCol: return r.audio.tagFormatsPresent;
    case ModifiedCol: return r.audio.fileModifiedUtc; // ISO-8601 -> lexical order is chronological
    default:
        break;
    }
    // Tag columns: tagValue returns an int for Track/Year/Disc and a string otherwise,
    // so QSortFilterProxyModel compares them numerically / locale-aware respectively.
    if (isTagColumn(c))
        return tagValue(r.pending, c);
    return {};
}

bool FileTableModel::fieldDirty(const Row &r, Column c) const
{
    if (!isTagColumn(c))
        return false;
    return tagValue(r.pending, c) != tagValue(r.original, c);
}

QVariant FileTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const Row &r = m_rows.at(index.row());
    const Column c = Column(index.column());

    switch (role) {
    case Qt::DisplayRole:
    case Qt::EditRole:
        return displayForColumn(r, c);
    case PathRole:
        return r.path;
    case RowDirtyRole:
        return r.dirty();
    case FieldDirtyRole:
        return fieldDirty(r, c);
    case EditableRole:
        return c == FileNameCol || isTagColumn(c);
    case SortRole:
        return sortKeyForColumn(r, c);
    case HasArtRole:
        return r.artAction == ArtAction::Replaced
            || (r.artAction == ArtAction::Unchanged /* unknown until readFile; UI refines */);
    default:
        return {};
    }
}

QVariant FileTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
        return {};
    static const char *labels[ColumnCount] = {
        "File Name", "Title", "Artist", "Album", "Track", "Year", "Length",
        "Album Artist", "Genre", "Composer", "Comment", "Disc",
        "Codec", "Bitrate", "Sample Rate", "Channels", "Size", "Tag Formats", "Modified"};
    return QString::fromLatin1(labels[section]);
}

Qt::ItemFlags FileTableModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags f = Qt::ItemIsSelectable | Qt::ItemIsEnabled;
    const Column c = Column(index.column());
    if (c == FileNameCol || isTagColumn(c))
        f |= Qt::ItemIsEditable;
    return f;
}

bool FileTableModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || (role != Qt::EditRole && role != Qt::DisplayRole))
        return false;
    const int row = index.row();
    const Column c = Column(index.column());

    if (c == FileNameCol) {
        if (onRenameRequested)
            onRenameRequested(row, value.toString());
        return true;
    }
    if (isTagColumn(c)) {
        if (onFieldEdit)
            onFieldEdit(row, c, value);
        return true;
    }
    return false;
}

QHash<int, QByteArray> FileTableModel::roleNames() const
{
    QHash<int, QByteArray> r = QAbstractTableModel::roleNames();
    r[PathRole] = "path";
    r[RowDirtyRole] = "rowDirty";
    r[FieldDirtyRole] = "fieldDirty";
    r[HasArtRole] = "hasArt";
    r[EditableRole] = "editable";
    return r;
}

void FileTableModel::setRows(QList<Row> rows)
{
    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
    Q_EMIT rowCountChanged();
}

void FileTableModel::clearRows()
{
    beginResetModel();
    m_rows.clear();
    endResetModel();
    Q_EMIT rowCountChanged();
}

int FileTableModel::rowForPath(const QString &path) const
{
    for (int i = 0; i < m_rows.size(); ++i)
        if (m_rows.at(i).path == path)
            return i;
    return -1;
}

void FileTableModel::emitRowChanged(int row, const QList<int> &roles)
{
    if (row < 0 || row >= m_rows.size())
        return;
    for (int c = 0; c < ColumnCount; ++c)
        Q_EMIT dataChanged(index(row, c), index(row, c), roles);
}

void FileTableModel::setPendingTag(int row, Column column, const QVariant &value)
{
    if (row < 0 || row >= m_rows.size() || !isTagColumn(column))
        return;
    TagSet &t = m_rows[row].pending;
    switch (column) {
    case TitleCol: t.title = value.toString(); break;
    case ArtistCol: t.artist = value.toString(); break;
    case AlbumCol: t.album = value.toString(); break;
    case AlbumArtistCol: t.albumArtist = value.toString(); break;
    case GenreCol: t.genre = value.toString(); break;
    case ComposerCol: t.composer = value.toString(); break;
    case CommentCol: t.comment = value.toString(); break;
    case TrackNumberCol:
        t.trackNumber = value.isValid() && value.toInt() != 0 ? std::optional<int>(value.toInt()) : std::nullopt;
        break;
    case YearCol:
        t.year = value.isValid() && value.toInt() != 0 ? std::optional<int>(value.toInt()) : std::nullopt;
        break;
    case DiscNumberCol:
        t.discNumber = value.isValid() && value.toInt() != 0 ? std::optional<int>(value.toInt()) : std::nullopt;
        break;
    default:
        break;
    }
    emitRowChanged(row);
    Q_EMIT rowDirtyChanged(row);
}

void FileTableModel::setPendingTagSet(int row, const TagSet &tags)
{
    if (row < 0 || row >= m_rows.size())
        return;
    m_rows[row].pending = tags;
    emitRowChanged(row);
    Q_EMIT rowDirtyChanged(row);
}

void FileTableModel::setArtEdit(int row, ArtAction action, const QByteArray &bytes)
{
    if (row < 0 || row >= m_rows.size())
        return;
    m_rows[row].artAction = action;
    m_rows[row].artBytes = action == ArtAction::Replaced ? bytes : QByteArray();
    emitRowChanged(row, {RowDirtyRole, HasArtRole});
    Q_EMIT rowDirtyChanged(row);
}

void FileTableModel::applyRename(int row, const QString &newFileName, const QString &newPath)
{
    if (row < 0 || row >= m_rows.size())
        return;
    m_rows[row].fileName = newFileName;
    m_rows[row].path = newPath;
    Q_EMIT dataChanged(index(row, FileNameCol), index(row, FileNameCol));
}

void FileTableModel::markSaved(int row)
{
    if (row < 0 || row >= m_rows.size())
        return;
    m_rows[row].original = m_rows[row].pending;
    m_rows[row].artAction = ArtAction::Unchanged;
    m_rows[row].artBytes.clear();
    emitRowChanged(row, {RowDirtyRole, FieldDirtyRole});
    Q_EMIT rowDirtyChanged(row);
}

} // namespace MusicTag
