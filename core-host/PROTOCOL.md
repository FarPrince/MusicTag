# musictag-core JSON-RPC protocol

`musictag-core` is a headless helper process that wraps **MusicTag.Core** (ATL.NET tag I/O,
folder scanning, LRCLIB lyrics) and exposes it over **newline-delimited JSON-RPC 2.0** on
stdin/stdout. The KDE/Qt6 front-end (`gui/`) spawns it as a persistent child process. A
future Windows front-end is expected to reuse it unchanged.

This document is the source of truth for the wire contract. The C# implementation
(`core-host/`) and any front-end move together with it.

---

## Transport & framing

- **One compact JSON value per line, UTF-8, `\n`-terminated**, in both directions. No
  `Content-Length` headers. No pretty-printing (a message never contains a raw newline).
- No batching: each line is a single JSON-RPC request, response, or notification object —
  never a JSON array of them.
- **stdout** carries protocol traffic only. **stderr** is free-form diagnostics and can be
  logged or ignored.
- The process runs until **stdin reaches EOF** (parent closed the pipe) or it receives
  SIGINT/SIGTERM, then exits 0. The front-end should also kill it on shutdown and restart it
  if it exits unexpectedly.
- Requests are dispatched **concurrently**. Responses correlate to requests by `id`, not by
  order of arrival — a slow call (e.g. `searchLyrics`) does not block later calls or their
  responses. `id` may be a number or a string; it is echoed back unchanged.

### Request

```json
{"jsonrpc":"2.0","id":1,"method":"scanFolder","params":{"path":"/music/album"}}
```

### Success response

```json
{"jsonrpc":"2.0","id":1,"result":{"files":[ ... ]}}
```

### Error response

```json
{"jsonrpc":"2.0","id":1,"error":{"code":-32602,"message":"Folder not found: /x","data":{"code":"not-found"}}}
```

`error.code` is the numeric JSON-RPC code (`-32700` parse, `-32600` invalid request,
`-32601` method not found, `-32602` invalid params, `-32603` internal, `-32800` cancelled).
**`error.data.code` is the stable string the front-end switches on** — see
[Error codes](#error-codes).

### Notification (server → client, no `id`, no response)

```json
{"jsonrpc":"2.0","method":"lyrics/progress","params":{"fileName":"03 - x.mp3","outcome":"Downloaded","current":7,"total":42}}
```

---

## Value shapes

### `Tag`

The 10 user-editable fields. Every field is nullable; `null` or an omitted key means "not
set". On **write**, a `null` string field **clears** that tag on disk.

| field | type | notes |
|---|---|---|
| `title`, `album`, `artist`, `albumArtist`, `comment`, `composer`, `genre` | string \| null | |
| `year`, `trackNumber`, `discNumber` | integer \| null | |

### `AudioInfo` (read-only)

| field | type | notes |
|---|---|---|
| `codec` | string | e.g. `"MPEG Audio Layer 3"` |
| `bitrateKbps` | integer | |
| `sampleRateHz` | integer | |
| `channels` | integer | |
| `durationMs` | integer | milliseconds |
| `fileSizeBytes` | integer | |
| `isVbr` | boolean | |
| `tagFormatsPresent` | string | comma-separated, e.g. `"ID3v2.3, ID3v1"` |
| `fileModifiedUtc` | string | ISO-8601 UTC |

### `Art`

| field | type | notes |
|---|---|---|
| `mime` | string | sniffed: `image/jpeg`, `image/png`, `image/gif`, `image/bmp`, `image/webp`, or `application/octet-stream` |
| `dataBase64` | string | raw image bytes, base64 |

Album art travels as base64 inside the JSON message. Covers are typically a few MB, which is
fine over a pipe. (A shared-memory / temp-file handoff is a possible future optimisation if
multi-10 MB art shows up.)

### `AlbumArtEdit` (write only)

| field | type | notes |
|---|---|---|
| `action` | string | `"unchanged"` \| `"removed"` \| `"replaced"` |
| `dataBase64` | string | required **iff** `action == "replaced"`; raw image bytes, base64 |

---

## Methods

### `supportedExtensions`

`params`: none → `result`: `string[]` (lowercase, dot-prefixed, sorted), e.g.
`[".aac", ".aif", ".aifc", ...]`. 34 entries. Called once at startup.

### `scanFolder`

`params`: `{ "path": string }` — **non-recursive** (matches Mp3tag's default and
`IFolderScanService`).

`result`:

```json
{ "files": [ { "path": string, "fileName": string, "directoryPath": string,
              "tags": Tag, "audio": AudioInfo } ] }
```

Every supported file directly inside `path`, fully tag-parsed. Unreadable/corrupt files are
skipped silently (same as the Core scan). No album art in this response — call `readFile` for
that. Errors: `not-found` if `path` is not a directory.

### `readFile`

`params`: `{ "path": string }`

`result`: `{ "path", "fileName", "directoryPath", "tags": Tag, "audio": AudioInfo,
"art": Art[] }` — `art` has 0 or 1 entries (the first embedded picture). Errors: `not-found`.

### `saveFile`

`params`: `{ "path": string, "tags": Tag, "albumArt"?: AlbumArtEdit }` — `albumArt` defaults
to `{"action":"unchanged"}`.

`result`: `{ "ok": boolean, "error"?: string, "code"?: string }` — domain failures come back
as `ok:false` with a `code` (see below), **not** as a JSON-RPC error. A malformed request
(bad base64, missing `tags`) *is* a JSON-RPC error (`-32602`).

Writes `tags` as the full field set (every field, cleared fields included) plus the art
operation. The helper loads the file fresh, applies the edit, and saves via ATL — alias
extensions (`.mkv`/`.mk3d`/`.apl`/`.flc`) are handled transparently.

### `saveFiles`

`params`: `{ "items": SaveFileParams[] }` (each item is a `saveFile` `params` object).

`result`: `{ "results": [ { "path": string, "ok": boolean, "error"?: string, "code"?: string } ] }`
— per-file, isolated: one locked/denied file does not abort the batch. Order matches `items`.

### `renameFile`

`params`: `{ "path": string, "newName": string }` — `newName` is a bare filename, no
directory component.

`result`: `{ "ok": boolean, "newPath"?: string, "error"?: string, "code"?: string }`.
Performs an immediate `File.Move` in the same directory. Errors: `target-exists`,
`invalid-name` (illegal characters / path separators / empty), `permission-denied`,
`io-error`, `not-found`.

### `normalizeSeparators`

`params`: `{ "tags": Tag, "fields": string[] }` — `fields` is the subset of
`["Title","Album","Artist","AlbumArtist","Comment","Composer","Genre"]` to transform.

`result`: `{ "tags": Tag }` — `";"`-separated values become `", "`-separated in the named
fields; every other field is returned unchanged. Pure transform, touches no disk.

### `searchLyrics`

`params`: `{ "directories": string[] }` — walked **recursively**. Long-running.

Emits `lyrics/progress` notifications:
`{ "fileName": string, "outcome": string, "current": integer, "total": integer }` where
`outcome` ∈ `"Downloaded" | "AlreadyHadLyrics" | "NoMatch" | "Error"`.

`result` (when the walk finishes):
`{ "downloaded": integer, "alreadyHadLyrics": integer, "noMatch": integer, "errors": integer }`.

Only writes a synced `.lrc` next to files that have none and get a time-synced LRCLIB hit;
never overwrites an existing `.lrc`. A straggling `lyrics/progress` may arrive just after the
result — treat the result as authoritative.

Calling `searchLyrics` again while one is running **cancels the previous run** (last wins).

### `cancelLyricsSearch`

`params`: none → `result`: `{ "ok": true }`. Cancels the in-flight `searchLyrics`, whose
response then comes back as a `-32800` cancelled error.

---

## Error codes

`error.data.code` values (stable; switch on these):

| code | meaning |
|---|---|
| `not-found` | path / folder / file does not exist |
| `target-exists` | rename target filename already taken (`RenameTargetExistsException`) |
| `invalid-name` | rename target has illegal characters, a path separator, or is empty |
| `permission-denied` | `UnauthorizedAccessException` |
| `io-error` | other `IOException` (locked file, disk error, …) |
| `tag-save-failed` | ATL reported a write failure (`TagSaveException`) |
| `invalid-params` | request shape/values wrong (also numeric `-32602`) |
| `cancelled` | request cancelled (also numeric `-32800`) |
| `internal-error` | unexpected helper-side exception (also numeric `-32603`) |

---

## Lifecycle notes for front-ends

- Spawn once, keep alive for the session. Write requests to its stdin; read
  newline-delimited responses from its stdout on a dedicated reader.
- If it exits with `id`s still outstanding, fail those calls and respawn.
- On front-end shutdown, close its stdin (triggers clean exit) and, after a short grace
  period, kill it.
- The helper holds **no session state** beyond the single in-flight `searchLyrics` — the
  front-end owns the working set, pending edits, and undo history.
