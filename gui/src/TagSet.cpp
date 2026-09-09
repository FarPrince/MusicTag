#include "TagSet.h"

#include <QJsonValue>

namespace MusicTag {

namespace {
QString str(const QJsonObject &o, const char *key)
{
    const QJsonValue v = o.value(QLatin1String(key));
    return v.isString() ? v.toString() : QString();
}

std::optional<int> optInt(const QJsonObject &o, const char *key)
{
    const QJsonValue v = o.value(QLatin1String(key));
    if (!v.isDouble())
        return std::nullopt;
    const int n = v.toInt();
    // Core/ATL reports unset numeric tags as 0; treat that as "not set" to match the
    // previous app's behaviour (Year/Track#/Disc# blank rather than a literal 0).
    return n == 0 ? std::nullopt : std::optional<int>(n);
}

void putStr(QJsonObject &o, const char *key, const QString &s)
{
    o.insert(QLatin1String(key), s.isEmpty() ? QJsonValue() : QJsonValue(s));
}

void putInt(QJsonObject &o, const char *key, std::optional<int> n)
{
    o.insert(QLatin1String(key), n ? QJsonValue(*n) : QJsonValue());
}
} // namespace

TagSet TagSet::fromJson(const QJsonObject &o)
{
    TagSet t;
    t.title = str(o, "title");
    t.album = str(o, "album");
    t.artist = str(o, "artist");
    t.albumArtist = str(o, "albumArtist");
    t.comment = str(o, "comment");
    t.composer = str(o, "composer");
    t.genre = str(o, "genre");
    t.year = optInt(o, "year");
    t.trackNumber = optInt(o, "trackNumber");
    t.discNumber = optInt(o, "discNumber");
    return t;
}

QJsonObject TagSet::toJson() const
{
    QJsonObject o;
    putStr(o, "title", title);
    putStr(o, "album", album);
    putStr(o, "artist", artist);
    putStr(o, "albumArtist", albumArtist);
    putStr(o, "comment", comment);
    putStr(o, "composer", composer);
    putStr(o, "genre", genre);
    putInt(o, "year", year);
    putInt(o, "trackNumber", trackNumber);
    putInt(o, "discNumber", discNumber);
    return o;
}

AudioInfo AudioInfo::fromJson(const QJsonObject &o)
{
    AudioInfo a;
    a.codec = o.value(QLatin1String("codec")).toString();
    a.bitrateKbps = o.value(QLatin1String("bitrateKbps")).toInt();
    a.sampleRateHz = o.value(QLatin1String("sampleRateHz")).toInt();
    a.channels = o.value(QLatin1String("channels")).toInt();
    a.durationMs = static_cast<qint64>(o.value(QLatin1String("durationMs")).toDouble());
    a.fileSizeBytes = static_cast<qint64>(o.value(QLatin1String("fileSizeBytes")).toDouble());
    a.isVbr = o.value(QLatin1String("isVbr")).toBool();
    a.tagFormatsPresent = o.value(QLatin1String("tagFormatsPresent")).toString();
    a.fileModifiedUtc = o.value(QLatin1String("fileModifiedUtc")).toString();
    return a;
}

} // namespace MusicTag
