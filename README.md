<h1 align="center">MusicTag</h1>

<p align="center">
  <b>An Mp3tag-style audio tag editor for the KDE desktop.</b><br>
  Native Qt 6 / KDE Frameworks 6 / Kirigami. Runs on Wayland.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/license-GPLv3-blue" alt="GPL-3.0-or-later license">
  <img src="https://img.shields.io/badge/formats-34-green" alt="34 audio formats">
  <img src="https://img.shields.io/badge/KDE-Plasma%206-1d99f3" alt="KDE Plasma 6">
</p>

<p align="center">
  <img src="docs/images/main.png" width="760" alt="The MusicTag main window: a list of tracks on the left, and album art and the tag editor for the selected track on the right">
</p>

## Features

- **34 audio and container formats:** MP3, FLAC, Ogg, MP4/M4A, WAV, WMA, Monkey's Audio, Musepack, WavPack, TTA, TAK, OptimFROG, Matroska and more.
- **Many tag types:** ID3, Vorbis comments, APE and others, plus embedded album art.
- **Batch editing.** Select many files and edit them together. Fields that disagree show `<keep>`, and the whole edit is one undo step.
- **Undo and redo** for the session, with automatic saving. No Ctrl+S needed.
- **Synced lyrics** downloaded from [LRCLIB](https://lrclib.net).
- **Rename files** from inside the app (renames happen on disk immediately and can be undone).
- **Dolphin integration:** an "Edit Tags with MusicTag" service menu.
- **Looks native:** it follows your Plasma colour scheme and accent with no theming code.

## Install (Fedora)

```bash
packaging/fedora/build-rpm.sh
sudo dnf install ~/rpmbuild/RPMS/x86_64/musictag-*.x86_64.rpm
```

This installs `/usr/bin/musictag`, the helper under `/usr/lib64/musictag/core-host/`, a `.desktop` entry, AppStream metainfo, a scalable icon and the Dolphin service menu. It requires `dotnet-runtime-8.0` plus the Qt6 and KF6 runtime. The helper is published framework-dependent, so the RPM stays small.

## Build and run

On Fedora:

```bash
sudo dnf install dotnet-sdk-8.0 cmake ninja-build gcc-c++ extra-cmake-modules \
    qt6-qtdeclarative-devel kf6-kcoreaddons-devel kf6-ki18n-devel kf6-kconfig-devel \
    kf6-kcrash-devel kf6-kirigami-devel
```

```bash
# the .NET helper, tag engine and tests
dotnet build MusicTag.sln -c Release
dotnet test  MusicTag.sln -c Release

# the native GUI
cmake -S gui -B gui/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build gui/build

# run it, pointing at a locally built helper (not needed once installed from the RPM)
MUSICTAG_CORE_HOST="$PWD/core-host/bin/Release/net8.0/musictag-core" \
    gui/build/bin/musictag [folder]
```

## How it's built

The window is native C++/QML. Tag reading and writing happens in a small headless .NET helper built on [ATL.NET](https://github.com/Zeugma440/atldotnet). The two talk JSON-RPC over a pipe.

```
┌──────────────────────────┐   JSON-RPC 2.0 over a pipe    ┌──────────────────────┐
│  musictag (gui/)         │  (newline-delimited JSON on   │  musictag-core       │
│  C++ / Qt6 / KF6 /       │   the child's stdin/stdout)   │  (core-host/)        │
│  Kirigami: the window,   │ ───────────────────────────▶ │  .NET 8 console      │
│  the file list, editing, │ ◀─────────────────────────── │  wrapping …          │
│  undo, settings          │                              │  MusicTag.Core       │
└──────────────────────────┘                              │  (core/) + ATL.NET   │
                                                          └──────────────────────┘
```

| Folder | What's in it |
|---|---|
| `gui/` | The native front-end. Owns the working set, pending edits, undo history and settings, and starts `musictag-core` as a persistent child. |
| `core/` | `MusicTag.Core`: the tag engine (34 formats, folder scan, LRCLIB lyrics, separator normalisation). No UI code. |
| `core-host/` | `musictag-core`: a .NET 8 console app exposing the engine over JSON-RPC on stdin/stdout. The contract is in [`PROTOCOL.md`](core-host/PROTOCOL.md). |
| `core-tests/` | xUnit tests for the engine, plus a protocol test that drives `musictag-core` end to end. |
| `packaging/fedora/` | The RPM spec, build script and KDE integration files. |
| `packaging/windows/` | A dormant Inno Setup script kept for a future Windows front-end. |

A Windows front-end is planned as a separate effort. Only the Linux/KDE front-end is built here.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE). ATL.NET (`z440.atl.core`, MIT) is bundled at runtime.
