%global dotnet_version 8.0
%global appid org.kde.musictag

# MusicTag Fedora RPM. Two toolchains:
#   * gui/  — native C++ / Qt 6 / KDE Frameworks 6 / Kirigami front-end, built with CMake.
#   * core-host/ — headless .NET 8 JSON-RPC helper (wraps MusicTag.Core / ATL.NET), published
#     framework-dependent so it needs only the shared dotnet-runtime, not its own copy.
#
# packaging/windows/MusicTag.iss is the dormant Windows Inno Setup counterpart for a future,
# separate Windows front-end and is not used here.
#
# Build: packaging/fedora/build-rpm.sh stages a git-archive tarball and runs `rpmbuild -ba`.
# Network access is required during %build (NuGet restore for the helper).

Name:           musictag
Version:        2.0.4
Release:        1%{?dist}
Summary:        Audio file tag editor for KDE (Mp3tag-style)

License:        GPL-3.0-or-later
URL:            https://github.com/FarPrince/MusicTag
Source0:        %{name}-%{version}.tar.gz

ExclusiveArch:  x86_64

# --- Native GUI build deps (must match gui/CMakeLists.txt's find_package calls) ---
BuildRequires:  cmake
BuildRequires:  ninja-build
BuildRequires:  gcc-c++
BuildRequires:  extra-cmake-modules
BuildRequires:  cmake(Qt6Core)
BuildRequires:  cmake(Qt6Gui)
BuildRequires:  cmake(Qt6Qml)
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  kf6-kcoreaddons-devel
BuildRequires:  kf6-ki18n-devel
BuildRequires:  kf6-kconfig-devel
BuildRequires:  kf6-kcrash-devel
BuildRequires:  kf6-kirigami-devel
BuildRequires:  kf6-kitemmodels-devel
# --- Helper build deps ---
# Fedora 45 no longer ships the 8.0 SDK; any newer one builds the net8.0 helper (global.json rolls forward)
BuildRequires:  (dotnet-sdk-8.0 or dotnet-sdk-9.0 or dotnet-sdk-10.0)
# --- Validation ---
BuildRequires:  libappstream-glib
BuildRequires:  desktop-file-utils

# --- Native GUI runtime deps (most are auto-detected from the ELF, listed for clarity) ---
Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Requires:       qt6-qtquickcontrols2
Requires:       qt6-qtwayland
Requires:       qt6-qtsvg
Requires:       kf6-kirigami
Requires:       kf6-kirigami-addons
Requires:       kf6-qqc2-desktop-style
Requires:       plasma-integration
Requires:       kf6-kitemmodels
Requires:       kf6-kiconthemes
Requires:       kf6-kio
Requires:       breeze-icon-theme
# --- Helper runtime dep ---
Requires:       dotnet-runtime-%{dotnet_version}

%description
MusicTag is a Mp3tag-style audio tag editor for the KDE desktop. It batch-edits ID3, Vorbis
comment, APE and other tag formats plus embedded album art across 34 audio/container formats
(MP3, FLAC, OGG, M4A, WAV, WMA, APE, MPC, WV, TTA, TAK, OptimFROG, Matroska, and more), with
session undo/redo, multi-select editing, and LRCLIB synced-lyrics lookup.

The user interface is a native Qt 6 / KDE Frameworks 6 / Kirigami application that runs
natively on Wayland. Tag reading and writing is done by a bundled headless helper
(musictag-core) built on ATL.NET and reached over local JSON-RPC.

%prep
%setup -q

%build
# 1) Headless .NET helper (framework-dependent; no bundled runtime).
dotnet publish core-host/MusicTag.CoreHost.csproj \
    -c Release \
    -r linux-x64 \
    --self-contained false \
    -p:UseAppHost=true \
    -o %{_builddir}/%{name}-%{version}/core-host-publish

# 2) Native GUI. The kf6 cmake macro already passes its own build dir; -S aims it at gui/.
%cmake_kf6 -S gui
%cmake_build

%install
# GUI: musictag -> %{_bindir} (QML baked into the binary), plus the .desktop, AppStream
# metainfo, Dolphin service menu and scalable icon (all installed by gui/CMakeLists.txt).
%cmake_install

# Headless helper alongside its DLLs.
install -d %{buildroot}%{_libdir}/%{name}/core-host
cp -a %{_builddir}/%{name}-%{version}/core-host-publish/. %{buildroot}%{_libdir}/%{name}/core-host/

%check
appstream-util validate-relax --nonet \
    %{buildroot}%{_metainfodir}/%{appid}.metainfo.xml
desktop-file-validate %{buildroot}%{_datadir}/applications/%{appid}.desktop
# The Dolphin service menu is intentionally Type=Service (a KDE extension); like every
# service menu KDE itself ships, it does not pass the strict desktop-file spec validator,
# so it is not checked here.

%files
%license LICENSE
%doc README.md
%{_bindir}/%{name}
%{_libdir}/%{name}/
%{_datadir}/applications/%{appid}.desktop
%{_datadir}/metainfo/%{appid}.metainfo.xml
%{_datadir}/kio/servicemenus/%{appid}.desktop
%{_datadir}/icons/hicolor/scalable/apps/%{appid}.svg

%post
update-desktop-database &> /dev/null || :
touch --no-create %{_datadir}/icons/hicolor &> /dev/null || :
gtk-update-icon-cache %{_datadir}/icons/hicolor &> /dev/null || :
kbuildsycoca6 --noincremental &> /dev/null || :

%postun
update-desktop-database &> /dev/null || :
touch --no-create %{_datadir}/icons/hicolor &> /dev/null || :
gtk-update-icon-cache %{_datadir}/icons/hicolor &> /dev/null || :
kbuildsycoca6 --noincremental &> /dev/null || :

%changelog
* Mon Dec 14 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 2.0.4-1
- Fix a race when cancelling a lyrics search
- An unreadable subfolder no longer aborts the lyrics search
- Never overwrite an existing .lrc file
- Stop restarting a helper that keeps exiting right after launch
- Reject "." and ".." as filenames

* Sun Dec 13 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 2.0.3-1
- Build QML as bytecode only: the binary no longer requires libQt6Qml.so.6(Qt_X.Y_PRIVATE_API), so Qt minor upgrades are no longer blocked by this package

* Sun Sep 13 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 2.0.2-1
- Fix the side panel (album art + tag editor) never appearing until a file was selected;
  it's now always visible, showing a "Nothing selected" placeholder like the rest of the
  app already expected.
- Fix header actions collapsing into a single dropdown menu regardless of window width;
  they're back to being individual toolbar buttons, left-aligned and flush with the file
  list below them.
- Fix clicking a file in the list not updating the side panel — selection only worked
  through the inline-edit-then-Enter flow before.
- Fix "Normalize Separators" being permanently disabled by a file-count check that could
  never evaluate true.
- Fix the window title repeating "MusicTag" twice.
- Fix Tab between cells while editing clearing the side panel's selection.

* Sat Sep 12 2026 FarPrince <noreply@example.com> - 2.0.1-1
- Fix a row-index mix-up between the sort/column proxies and the source model that could
  apply edits to the wrong file when a column sort was active.
- Fix a use-after-return in the JSON-RPC client's synchronous rename call that could crash
  on a slow or timed-out response.
- Fix a QML tag field whose data binding was silently severed by the user's own keystrokes,
  which could leave the field showing stale data.
- Guard manual column-header sorting against an open cell editor.
- Restore per-item error isolation when saving multiple files in one batch.
- Fix numeric tag fields (year, track, disc) treating an entered 0 as empty.
- Surface failed undo/redo rename operations to the user instead of dropping them silently.
- Check and report failure to launch the tag-writing helper process.
- Fix the "reopen last folder on startup" setting, which was never applied.
- Coalesce rapid successive edits into a single re-sort instead of one per edit.

* Wed Sep 09 2026 FarPrince <noreply@example.com> - 2.0.0-1
- Rewrite the UI as a native Qt 6 / KDE Frameworks 6 / Kirigami application that runs
  natively on Wayland; drop the Avalonia front-end.
- Tag logic (MusicTag.Core / ATL.NET) is unchanged, now reached through a bundled headless
  JSON-RPC helper (musictag-core), published framework-dependent -> Requires dotnet-runtime
  instead of bundling a private copy. Drops the debug_package and liblttng-ust.so.0 hacks
  that only existed for the old self-contained publish.
- Replace the GNOME/Nautilus script integration with a Dolphin service menu.
- Ship AppStream metainfo; icon is now a scalable SVG named org.kde.musictag.

* Fri Aug 14 2026 FarPrince <noreply@example.com> - 1.15.0-1
- Version 1.15 (Avalonia): column resize/drag-reorder, Linux case-sensitive rename
  collisions, Nautilus multi-selection, album-art right-click menu, clipboard image API.

* Thu Aug 13 2026 FarPrince <noreply@example.com> - 1.14.0-1
- Version 1.14 (Avalonia): DataGrid header/gridline/selection rendering on Linux.

* Wed Aug 05 2026 FarPrince <noreply@example.com> - 1.13.0-1
- Version 1.13 (Avalonia): system accent color, Fedora packaging fixes.

* Wed Aug 05 2026 FarPrince <noreply@example.com> - 1.12.0-1
- Version 1.12.

* Tue Aug 04 2026 FarPrince <noreply@example.com> - 1.11.0-1
- Initial Fedora packaging of the Avalonia (cross-platform) port.
