using System.Collections.Concurrent;
using System.Text;
using System.Text.Json;

namespace MusicTag.CoreHost.Rpc;

/// <summary>
/// Minimal JSON-RPC 2.0 endpoint over a pair of streams, framed as newline-delimited JSON
/// (NDJSON): exactly one compact JSON value per line, UTF-8, <c>\n</c>-terminated. No
/// Content-Length headers, no batching. See PROTOCOL.md for the wire contract.
///
/// Requests are dispatched concurrently (each inbound line starts a Task and the read loop
/// moves on immediately), so a long-running call such as <c>searchLyrics</c> never blocks a
/// follow-up <c>cancelLyricsSearch</c>. Response/notification writes are serialised behind a
/// single lock; responses correlate to requests by <c>id</c>, not by arrival order.
/// </summary>
public sealed class JsonRpcEndpoint
{
    public delegate Task<object?> Handler(JsonElement? @params, CancellationToken ct);

    private static readonly JsonSerializerOptions SerializerOptions = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
        PropertyNameCaseInsensitive = true,
        DefaultIgnoreCondition = System.Text.Json.Serialization.JsonIgnoreCondition.WhenWritingNull,
    };

    private readonly Stream _input;
    private readonly Stream _output;
    private readonly SemaphoreSlim _writeLock = new(1, 1);
    private readonly ConcurrentDictionary<string, Handler> _handlers = new(StringComparer.Ordinal);

    public JsonRpcEndpoint(Stream input, Stream output)
    {
        _input = input;
        _output = output;
    }

    public void Register(string method, Handler handler) => _handlers[method] = handler;

    /// <summary>Public so handlers (e.g. the lyrics search) can push progress notifications.</summary>
    public async Task NotifyAsync(string method, object? @params)
    {
        var payload = new Dictionary<string, object?>
        {
            ["jsonrpc"] = "2.0",
            ["method"] = method,
            ["params"] = @params,
        };
        await WriteLineAsync(payload).ConfigureAwait(false);
    }

    /// <summary>Reads and dispatches until the input stream reaches EOF (the parent closed
    /// our stdin — the normal shutdown signal).</summary>
    public async Task RunAsync(CancellationToken ct)
    {
        using var reader = new StreamReader(_input, new UTF8Encoding(encoderShouldEmitUTF8Identifier: false));
        var inFlight = new ConcurrentDictionary<Task, byte>();

        while (!ct.IsCancellationRequested)
        {
            string? line;
            try
            {
                line = await reader.ReadLineAsync(ct).ConfigureAwait(false);
            }
            catch (OperationCanceledException)
            {
                break;
            }

            if (line is null)
                break; // EOF

            if (string.IsNullOrWhiteSpace(line))
                continue;

            var task = Task.Run(() => DispatchAsync(line, ct), ct);
            inFlight.TryAdd(task, 0);
            _ = task.ContinueWith(t => inFlight.TryRemove(t, out _), TaskScheduler.Default);
        }

        // Let anything mid-flight finish writing its response before the process exits.
        try
        {
            await Task.WhenAll(inFlight.Keys).ConfigureAwait(false);
        }
        catch
        {
            // Individual dispatch failures already surfaced as error responses.
        }
    }

    private async Task DispatchAsync(string line, CancellationToken ct)
    {
        JsonElement root;
        try
        {
            using var doc = JsonDocument.Parse(line);
            root = doc.RootElement.Clone();
        }
        catch (JsonException)
        {
            await WriteErrorAsync(null, RpcErrorCode.ParseError, "Invalid JSON", null).ConfigureAwait(false);
            return;
        }

        JsonElement? id = root.TryGetProperty("id", out var idEl) && idEl.ValueKind is not JsonValueKind.Null
            ? idEl
            : null;

        if (!root.TryGetProperty("method", out var methodEl) || methodEl.ValueKind != JsonValueKind.String)
        {
            await WriteErrorAsync(id, RpcErrorCode.InvalidRequest, "Missing 'method'", null).ConfigureAwait(false);
            return;
        }

        var method = methodEl.GetString()!;
        JsonElement? @params = root.TryGetProperty("params", out var pEl) ? pEl : null;

        if (!_handlers.TryGetValue(method, out var handler))
        {
            await WriteErrorAsync(id, RpcErrorCode.MethodNotFound, $"Unknown method '{method}'", null).ConfigureAwait(false);
            return;
        }

        try
        {
            var result = await handler(@params, ct).ConfigureAwait(false);
            if (id is not null)
                await WriteResultAsync(id.Value, result).ConfigureAwait(false);
        }
        catch (OperationCanceledException)
        {
            await WriteErrorAsync(id, RpcErrorCode.RequestCancelled, "Request cancelled", "cancelled").ConfigureAwait(false);
        }
        catch (RpcException rex)
        {
            await WriteErrorAsync(id, rex.RpcCode, rex.Message, rex.DataCode).ConfigureAwait(false);
        }
        catch (Exception ex)
        {
            await WriteErrorAsync(id, RpcErrorCode.InternalError, ex.Message, "internal-error").ConfigureAwait(false);
        }
    }

    private Task WriteResultAsync(JsonElement id, object? result)
    {
        var payload = new Dictionary<string, object?>
        {
            ["jsonrpc"] = "2.0",
            ["id"] = JsonIdValue(id),
            ["result"] = result,
        };
        return WriteLineAsync(payload);
    }

    private Task WriteErrorAsync(JsonElement? id, int code, string message, string? dataCode)
    {
        var error = new Dictionary<string, object?> { ["code"] = code, ["message"] = message };
        if (dataCode is not null)
            error["data"] = new Dictionary<string, object?> { ["code"] = dataCode };

        var payload = new Dictionary<string, object?>
        {
            ["jsonrpc"] = "2.0",
            ["id"] = id is null ? null : JsonIdValue(id.Value),
            ["error"] = error,
        };
        return WriteLineAsync(payload);
    }

    private static object? JsonIdValue(JsonElement id) => id.ValueKind switch
    {
        JsonValueKind.Number when id.TryGetInt64(out var l) => l,
        JsonValueKind.String => id.GetString(),
        _ => id.GetRawText(),
    };

    private async Task WriteLineAsync(object payload)
    {
        var bytes = JsonSerializer.SerializeToUtf8Bytes(payload, SerializerOptions);
        await _writeLock.WaitAsync().ConfigureAwait(false);
        try
        {
            await _output.WriteAsync(bytes).ConfigureAwait(false);
            _output.WriteByte((byte)'\n');
            await _output.FlushAsync().ConfigureAwait(false);
        }
        finally
        {
            _writeLock.Release();
        }
    }
}
