# Contributing

MusicTag is a polyglot repo: a **C++/Qt6/KF6/Kirigami** front-end (`gui/`) and a **.NET 8**
tag engine + JSON-RPC helper (`core/`, `core-host/`). They meet at one seam — the wire
protocol in [`core-host/PROTOCOL.md`](core-host/PROTOCOL.md).

## Which side does a change belong on?

| Change | Where |
|---|---|
| Tag read/write, a new format, folder scan, LRCLIB behaviour, separator rules | `core/` (C#) — plus tests in `core-tests/` |
| A new piece of data the UI needs, or a new operation | add/extend an RPC method in `core-host/` **and** document it in `PROTOCOL.md` **and** consume it in `gui/` |
| Anything visual or interactive — the window, the grid, the panels, undo, settings, dialogs | `gui/` (C++/QML) |
| Packaging, KDE integration files | `packaging/fedora/` |

**The protocol is the contract.** If you touch `core-host/`'s method set or payloads, update
`PROTOCOL.md`, the C# side, the C++ `CoreHostClient` callers, and
`core-tests/CoreHostProtocolTests.cs` in the same change.

## Running the full test set

```bash
dotnet test MusicTag.sln -c Release          # Core + protocol tests (83)

cmake -S gui -B gui/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build gui/build                       # GUI must build warning-clean

# smoke: loads the QML scene, spawns the helper, scans a folder
QT_QPA_PLATFORM=offscreen \
  MUSICTAG_CORE_HOST="$PWD/core-host/bin/Release/net8.0/musictag-core" \
  gui/build/bin/musictag test-assets/mp3
git checkout -- test-assets/     # if any save path ran
```

For a real UI check, run on a Plasma Wayland session and watch
`journalctl --user -f | grep musictag`. See `CLAUDE.md` → "Verifying a change actually works".

## Style

- Comments explain non-obvious **why**, not what. Match the file you're in.
- C#: `Directory.Build.props` pins `net8.0`, nullable + implicit usings on.
- C++: C++20, KDE compiler settings (`-fno-exceptions`, `-Wall -Wextra`, `QT_NO_KEYWORDS` —
  use `Q_SIGNALS`/`Q_SLOTS`). i18n every user-facing string (`i18n(...)`).
- Keep `gui/CMakeLists.txt` `find_package`, `packaging/fedora/musictag.spec` `BuildRequires`,
  and `gui/README.md`'s dependency table in sync.

## Commits & PRs

Conventional, imperative subject lines. A change that spans the seam is one commit where
practical. Note in the body when packaging (`musictag.spec`) is affected.

## The Windows front-end

Not built here. Keep `core/` and `core-host/` free of Linux-only assumptions so a future
`win-x64` publish of `musictag-core` works unchanged; `packaging/windows/MusicTag.iss` is the
dormant installer skeleton for that effort.
