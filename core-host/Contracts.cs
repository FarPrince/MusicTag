using MusicTag.Core.Models;

namespace MusicTag.CoreHost;

// Wire DTOs for the JSON-RPC surface plus the mappings to/from the MusicTag.Core models.
// Serialized with a camelCase naming policy (see JsonRpcEndpoint), so BitrateKbps goes on
// the wire as bitrateKbps. Kept deliberately flat and primitive so the C++/Qt front-end can
// mirror them with plain structs. See PROTOCOL.md.

// ---- Shared value shapes -----------------------------------------------------------------

/// <summary>The 10 user-editable tag fields. Every field is nullable; a JSON <c>null</c>
/// (or an omitted key) means "not set" and, on write, clears that tag on disk (Core coerces
/// null string fields to empty so a cleared field is actually erased).</summary>
public sealed record TagDto(
    string? Title,
    string? Album,
    string? Artist,
    string? AlbumArtist,
    string? Comment,
    string? Composer,
    string? Genre,
    int? Year,
    int? TrackNumber,
    int? DiscNumber)
{
    public static TagDto From(TagFieldSet f) => new(
        f.Title, f.Album, f.Artist, f.AlbumArtist, f.Comment,
        f.Composer, f.Genre, f.Year, f.TrackNumber, f.DiscNumber);

    public TagFieldSet ToModel() => new()
    {
        Title = Title,
        Album = Album,
        Artist = Artist,
        AlbumArtist = AlbumArtist,
        Comment = Comment,
        Composer = Composer,
        Genre = Genre,
        Year = Year,
        TrackNumber = TrackNumber,
        DiscNumber = DiscNumber,
    };
}

/// <summary>Read-only technical metadata. <c>durationMs</c> is milliseconds;
/// <c>fileModifiedUtc</c> is an ISO-8601 UTC string.</summary>
public sealed record AudioInfoDto(
    string Codec,
    int BitrateKbps,
    int SampleRateHz,
    int Channels,
    long DurationMs,
    long FileSizeBytes,
    bool IsVbr,
    string TagFormatsPresent,
    string FileModifiedUtc)
{
    public static AudioInfoDto From(ExtendedAudioInfo a) => new(
        a.Codec,
        a.BitrateKbps,
        a.SampleRateHz,
        a.Channels,
        (long)a.Duration.TotalMilliseconds,
        a.FileSizeBytes,
        a.IsVbr,
        a.TagFormatsPresent,
        a.FileModifiedUtc.ToString("o"));
}

/// <summary>One embedded picture. <c>dataBase64</c> is the raw image bytes, base64-encoded;
/// <c>mime</c> is sniffed from the magic bytes ("image/jpeg", "image/png", ...).</summary>
public sealed record ArtDto(string Mime, string DataBase64);

/// <summary>An album-art edit to apply on write. <c>action</c> is
/// "unchanged" | "removed" | "replaced". <c>dataBase64</c> is required iff "replaced".</summary>
public sealed record AlbumArtEditDto(string Action, string? DataBase64)
{
    public AlbumArtEdit ToModel() => Action?.ToLowerInvariant() switch
    {
        null or "unchanged" => AlbumArtEdit.Unchanged,
        "removed" => new AlbumArtEdit(AlbumArtAction.Removed, null),
        "replaced" => new AlbumArtEdit(
            AlbumArtAction.Replaced,
            Convert.FromBase64String(DataBase64 ?? throw new Rpc.RpcException(
                "invalid-params", "albumArt.action 'replaced' requires dataBase64"))),
        _ => throw new Rpc.RpcException("invalid-params", $"Unknown albumArt.action '{Action}'"),
    };
}

// ---- Requests --------------------------------------------------------------------------

public sealed record ScanFolderParams(string Path);
public sealed record ReadFileParams(string Path);
public sealed record SaveFileParams(string Path, TagDto Tags, AlbumArtEditDto? AlbumArt);
public sealed record SaveFilesParams(SaveFileParams[] Items);
public sealed record RenameFileParams(string Path, string NewName);
public sealed record NormalizeSeparatorsParams(TagDto Tags, string[] Fields);
public sealed record SearchLyricsParams(string[] Directories);

// ---- Responses ------------------------------------------------------------------------

public sealed record FileRowDto(
    string Path, string FileName, string DirectoryPath, TagDto Tags, AudioInfoDto Audio);

public sealed record ScanResultDto(FileRowDto[] Files);

public sealed record FileDetailDto(
    string Path, string FileName, string DirectoryPath, TagDto Tags, AudioInfoDto Audio, ArtDto[] Art);

public sealed record WriteResultDto(bool Ok, string? Error, string? Code)
{
    public static readonly WriteResultDto Success = new(true, null, null);
}

public sealed record ItemWriteResultDto(string Path, bool Ok, string? Error, string? Code);
public sealed record BatchWriteResultDto(ItemWriteResultDto[] Results);

public sealed record RenameResultDto(bool Ok, string? NewPath, string? Error, string? Code);

public sealed record NormalizeResultDto(TagDto Tags);

public sealed record LyricsProgressDto(string FileName, string Outcome, int Current, int Total);
public sealed record LyricsSummaryDto(int Downloaded, int AlreadyHadLyrics, int NoMatch, int Errors);
