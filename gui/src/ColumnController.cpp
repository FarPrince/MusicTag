#include "ColumnController.h"

#include "musictagsettings.h"

#include <KLocalizedString>
#include <KRearrangeColumnsProxyModel>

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

ColumnController::ColumnController(FileTableModel *source, QObject *parent)
    : QObject(parent)
    , m_proxy(new KRearrangeColumnsProxyModel(this))
{
    m_proxy->setSourceModel(source);
    rebuild();
}

QAbstractItemModel *ColumnController::model() const
{
    return m_proxy;
}

static bool settingOn(const char *key)
{
    if (!key || !*key)
        return true;
    auto *item = MusicTagSettings::self()->findItem(QLatin1String(key));
    return item && item->property().toBool();
}

void ColumnController::rebuild()
{
    QList<int> cols;
    for (const auto &d : defs())
        if (d.alwaysOn || settingOn(d.settingKey))
            cols << int(d.column);
    m_proxy->setSourceColumns(cols);
    Q_EMIT columnsChanged();
}

QVariantList ColumnController::columns() const
{
    QVariantList out;
    for (const auto &d : defs()) {
        out.append(QVariantMap{
            {QStringLiteral("key"), QString::fromLatin1(d.settingKey)},
            {QStringLiteral("label"), i18n(d.label)},
            {QStringLiteral("visible"), d.alwaysOn || settingOn(d.settingKey)},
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

} // namespace MusicTag
