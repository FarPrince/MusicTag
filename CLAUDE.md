# MusicTag

A Mp3tag-style audio tag editor for the KDE desktop. A **native Qt 6 / KDE Frameworks 6 /
Kirigami** front-end (C++, QML throughout) that talks over local **JSON-RPC on a pipe** to a
small **.NET 8 helper** wrapping the unchanged **`MusicTag.Core`** tag engine (ATL.NET /
`z440.atl.core`, 34 audio/container formats). Runs natively on Wayland.

Previous releases were an Avalonia (.NET) app; that front-end was removed. The Core library
and its tests carried over unchanged.

## Repo layout (polyglot)

| Path | What | Toolchain |
|---|---|---|
| `core/` | `MusicTag.Core` — tag read/write, folder scan, LRCLIB lyrics, separator normalisation. UI-framework-free. | .NET 8 |
| `core-host/` | `MusicTag.CoreHost` (`musictag-core`) — exposes Core over newline-delimited JSON-RPC 2.0 on stdin/stdout. Hand-rolled framing (`Rpc/JsonRpcEndpoint.cs`), no external RPC dep. Contract: `core-host/PROTOCOL.md`. | .NET 8 |
| `core-tests/` | xUnit tests for `MusicTag.Core` + `CoreHostProtocolTests` (spawns `musictag-core`, drives the wire protocol). | .NET 8 |
| `gui/` | The native front-end. `src/` C++ (models, controllers, the `Application` orchestrator, `CoreHostClient`), `qml/` Kirigami UI, `kcfg/` KConfigXT settings. | CMake + ECM, Qt6, KF6 |
| `packaging/fedora/` | `musictag.spec`, `build-rpm.sh`, `.desktop`, Dolphin service menu, AppStream metainfo, icon. | rpmbuild |
| `packaging/windows/` | `MusicTag.iss` — dormant, for a future separate Windows front-end. | — |

## Process model

`musictag` (the GUI) spawns **`musictag-core`** once at startup and keeps it for the session.
Every folder scan, tag read, tag write, rename and lyrics search is a JSON-RPC call to that
child; responses correlate by `id` and calls are dispatched concurrently. The GUI restarts
the helper if it exits unexpectedly. The helper holds no session state — the **GUI owns** the
working set, pending edits, undo history and settings.

The helper path is resolved from `$MUSICTAG_CORE_HOST`, then next to the binary
(`…/lib64/musictag/core-host/musictag-core`), then a dev build dir, then `$PATH`.

## Build / test / run

```bash
dotnet build MusicTag.sln -c Release
dotnet test  MusicTag.sln -c Release          # 83 tests incl. the protocol test

cmake -S gui -B gui/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build gui/build

MUSICTAG_CORE_HOST="$PWD/core-host/bin/Release/net8.0/musictag-core" \
    gui/build/bin/musictag [folder]
```

GUI build deps on Fedora: `cmake ninja-build gcc-c++ extra-cmake-modules
qt6-qtdeclarative-devel kf6-kcoreaddons-devel kf6-ki18n-devel kf6-kconfig-devel
kf6-kcrash-devel kf6-kirigami-devel`. (`gui/CMakeLists.txt`'s `find_package` list and the
spec's `BuildRequires` must stay in sync.)

### Verifying a change actually works

- **Core / helper:** `dotnet test`. To poke the helper by hand, pipe NDJSON requests into
  `core-host/bin/Release/net8.0/musictag-core` (one JSON object per line) — see
  `PROTOCOL.md`.
- **GUI:** run it on the Plasma **Wayland** session (no Xvfb — that was the Avalonia era).
  Confirm the native Wayland plugin loads with `QT_LOGGING_RULES="qt.qpa.*=true"` (expect
  `wayland`, not `xcb`), and that the task manager shows the Breeze `org.kde.musictag` icon
  and groups the window (proves the `app_id` set via `QGuiApplication::setDesktopFileName`).
  QML warnings and diagnostics go to the **systemd journal** for a redirected stderr:
  `journalctl --user -f | grep musictag`. Headless smoke test: `QT_QPA_PLATFORM=offscreen`
  with a folder argument.
- **QML-only checks:** `qmltestrunner` against files under `gui/qml/`.
- **RPM end to end:** `packaging/fedora/build-rpm.sh`, then `rpm -qRp` / `rpm -qlp` on the
  output; `%check` runs `appstreamcli`/`desktop-file-validate` during the build.

### `test-assets/` caveat (unchanged)

Running any save path against `test-assets/` mutates and auto-saves the real files. After a
manual run, `git status test-assets/` and `git checkout -- test-assets/` if anything shows
modified. The automated tests already restore them.

## Key design decisions (why, not what)

- **The IPC seam exists because there is no maintained C# ↔ Qt 6 binding.** A native KDE UI
  cannot be written in C#, and `MusicTag.Core` + ATL.NET's 34-format tag-write fidelity was
  worth keeping over a TagLib rewrite. So only the view / view-model layer is native; tag I/O
  stays in C# behind the helper.
- **Framing is hand-rolled NDJSON** (`Rpc/JsonRpcEndpoint.cs`), not StreamJsonRpc — one
  compact JSON object per line, so the C++ client (`gui/src/CoreHostClient.cpp`) mirrors it
  in ~180 lines and the RPM has no extra NuGet dependency.
- **Tag / album-art edits are pending in memory until an auto-save; filename renames hit disk
  immediately** (via the `renameFile` RPC), matching real Mp3tag. `RenameCommand` is the one
  `QUndoCommand` whose `redo()`/`undo()` can fail (collision, lock) — it does a blocking
  `CoreHostClient::callSync`. Every other edit is pure in-memory.
- **Undo/redo is session-only** (`QUndoStack` in `Application`). Auto-save runs on every stack
  change (debounced via a queued call) — no manual Ctrl+S needed. Opening/reloading a folder
  clears the stack after a discard-confirmation.
- **Multi-select batch edits collapse to one undo step**: `EditPanelController` aggregates the
  selection, shows a `<keep>` placeholder for fields that disagree, and `Application::commitField`
  builds one `FieldEditCommand` spanning every changed row.
- **Extension aliasing** (`.mkv/.mk3d/.apl/.flc` → `.mka/.ape/.flac`) lives in
  `MusicTag.Core.ExtensionParserResolver` and is transparent across the RPC.
- **No theming code.** QQC2 `org.kde.desktop` + `plasma-integration` inherit Breeze, the
  colour scheme and the accent automatically. The old `ThemeService` / Acrylic-Mica backdrop
  is gone (backdrop was Windows-only; theme now follows Plasma).
- **Settings** are KConfigXT (`gui/kcfg/musictag.kcfg` → generated `MusicTag::MusicTagSettings`),
  exposed to QML as the `Config` singleton. Carries: last folder, lyrics search dirs,
  separator-normalisation fields, file-manager-integration toggle, per-column visibility and
  column/sort state.
- **File-manager integration** is a Dolphin service menu
  (`packaging/fedora/org.kde.musictag.servicemenu.desktop`, `Type=Service` — a KDE extension
  that the strict `desktop-file-validate` rejects, like every service menu KDE ships). The RPM
  installs it system-wide; the Settings toggle copies/removes a per-user copy and runs
  `kbuildsycoca6`.

## Conventions

- Comments explain non-obvious **why** (a constraint, a workaround, a past bug), not what.
  Match the surrounding density.
- Keep `gui/CMakeLists.txt` `find_package` deps, the spec `BuildRequires`, and this file's
  build-deps list in sync when adding a KF6/Qt6 module.
- The JSON-RPC contract in `core-host/PROTOCOL.md` is the source of truth; the C# server and
  the C++ client move together with it.
- Before launching a test instance, check for one already running (`pgrep -af musictag`).
