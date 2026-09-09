using System.Runtime.InteropServices;
using System.Text;
using MusicTag.CoreHost;
using MusicTag.CoreHost.Rpc;

// musictag-core: newline-delimited JSON-RPC 2.0 on stdin/stdout. One compact JSON object per
// line in each direction. stderr is free-form diagnostics only and never carries protocol
// traffic. The process runs until stdin reaches EOF (parent closed the pipe) or it is
// signalled (SIGINT/SIGTERM/SIGQUIT). See PROTOCOL.md.

// Anything that carelessly writes to Console.Out would corrupt the protocol stream, so send
// Console.Out to stderr; the endpoint writes framed responses straight to the raw stdout.
var stderrWriter = new StreamWriter(Console.OpenStandardError(), new UTF8Encoding(false)) { AutoFlush = true };
Console.SetOut(stderrWriter);

var cts = new CancellationTokenSource();
void RequestStop()
{
    try
    {
        cts.Cancel();
    }
    catch (ObjectDisposedException)
    {
        // Already shutting down.
    }
}

Console.CancelKeyPress += (_, e) =>
{
    e.Cancel = true; // let the read loop unwind instead of a hard abort
    RequestStop();
};

using var sigTerm = PosixSignalRegistration.Create(PosixSignal.SIGTERM, ctx => { ctx.Cancel = true; RequestStop(); });
using var sigInt = PosixSignalRegistration.Create(PosixSignal.SIGINT, ctx => { ctx.Cancel = true; RequestStop(); });
using var sigQuit = PosixSignalRegistration.Create(PosixSignal.SIGQUIT, ctx => { ctx.Cancel = true; RequestStop(); });

var stdin = Console.OpenStandardInput();
var stdout = Console.OpenStandardOutput();

var endpoint = new JsonRpcEndpoint(stdin, stdout);
var service = new MusicTagService(endpoint);
service.Register();

try
{
    await endpoint.RunAsync(cts.Token);
    return 0;
}
catch (OperationCanceledException)
{
    return 0;
}
catch (Exception ex)
{
    Console.Error.WriteLine($"musictag-core: fatal: {ex}");
    return 1;
}
