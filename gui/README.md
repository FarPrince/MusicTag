# gui/ — the native KDE front-end

C++ / Qt 6 / KDE Frameworks 6 / Kirigami. QML throughout. Talks to `musictag-core` (see
`../core-host/PROTOCOL.md`) over newline-delimited JSON-RPC on a pipe.

## Dependencies

`find_package` in `CMakeLists.txt` → Fedora `-devel` package:

| CMake package | Fedora |
|---|---|
| `Qt6::Core Gui Qml Quick QuickControls2 Widgets` | `qt6-qtbase-devel`, `qt6-qtdeclarative-devel` |
| `KF6::CoreAddons` | `kf6-kcoreaddons-devel` |
| `KF6::I18n` | `kf6-ki18n-devel` |
| `KF6::Config` (`ConfigCore`, `ConfigGui`) | `kf6-kconfig-devel` |
| `KF6::Crash` | `kf6-kcrash-devel` |
| `KF6::Kirigami` | `kf6-kirigami-devel` |
| build system | `cmake`, `ninja-build`, `gcc-c++`, `extra-cmake-modules` |

Runtime also needs `kf6-qqc2-desktop-style`, `plasma-integration`, `kf6-kirigami-addons`,
`qt6-qtwayland`, `breeze-icon-theme`.

> Keep this list, `CMakeLists.txt`, and `packaging/fedora/musictag.spec`'s `BuildRequires` in
> sync.

## Build & run

```bash
cmake -S gui -B gui/build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build gui/build

# Run against a locally-built helper (installed builds find it under /usr/lib64):
MUSICTAG_CORE_HOST="$PWD/core-host/bin/Release/net8.0/musictag-core" \
    gui/build/bin/musictag ~/Music/some-album
```

`musictag --version` / `--help` work without a display. For a headless smoke test:
`QT_QPA_PLATFORM=offscreen gui/build/bin/musictag <folder>`.

Diagnostics: the app redirects some logging to the **systemd journal** when stderr is not a
console — `journalctl --user -f | grep musictag`. Startup breadcrumbs (`starting helper …`,
`scanFolder(…) -> N rows`) live there.

The helper path is resolved from `$MUSICTAG_CORE_HOST`, then the compiled-in
`MUSICTAG_CORE_HOST_PATH` (the install location), then a couple of dev build dirs, then
`$PATH`.

## Source map

| File | Role |
|---|---|
| `src/main.cpp` | `QApplication`, `KAboutData`, `setDesktopFileName("org.kde.musictag")` (the Wayland app_id), register `App`/`Config` QML singletons, load `qml/Main.qml`. |
| `src/CoreHostClient.{h,cpp}` | JSON-RPC client over `QProcess`: async `call`, blocking `callSync`, `notificationReceived`, auto-respawn. |
| `src/TagSet.{h,cpp}` | `TagSet` / `AudioInfo` value types + JSON mapping mirroring the wire shapes. |
| `src/FileTableModel.{h,cpp}` | `QAbstractTableModel` working set: 19 columns, `original` vs `pending` tags, `rowDirty`/`fieldDirty`/`editable` roles, art-edit state. Edits route out through `onFieldEdit` / `onRenameRequested` hooks. |
| `src/ColumnController.{h,cpp}` | The file list's proxy chain: `FileTableModel` → `QSortFilterProxyModel` (row sort, numeric-aware via `SortRole`) → `KRearrangeColumnsProxyModel` (visible subset + display order). Drives show/hide from the `Show*` keys, order from `ColumnOrder`, sort from `SortColumn`/`SortOrder`; all persist immediately. Exposed as `App.columns`. |
| `src/Application.{h,cpp}` | Orchestrator: open/scan, `QUndoStack`, `commitField`/`commitAlbumArt`, debounced `saveFiles`, disk rename, lazy album-art `readFile`, the file-manager-integration service menu. Exposed to QML as `App`. |
| `src/EditPanelController.{h,cpp}` | Selection → per-field value + `<mixed>` flag; `commit(field, value)`. |
| `src/AlbumArtController.{h,cpp}` | Effective art for the selection, replace/remove/paste/copy/extract, `QClipboard`. |
| `src/LyricsController.{h,cpp}` | Runs `searchLyrics`, streams `lyrics/progress`, reports the tally. |
| `src/UndoCommands.{h,cpp}` | `FieldEditCommand` / `AlbumArtCommand` / `RenameCommand`. |
| `kcfg/musictag.kcfg` + `.kcfgc` | KConfigXT → generated `MusicTag::MusicTagSettings`, the QML `Config` singleton. Writes `~/.config/musictagrc`. |
| `qml/Main.qml` | `Kirigami.ApplicationWindow`, global actions, grid + sidebar, status bar, dialogs. |
| `qml/FileGrid.qml` | `TableView` + `HorizontalHeaderView` (custom heading delegate: click to sort, right-click for the show/hide + Move Left/Right menu, drag to reorder), inline `editDelegate` (Enter commits and moves to the cell below), column-width snapshot/restore, selection → `App.setSelection`. |
| `qml/EditPanel.qml` / `AlbumArtPane.qml` | The right sidebar. |
| `qml/LyricsSearchPage.qml` / `SettingsPage.qml` | Pushed `pageStack` layers. |

QML files are compiled into the executable as resources (`qt_add_qml_module … NO_PLUGIN`);
there is no installable QML plugin.

## Not done yet

- Interactive checks on an unlocked Plasma Wayland session: taskbar icon/grouping, the
  Dolphin service menu round-trip, full click-through parity. **Column drag-to-reorder**
  in particular is only verified by code path — the heading's left-click `TapHandler` and
  the `HorizontalHeaderView` drag gesture have to coexist, which can't be exercised
  headless. The right-click **Move Left / Move Right** menu items are the tested path and a
  reliable fallback; both funnel through `ColumnController::moveColumn` and the same
  `ColumnOrder` key.
- One benign framework binding-loop warning (`QQuickAnchors bottomMargin`, `<Unknown File>`).

Sort (click a heading to cycle ascending → descending → unsorted; numeric columns sort
numerically via `FileTableModel::SortRole`; re-sorts live as cells are edited), column
display order, and user-set column widths are all wired and persisted
(`SortColumn`/`SortOrder`, `ColumnOrder`, `ColumnState` — a JSON `{sourceColumn: width}`
map). Verified headless: order and sort restore from `musictagrc`, file-size sort orders by
byte count rather than lexically.
