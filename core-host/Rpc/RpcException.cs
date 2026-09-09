namespace MusicTag.CoreHost.Rpc;

/// <summary>
/// Numeric JSON-RPC error codes. The negative values in the -32xxx band are the reserved
/// codes from the JSON-RPC 2.0 spec; <see cref="RequestCancelled"/> reuses the LSP
/// convention (-32800). Every domain failure additionally carries a stable string
/// <c>data.code</c> (see <see cref="RpcException.DataCode"/> and PROTOCOL.md) — that string,
/// not the number, is what the front-end switches on.
/// </summary>
public static class RpcErrorCode
{
    public const int ParseError = -32700;
    public const int InvalidRequest = -32600;
    public const int MethodNotFound = -32601;
    public const int InvalidParams = -32602;
    public const int InternalError = -32603;
    public const int RequestCancelled = -32800;
}

/// <summary>
/// Thrown by handlers to produce a JSON-RPC error response with a stable machine-readable
/// <see cref="DataCode"/> in <c>error.data.code</c>. Mirrors the MusicTag.Core exception
/// types (<c>TagSaveException</c> -> "tag-save-failed",
/// <c>RenameTargetExistsException</c> -> "target-exists", etc.).
/// </summary>
public sealed class RpcException : Exception
{
    public RpcException(string dataCode, string message, int rpcCode = RpcErrorCode.InvalidParams)
        : base(message)
    {
        DataCode = dataCode;
        RpcCode = rpcCode;
    }

    /// <summary>Stable identifier the front-end switches on, e.g. "target-exists",
    /// "permission-denied", "not-found", "io-error", "tag-save-failed", "invalid-name".</summary>
    public string DataCode { get; }

    public int RpcCode { get; }
}
