using System.Diagnostics;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace MusicTag.Tests;

/// <summary>
/// Drives the built <c>musictag-core</c> executable over its newline-delimited JSON-RPC
/// protocol (see <c>core-host/PROTOCOL.md</c>) exactly as the GUI does, against
/// <c>test-assets/</c>. Guarded to no-op if the helper binary is somehow absent.
/// Any test that writes must restore <c>test-assets/</c> — none here do (rename is a no-op,
/// no save is exercised).
/// </summary>
public sealed class CoreHostProtocolTests : IDisposable
{
    private readonly Process? _process;
    private readonly StreamWriter? _stdin;
    private int _nextId = 1;

    private static string RepoRoot => TestAssetPaths.RepoRoot;

    private static string? HostPath
    {
        get
        {
            foreach (var cfg in new[] { "Release", "Debug" })
            {
                var p = Path.Combine(RepoRoot, "core-host", "bin", cfg, "net8.0", "musictag-core");
                if (File.Exists(p))
                    return p;
            }
            return null;
        }
    }

    public CoreHostProtocolTests()
    {
        var host = HostPath;
        if (host is null)
            return;

        _process = new Process
        {
            StartInfo =
            {
                FileName = host,
                RedirectStandardInput = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true,
                UseShellExecute = false,
                StandardOutputEncoding = Encoding.UTF8,
                StandardInputEncoding = Encoding.UTF8,
            },
        };
        _process.Start();
        _stdin = _process.StandardInput;
    }

    private bool Available => _process is { HasExited: false };

    private JsonObject Call(string method, JsonObject? @params = null)
    {
        Assert.NotNull(_process);
        Assert.NotNull(_stdin);

        var id = _nextId++;
        var request = new JsonObject
        {
            ["jsonrpc"] = "2.0",
            ["id"] = id,
            ["method"] = method,
        };
        if (@params is not null)
            request["params"] = @params;

        _stdin!.WriteLine(request.ToJsonString());
        _stdin.Flush();

        // Responses are correlated by id; skip notifications and other ids.
        for (var i = 0; i < 200; i++)
        {
            var line = _process!.StandardOutput.ReadLine();
            Assert.False(line is null, "musictag-core closed stdout before replying");
            if (string.IsNullOrWhiteSpace(line))
                continue;

            var obj = JsonNode.Parse(line)!.AsObject();
            if (!obj.TryGetPropertyValue("id", out var idNode) || idNode is null)
                continue; // notification
            if (idNode.GetValue<int>() == id)
                return obj;
        }

        throw new Xunit.Sdk.XunitException($"No response with id {id} for {method}");
    }

    [Fact]
    public void SupportedExtensions_returns_the_full_set()
    {
        if (!Available) return; // ProjectReference builds it; guard for odd setups

        var result = Call("supportedExtensions")["result"]!.AsArray();
        var exts = result.Select(n => n!.GetValue<string>()).ToHashSet();

        Assert.Equal(34, exts.Count);
        Assert.Contains(".mp3", exts);
        Assert.Contains(".flac", exts);
        Assert.Contains(".mkv", exts); // alias extension
    }

    [Fact]
    public void ScanFolder_reads_tags_for_a_known_asset()
    {
        if (!Available) return; // ProjectReference builds it; guard for odd setups

        var dir = Path.Combine(RepoRoot, "test-assets", "mp3");
        var files = Call("scanFolder", new JsonObject { ["path"] = dir })["result"]!["files"]!.AsArray();

        Assert.Single(files);
        var tags = files[0]!["tags"]!;
        Assert.Equal("Test Title", tags["title"]!.GetValue<string>());
        Assert.Equal("Test Artist", tags["artist"]!.GetValue<string>());
        Assert.False(string.IsNullOrEmpty(files[0]!["audio"]!["codec"]!.GetValue<string>()));
    }

    [Fact]
    public void ReadFile_returns_audio_info_and_no_art_for_the_flac_sample()
    {
        if (!Available) return; // ProjectReference builds it; guard for odd setups

        var path = Path.Combine(RepoRoot, "test-assets", "flac", "silence_tagged.flac");
        var result = Call("readFile", new JsonObject { ["path"] = path })["result"]!;

        Assert.Equal("Test Artist", result["tags"]!["artist"]!.GetValue<string>());
        Assert.Empty(result["art"]!.AsArray());
        Assert.Contains("Lossless", result["audio"]!["codec"]!.GetValue<string>(), StringComparison.OrdinalIgnoreCase);
        Assert.True(result["audio"]!["durationMs"]!.GetValue<long>() > 0);
    }

    [Fact]
    public void NormalizeSeparators_replaces_semicolons()
    {
        if (!Available) return; // ProjectReference builds it; guard for odd setups

        var p = new JsonObject
        {
            ["tags"] = new JsonObject { ["artist"] = "A;B;C", ["genre"] = "Rock;Pop" },
            ["fields"] = new JsonArray("Artist", "Genre"),
        };
        var tags = Call("normalizeSeparators", p)["result"]!["tags"]!;

        Assert.Equal("A, B, C", tags["artist"]!.GetValue<string>());
        Assert.Equal("Rock, Pop", tags["genre"]!.GetValue<string>());
    }

    [Fact]
    public void RenameFile_to_the_same_name_is_a_successful_no_op()
    {
        if (!Available) return; // ProjectReference builds it; guard for odd setups

        var path = Path.Combine(RepoRoot, "test-assets", "mp3", "silence_tagged.mp3");
        var result = Call("renameFile", new JsonObject
        {
            ["path"] = path,
            ["newName"] = "silence_tagged.mp3",
        })["result"]!;

        Assert.True(result["ok"]!.GetValue<bool>());
    }

    [Fact]
    public void Unknown_method_yields_a_method_not_found_error()
    {
        if (!Available) return; // ProjectReference builds it; guard for odd setups

        var response = Call("thisMethodDoesNotExist");
        Assert.True(response.ContainsKey("error"));
        Assert.Equal(-32601, response["error"]!["code"]!.GetValue<int>());
    }

    public void Dispose()
    {
        try
        {
            _stdin?.Close(); // EOF -> clean helper shutdown
            if (_process is { HasExited: false })
            {
                if (!_process.WaitForExit(3000))
                    _process.Kill();
            }
        }
        catch
        {
            // best effort
        }
        _process?.Dispose();
    }
}
