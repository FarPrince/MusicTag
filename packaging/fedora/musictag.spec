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
Version:        2.0.0
Release:        1%{?dist}
Summary:        Audio file tag editor for KDE (Mp3tag-style)

License:        MIT
URL:            https://github.com/FarPrince/MusicTag
Source0:        %{name}-%{version}.tar.gz

ExclusiveArch:  x86_64

# --- Native GUI build deps ---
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
BuildRequires:  cmake(KF6Kirigami)
BuildRequires:  cmake(KF6I18n)
BuildRequires:  cmake(KF6CoreAddons)
BuildRequires:  cmake(KF6Config)
BuildRequires:  cmake(KF6ConfigWidgets)
BuildRequires:  cmake(KF6XmlGui)
BuildRequires:  cmake(KF6ItemModels)
BuildRequires:  cmake(KF6IconThemes)
BuildRequires:  cmake(KF6KIO)
BuildRequires:  cmake(KF6Crash)
# --- Helper build deps ---
BuildRequires:  dotnet-sdk-%{dotnet_version}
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

# 2) Native GUI.
%cmake_kf6 -S gui -B %{_vpath_builddir}
%cmake_build

%install
# GUI: installs musictag -> %{_bindir}, QML baked into the binary as a Qt resource,
# plus icons/desktop/metainfo/servicemenu via CMake install rules in gui/.
%cmake_install

# Headless helper alongside its DLLs.
install -d %{buildroot}%{_libdir}/%{name}/core-host
cp -a %{_builddir}/%{name}-%{version}/core-host-publish/. %{buildroot}%{_libdir}/%{name}/core-host/

# Desktop entry, AppStream metainfo, icon, Dolphin service menu.
install -Dm644 packaging/fedora/%{appid}.desktop \
    %{buildroot}%{_datadir}/applications/%{appid}.desktop
install -Dm644 packaging/fedora/%{appid}.metainfo.xml \
    %{buildroot}%{_datadir}/metainfo/%{appid}.metainfo.xml
install -Dm644 packaging/fedora/%{appid}.servicemenu.desktop \
    %{buildroot}%{_datadir}/kio/servicemenus/%{appid}.desktop
install -Dm644 gui/icons/%{appid}.svg \
    %{buildroot}%{_datadir}/icons/hicolor/scalable/apps/%{appid}.svg

%check
appstream-util validate-relax --nonet \
    %{buildroot}%{_datadir}/metainfo/%{appid}.metainfo.xml
desktop-file-validate %{buildroot}%{_datadir}/applications/%{appid}.desktop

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
* Tue Sep 09 2026 FarPrince <noreply@example.com> - 2.0.0-1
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
