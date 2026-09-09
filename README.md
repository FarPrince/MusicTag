# MusicTag

A Mp3tag-style **audio tag editor for the KDE desktop**. Batch-edit ID3, Vorbis comment,
APE and other tag formats plus embedded album art across 34 audio/container formats
(MP3, FLAC, Ogg, MP4/M4A, WAV, WMA, Monkey's Audio, Musepack, WavPack, TTA, TAK, OptimFROG,
Matroska, and more), with session undo/redo, multi-select batch editing, and automatic
synced-lyrics download from [LRCLIB](https://lrclib.net).

The UI is a native **Qt 6 / KDE Frameworks 6 / Kirigami** application and runs natively on
Wayland. Tag reading and writing is done by a bundled headless helper built on
[ATL.NET](https://github.com/Zeugma440/atldotnet).

> A Windows front-end is planned as a separate effort; the tag engine and the helper it talks
> to are kept OS-portable for that. Only the Linux/KDE front-end is built here.

## Architecture at a glance

```
┌──────────────────────────┐   JSON-RPC 2.0 over a pipe    ┌──────────────────────┐
│  musictag (gui/)         │  (newline-delimited JSON on   │  musictag-core       │
│  C++ / Qt6 / KF6 /       │   the child's stdin/stdout)   │  (core-host/)        │
│  Kirigami — the window,  │ ───────────────────────────▶ │  .NET 8 console      │
│  the file list, editing, │ ◀─────────────────────────── │  wrapping …          │
│  undo, settings          │                              │  MusicTag.Core       │
└──────────────────────────┘                              │  (core/) + ATL.NET   │
                                                          └──────────────────────┘
```

- **`core/`** — `MusicTag.Core`: the tag engine (read/write across 34 formats, folder scan,
  LRCLIB lyrics, separator normalisation). UI-framework-free; unchanged from the previous
  releases.
- **`core-host/`** — `MusicTag.CoreHost` (`musictag-core`): a small .NET 8 console app that
  exposes `MusicTag.Core` over JSON-RPC on stdin/stdout. The contract is in
  [`core-host/PROTOCOL.md`](core-host/PROTOCOL.md).
- **`gui/`** — the native front-end (C++/Qt6/KF6/Kirigami, QML throughout). Owns the working
  set, pending edits, undo history and settings; spawns `musictag-core` as a persistent child.
- **`core-tests/`** — xUnit tests for `MusicTag.Core` plus a protocol test that drives
  `musictag-core` end to end.
- **`packaging/fedora/`** — the RPM spec, build script and KDE integration files.
- **`packaging/windows/`** — a dormant Inno Setup script kept for the future Windows front-end.

## Building

Two toolchains. On Fedora:

```bash
sudo dnf install dotnet-sdk-8.0 cmake ninja-build gcc-c++ extra-cmake-modules \
    qt6-qtdeclarative-devel kf6-kcoreaddons-devel kf6-ki18n-devel kf6-kconfig-devel \
    kf6-kcrash-devel kf6-kirigami-devel
```

```bash
# the .NET helper + Core + tests
dotnet build MusicTag.sln -c Release
dotnet test  MusicTag.sln -c Release

# the native GUI
cmake -S gui -B gui/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build gui/build
```

## Running

```bash
# point the GUI at a locally-built helper (not needed once installed from the RPM)
MUSICTAG_CORE_HOST="$PWD/core-host/bin/Release/net8.0/musictag-core" \
    gui/build/bin/musictag [folder]
```

## Installing (Fedora RPM)

```bash
packaging/fedora/build-rpm.sh
sudo dnf install ~/rpmbuild/RPMS/x86_64/musictag-*.x86_64.rpm
```

Installs `/usr/bin/musictag`, the helper under `/usr/lib64/musictag/core-host/`, a
`.desktop` entry, an AppStream metainfo file, a scalable icon and a Dolphin
"Edit Tags with MusicTag" service menu. `Requires: dotnet-runtime-8.0` plus the Qt6/KF6
runtime — the helper is published framework-dependent, so the RPM stays small.

## License

MIT — see [LICENSE](LICENSE). Bundled at runtime: ATL.NET (`z440.atl.core`, MIT).
