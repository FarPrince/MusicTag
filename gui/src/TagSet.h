#pragma once

#include <QJsonObject>
#include <QString>
#include <array>
#include <optional>

namespace MusicTag {

/// The 10 user-editable tag fields, mirroring MusicTag.Core's TagFieldSet and the JSON-RPC
/// `Tag` shape (see core-host/PROTOCOL.md). An empty QString and a missing int both mean
/// "not set"; on write that clears the tag on disk.
struct TagSet {
    QString title;
    QString album;
    QString artist;
    QString albumArtist;
    QString comment;
    QString composer;
    QString genre;
    std::optional<int> year;
    std::optional<int> trackNumber;
    std::optional<int> discNumber;

    bool operator==(const TagSet &) const = default;

    static TagSet fromJson(const QJsonObject &o);
    QJsonObject toJson() const;
};

/// Read-only technical metadata (JSON-RPC `AudioInfo`).
struct AudioInfo {
    QString codec;
    int bitrateKbps = 0;
    int sampleRateHz = 0;
    int channels = 0;
    qint64 durationMs = 0;
    qint64 fileSizeBytes = 0;
    bool isVbr = false;
    QString tagFormatsPresent;
    QString fileModifiedUtc;

    static AudioInfo fromJson(const QJsonObject &o);
};

} // namespace MusicTag
