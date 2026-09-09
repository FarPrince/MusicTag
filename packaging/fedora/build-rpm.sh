#!/usr/bin/env bash
# Builds the Fedora RPM for MusicTag: stages a source tarball from the repo (git archive, so
# only tracked files go in) and runs rpmbuild against musictag.spec. The spec's %build runs
# both toolchains itself (CMake for gui/, `dotnet publish` for core-host/), so this script's
# only job is getting the source tree into ~/rpmbuild/SOURCES in the layout rpmbuild expects.
#
# Requires: rpm-build, cmake, extra-cmake-modules, gcc-c++, the Qt6/KF6 -devel packages
# (see musictag.spec BuildRequires), and dotnet-sdk-8.0. Network access is required during
# %build (NuGet restore for the helper).
#
# Usage: packaging/fedora/build-rpm.sh
# Output: ~/rpmbuild/RPMS/x86_64/musictag-<version>-1.<dist>.x86_64.rpm

set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../.." && pwd)"
spec_file="$script_dir/musictag.spec"

version="$(grep -oP '^Version:\s+\K\S+' "$spec_file")"
name="musictag"

rpmbuild_root="${HOME}/rpmbuild"
mkdir -p "$rpmbuild_root"/{SOURCES,SPECS,BUILD,RPMS,SRPMS}

tarball="$rpmbuild_root/SOURCES/${name}-${version}.tar.gz"
echo "Archiving $repo_root (tracked files only) -> $tarball"
git -C "$repo_root" archive --format=tar.gz --prefix="${name}-${version}/" -o "$tarball" HEAD

cp "$spec_file" "$rpmbuild_root/SPECS/"

echo "Running rpmbuild..."
rpmbuild -ba "$rpmbuild_root/SPECS/musictag.spec"

echo
echo "Done. RPM(s):"
find "$rpmbuild_root/RPMS" -name "${name}-${version}-*.rpm"
