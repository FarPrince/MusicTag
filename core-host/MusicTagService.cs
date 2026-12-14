using System.Text.Json;
using MusicTag.Core.Models;
using MusicTag.Core.Services;
using MusicTag.CoreHost.Rpc;

namespace MusicTag.CoreHost;

/// <summary>
/// Implements the JSON-RPC methods by delegating to MusicTag.Core. Holds no per-request
/// state; the front-end owns the working set, pending edits and undo history. The only
/// mutable field is the cancellation source for the single in-flight <c>searchLyrics</c>.
/// </summary>
public sealed class MusicTagService
{
    private static readonly JsonSerializerOptions ParamOptions = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
        PropertyNameCaseInsensitive = true,
    };

    private readonly JsonRpcEndpoint _rpc;
    private readonly IAudioFileService _audio = new AudioFileService();
    private readonly IFolderScanService _scan;
    private readonly LrcLibClient _lrcLib = new();
    private readonly ILyricsSearchService _lyrics;

    private CancellationTokenSource? _lyricsCts;

    public MusicTagService(JsonRpcEndpoint rpc)
    {
        _rpc = rpc;
        _scan = new FolderScanService(_audio);
        _lyrics = new LyricsSearchService(_audio, _lrcLib);
    }

    public void Register()
    {
        var rpc = _rpc;
        rpc.Register("supportedExtensions", (_, _) => Task.FromResult<object?>(ListSupportedExtensions()));
        rpc.Register("scanFolder", (p, _) => Task.FromResult<object?>(ScanFolder(Parse<ScanFolderParams>(p))));
        rpc.Register("readFile", (p, _) => Task.FromResult<object?>(ReadFile(Parse<ReadFileParams>(p))));
        rpc.Register("saveFile", async (p, ct) => await SaveOneAsync(Parse<SaveFileParams>(p), ct).ConfigureAwait(false));
        rpc.Register("saveFiles", async (p, ct) => await SaveManyAsync(Parse<SaveFilesParams>(p), ct).ConfigureAwait(false));
        rpc.Register("renameFile", (p, _) => Task.FromResult<object?>(RenameFile(Parse<RenameFileParams>(p))));
        rpc.Register("normalizeSeparators", (p, _) => Task.FromResult<object?>(NormalizeSeparators(Parse<NormalizeSeparatorsParams>(p))));
        rpc.Register("searchLyrics", async (p, ct) => await SearchLyricsAsync(Parse<SearchLyricsParams>(p), ct).ConfigureAwait(false));
        rpc.Register("cancelLyricsSearch", (_, _) =>
        {
            CancelLyricsSearch(Volatile.Read(ref _lyricsCts));
            return Task.FromResult<object?>(new { ok = true });
        });
    }

    // ---- methods ------------------------------------------------------------------------

    private static string[] ListSupportedExtensions()
        => MusicTag.Core.Services.SupportedExtensions.Values
            .OrderBy(x => x, StringComparer.Ordinal)
            .ToArray();

    private ScanResultDto ScanFolder(ScanFolderParams req)
    {
        if (!Directory.Exists(req.Path))
            throw new RpcException("not-found", $"Folder not found: {req.Path}");

        var rows = _scan.ScanFolder(req.Path)
            .Select(f => new FileRowDto(
                f.FullPath, f.FileName, f.DirectoryPath,
                TagDto.From(f.OriginalFields), AudioInfoDto.From(f.ExtendedInfo)))
            .ToArray();

        return new ScanResultDto(rows);
    }

    private FileDetailDto ReadFile(ReadFileParams req)
    {
        if (!File.Exists(req.Path))
            throw new RpcException("not-found", $"File not found: {req.Path}");

        var file = _audio.Load(req.Path);
        var artBytes = _audio.LoadEmbeddedAlbumArt(req.Path);
        var art = artBytes is { Length: > 0 }
            ? new[] { new ArtDto(SniffImageMime(artBytes), Convert.ToBase64String(artBytes)) }
            : Array.Empty<ArtDto>();

        return new FileDetailDto(
            file.FullPath, file.FileName, file.DirectoryPath,
            TagDto.From(file.OriginalFields), AudioInfoDto.From(file.ExtendedInfo), art);
    }

    private async Task<WriteResultDto> SaveOneAsync(SaveFileParams req, CancellationToken ct)
    {
        if (!File.Exists(req.Path))
            return new WriteResultDto(false, $"File not found: {req.Path}", "not-found");

        // Build the edit outside the domain try so a malformed request (bad base64) surfaces
        // as a proper JSON-RPC InvalidParams error rather than a soft {ok:false}.
        var pendingFields = req.Tags.ToModel();
        var pendingArt = (req.AlbumArt ?? new AlbumArtEditDto("unchanged", null)).ToModel();

        try
        {
            var file = _audio.Load(req.Path);
            file.PendingFields = pendingFields;
            file.PendingAlbumArt = pendingArt;
            await _audio.SaveAsync(file, ct).ConfigureAwait(false);
            return WriteResultDto.Success;
        }
        catch (OperationCanceledException)
        {
            throw;
        }
        catch (TagSaveException ex)
        {
            return new WriteResultDto(false, ex.Message, "tag-save-failed");
        }
        catch (UnauthorizedAccessException ex)
        {
            return new WriteResultDto(false, ex.Message, "permission-denied");
        }
        catch (FileNotFoundException ex)
        {
            return new WriteResultDto(false, ex.Message, "not-found");
        }
        catch (IOException ex)
        {
            return new WriteResultDto(false, ex.Message, "io-error");
        }
    }

    private async Task<BatchWriteResultDto> SaveManyAsync(SaveFilesParams req, CancellationToken ct)
    {
        var results = new List<ItemWriteResultDto>(req.Items.Length);
        foreach (var item in req.Items)
        {
            ct.ThrowIfCancellationRequested();
            WriteResultDto r;
            try
            {
                r = await SaveOneAsync(item, ct).ConfigureAwait(false);
            }
            catch (RpcException ex)
            {
                // SaveOneAsync builds the edit before its own try so a malformed *single*
                // request (saveFile) surfaces as a proper InvalidParams error; in a batch,
                // one malformed item must not abort every other item's result.
                r = new WriteResultDto(false, ex.Message, ex.DataCode);
            }
            results.Add(new ItemWriteResultDto(item.Path, r.Ok, r.Error, r.Code));
        }

        return new BatchWriteResultDto(results.ToArray());
    }

    private RenameResultDto RenameFile(RenameFileParams req)
    {
        if (!File.Exists(req.Path))
            return new RenameResultDto(false, null, $"File not found: {req.Path}", "not-found");

        try
        {
            var file = _audio.Load(req.Path);
            _audio.Rename(file, req.NewName);
            return new RenameResultDto(true, file.FullPath, null, null);
        }
        catch (RenameTargetExistsException ex)
        {
            return new RenameResultDto(false, null, ex.Message, "target-exists");
        }
        catch (ArgumentException ex)
        {
            return new RenameResultDto(false, null, ex.Message, "invalid-name");
        }
        catch (UnauthorizedAccessException ex)
        {
            return new RenameResultDto(false, null, ex.Message, "permission-denied");
        }
        catch (IOException ex)
        {
            return new RenameResultDto(false, null, ex.Message, "io-error");
        }
    }

    private static NormalizeResultDto NormalizeSeparators(NormalizeSeparatorsParams req)
    {
        var enabled = new HashSet<string>(req.Fields ?? Array.Empty<string>(), StringComparer.Ordinal);
        var result = SeparatorNormalization.Apply(req.Tags.ToModel(), enabled);
        return new NormalizeResultDto(TagDto.From(result));
    }

    private async Task<LyricsSummaryDto> SearchLyricsAsync(SearchLyricsParams req, CancellationToken ct)
    {
        // Last-wins: a new search cancels any previous one still running.
        var linked = CancellationTokenSource.CreateLinkedTokenSource(ct);
        CancelLyricsSearch(Interlocked.Exchange(ref _lyricsCts, linked));

        var progress = new Progress<LyricsFileResult>(r =>
            _ = _rpc.NotifyAsync("lyrics/progress",
                new LyricsProgressDto(r.FileName, r.Outcome.ToString(), r.Current, r.Total)));

        try
        {
            var result = await _lyrics.SearchAsync(req.Directories, progress, linked.Token).ConfigureAwait(false);
            return new LyricsSummaryDto(result.Downloaded, result.AlreadyHadLyrics, result.NoMatch, result.Errors);
        }
        finally
        {
            // Forget the source before disposing it, so a cancelLyricsSearch that arrives
            // afterwards never touches a disposed one. A newer search may already have
            // replaced it, in which case the field is left alone.
            Interlocked.CompareExchange(ref _lyricsCts, null, linked);
            linked.Dispose();
        }
    }

    private static void CancelLyricsSearch(CancellationTokenSource? cts)
    {
        try
        {
            cts?.Cancel();
        }
        catch (ObjectDisposedException)
        {
            // The search finished and disposed its source between the lookup and the cancel.
        }
    }

    // ---- helpers ----------------------------------------------------------------------

    private static T Parse<T>(JsonElement? @params)
    {
        if (@params is not { } el || el.ValueKind is JsonValueKind.Null or JsonValueKind.Undefined)
            throw new RpcException("invalid-params", $"Missing params for {typeof(T).Name}", RpcErrorCode.InvalidParams);

        try
        {
            return el.Deserialize<T>(ParamOptions)
                ?? throw new RpcException("invalid-params", $"Null params for {typeof(T).Name}", RpcErrorCode.InvalidParams);
        }
        catch (JsonException ex)
        {
            throw new RpcException("invalid-params", ex.Message, RpcErrorCode.InvalidParams);
        }
        catch (FormatException ex)
        {
            throw new RpcException("invalid-params", ex.Message, RpcErrorCode.InvalidParams);
        }
    }

    private static string SniffImageMime(ReadOnlySpan<byte> bytes)
    {
        if (bytes.Length >= 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF)
            return "image/jpeg";
        if (bytes.Length >= 8 && bytes[0] == 0x89 && bytes[1] == 0x50 && bytes[2] == 0x4E && bytes[3] == 0x47)
            return "image/png";
        if (bytes.Length >= 6 && bytes[0] == 0x47 && bytes[1] == 0x49 && bytes[2] == 0x46 && bytes[3] == 0x38)
            return "image/gif";
        if (bytes.Length >= 2 && bytes[0] == 0x42 && bytes[1] == 0x4D)
            return "image/bmp";
        if (bytes.Length >= 12 && bytes[0] == 0x52 && bytes[1] == 0x49 && bytes[2] == 0x46 && bytes[3] == 0x46
            && bytes[8] == 0x57 && bytes[9] == 0x45 && bytes[10] == 0x42 && bytes[11] == 0x50)
            return "image/webp";
        return "application/octet-stream";
    }
}
