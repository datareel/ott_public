#!/bin/bash
# ----------------------------------------------------------- #
# Shell Script File
# Produced By: DataReel Software Development Team
# File Creation Date: 12/08/2026
# Date Last Modified: 12/09/2026
# Copyright (c) 2001-2026 DataReel Software Development
# ----------------------------------------------------------- #
# SPDX-License-Identifier: GPL-3.0-or-later
# package_linux.sh [OUT_DIR]: the Linux packages of the committed tree (git HEAD, never the working files): a
# Release build in a scratch folder, `cmake --install` into a staging root, then
#   ott-VERSION-RELEASE.elN.x86_64.rpm               everything under /opt/ott: /opt/ott/bin and /opt/ott/share/ott (the
#                                                manual: share/ott/docs/html); outside it only the GNOME menu entries (OTT
#                                                Apps, OTT Monitor, OTT Documentation) and icons in /usr/share; no
#                                                links and no system PATH change: each user runs /opt/ott/bin/ott_add_path
#                                                once to add /opt/ott/bin to the PATH in their own shell start files
#   ott-VERSION-linux_x86_64.tar.gz              the same tree with linux_install.sh (default /opt/ott with sudo, or
#                                                any folder: ./linux_install.sh ~/ott)
#   a .sha256sum for each
# VERSION is version.txt. OUT_DIR defaults to ./dist. The build waits while the load is 12 or more (nice -n 10, -j4).
# Nothing is published: the packages are left in OUT_DIR for review.
# ----------------------------------------------------------- #
set -euo pipefail
REPO=$(cd "$(dirname "$0")/.." && pwd)
OUT=$(mkdir -p "${1:-$REPO/dist}" && cd "${1:-$REPO/dist}" && pwd)
VER=$(tr -d ' \r\n' <"$REPO/version.txt")
# 2026.001 or 2026.001-beta1: one '-' at most and no '-' in the pre-release part (an RPM Release cannot hold one)
if ! printf '%s\n' "$VER" | grep -Eq '^[0-9]+\.[0-9]+(-[A-Za-z0-9.]+)?$'; then
  echo "package_linux: version.txt holds '$VER': use NNNN.NNN or NNNN.NNN-TAG (TAG: letters, digits, dots)" >&2
  exit 1
fi
# A pre-release (2026.001-beta1): the RPM Version cannot hold '-', so it is Version 2026.001, Release 0.beta1, which
# sorts before the final 2026.001-1. The tar.gz keeps the whole name (ott-2026.001-beta1-linux_x86_64.tar.gz).
RPM_VER=${VER%%-*}
if [ "$RPM_VER" != "$VER" ]; then REL="0.${VER#*-}"; else REL=1; fi
DIST=$(rpm --eval '%{?dist}' 2>/dev/null || true)
WORK=$(mktemp -d "${TMPDIR:-/tmp}/ott_pkg.XXXXXX")
trap 'rm -rf "$WORK"' EXIT
wait_load() { until awk '{exit !($1<12)}' /proc/loadavg; do sleep 20; done; }

echo "== OTT $VER (git $(git -C "$REPO" rev-parse --short HEAD)) -> $OUT"
git -C "$REPO" archive --prefix=src/ HEAD | tar -x -C "$WORK"
wait_load
nice -n 10 cmake -S "$WORK/src/cpp" -B "$WORK/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/ott >"$WORK/cmake.log" 2>&1 ||
  { tail -20 "$WORK/cmake.log"; exit 1; }
wait_load
nice -n 10 cmake --build "$WORK/build" -j4 >"$WORK/build.log" 2>&1 || { grep -m10 error "$WORK/build.log"; exit 1; }
[ -x "$WORK/src/cpp/bin/ott_launcher" ] || { echo "no windows built (wxWidgets 3.3 not found)"; exit 1; }
STAGE=$WORK/stage
DESTDIR=$STAGE cmake --install "$WORK/build" >/dev/null
strip --strip-unneeded "$STAGE"/opt/ott/bin/* 2>/dev/null || true
# no build machine paths in the programs (the source, the build folder, wxWidgets, the home folder): CMake maps them
WX_DIR=$(sed -n 's/^OTT_WX_CONFIG:FILEPATH=//p' "$WORK/build/CMakeCache.txt")
WX_DIR=${WX_DIR%/bin/wx-config}
for p in "$WORK" "$HOME" ${WX_DIR:+"$WX_DIR"}; do
  hits=$(grep -rlaF -- "$p" "$STAGE/opt/ott/bin" || true)
  [ -z "$hits" ] || { echo "a build path ($p) is in: $(echo "$hits" | xargs -n1 basename | tr '\n' ' ')"; exit 1; }
done
echo "no build paths in the programs"
# the menu entries and icons go where the desktop looks (/usr/share), the entries naming the programs by full path;
# the PATH is each user's: /opt/ott/bin/ott_add_path (share/ott_add_path.sh) adds it to their ~/.bashrc
mkdir -p "$STAGE/usr/share"
mv "$STAGE/opt/ott/share/applications" "$STAGE/opt/ott/share/icons" "$STAGE/usr/share/"
sed -i -E 's#^Exec=(ott[A-Za-z0-9_-]*)#Exec=/opt/ott/bin/\1#' "$STAGE"/usr/share/applications/ott_*.desktop
grep -h '^Exec=' "$STAGE"/usr/share/applications/ott_*.desktop | grep -vq '^Exec=/opt/ott/bin/' &&
  { echo "a menu entry does not name /opt/ott/bin"; exit 1; }
[ -x "$STAGE/opt/ott/bin/ott_add_path" ] || { echo "no ott_add_path in the stage"; exit 1; }
echo "staged $(find "$STAGE" -type f | wc -l) files, $(du -sh "$STAGE" | cut -f1)"
[ -f "$STAGE/opt/ott/share/ott/docs/html/index.html" ] || { echo "no manual in the stage (docs/html/index.html)"; exit 1; }
[ -f "$STAGE/opt/ott/share/ott/AGENTS.md" ] && [ -f "$STAGE/opt/ott/share/ott/docs/ai/setup.md" ] || { echo "no AI agent files in the stage"; exit 1; }

# ---- the tar.gz: bin/, share/ott, the menu entries and icons under ott-VERSION/, with the install script ----
T=ott-$VER
mkdir -p "$WORK/tar/$T/share"
cp -a "$STAGE/opt/ott/bin" "$WORK/tar/$T/"
cp -a "$STAGE/opt/ott/share/ott" "$STAGE/usr/share/applications" "$STAGE/usr/share/icons" "$WORK/tar/$T/share/"
cat >"$WORK/tar/$T/linux_install.sh" <<'EOS'
#!/bin/bash
# linux_install.sh [PREFIX]: install OTT in PREFIX (default /opt/ott, run with sudo): PREFIX/bin and PREFIX/share/ott.
# As root the menu entries and icons go in /usr/share; as a user (./linux_install.sh ~/ott) in ~/.local/share. No
# links and no system PATH change: each user runs PREFIX/bin/ott_add_path once (it adds PREFIX/bin to ~/.bashrc).
# linux_install.sh --uninstall [PREFIX] removes what it installed.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
if [ "$(id -u)" = 0 ]; then DESK=/usr/share; else DESK=${XDG_DATA_HOME:-$HOME/.local/share}; fi
if [ "${1:-}" = "--uninstall" ]; then
  P=${2:-/opt/ott}
  for f in "$HERE"/bin/*; do rm -f "$P/bin/$(basename "$f")"; done
  rm -rf "$P/share/ott"
  rmdir "$P/bin" "$P/share" "$P" 2>/dev/null || true
  rm -f "$DESK/applications/ott_launcher.desktop" "$DESK/applications/ott_monitor.desktop" "$DESK/applications/ott_docs.desktop"
  find "$DESK/icons/hicolor" \( -name 'ott.png' -o -name 'ott.svg' \) 2>/dev/null | xargs -r rm -f
  echo "removed OTT from $P (each user can take the PATH line out of ~/.bashrc: the lines after \"# OTT (Open Trading Tools) PATH\")"
  exit 0
fi
P=${1:-/opt/ott}
case "$P" in /*) ;; *) P=$(pwd)/$P ;; esac
if ! mkdir -p "$P" 2>/dev/null || [ ! -w "$P" ]; then
  echo "cannot write $P: run it with sudo (sudo ./linux_install.sh) or name a folder of yours (./linux_install.sh ~/ott)"
  exit 1
fi
mkdir -p "$P/bin" "$P/share" "$DESK/applications" "$DESK/icons"
cp -a "$HERE/bin/." "$P/bin/"
cp -a "$HERE/share/ott" "$P/share/"
for f in "$HERE"/share/applications/ott_*.desktop; do
  sed "s#^Exec=/opt/ott/bin/#Exec=$P/bin/#" "$f" >"$DESK/applications/$(basename "$f")"
done
cp -a "$HERE/share/icons/." "$DESK/icons/"
command -v update-desktop-database >/dev/null && update-desktop-database -q "$DESK/applications" 2>/dev/null || true
command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q -t "$DESK/icons/hicolor" 2>/dev/null || true
echo "installed OTT in $P (programs in $P/bin; the data folder is ~/ott_data, made on first use)"
case ":$PATH:" in
  *":$P/bin:"*) ;;
  *) echo "to put $P/bin on your PATH, each user runs once (as themselves, not sudo): $P/bin/ott_add_path" ;;
esac
EOS
chmod 755 "$WORK/tar/$T/linux_install.sh"
TGZ=$OUT/$T-linux_x86_64.tar.gz
tar -C "$WORK/tar" -czf "$TGZ" "$T"

# ---- the RPM: the staged tree as is ----
mkdir -p "$WORK/rpm"/{BUILD,RPMS,SOURCES,SPECS,SRPMS,BUILDROOT}
cat >"$WORK/rpm/SPECS/ott.spec" <<EOS
Name:           ott
Version:        $RPM_VER
Release:        $REL%{?dist}
Summary:        Open Trading Tools: manual trading tools for stocks, options and crypto (command line and windows)
License:        GPL-3.0-or-later
URL:            https://ocacore.com
ExclusiveArch:  x86_64
%global debug_package %{nil}
%global __strip /bin/true

%description
OTT finds day trades, swing trades and long holds with the OSA, OCA and OOA methods, shows a full plan for each, and
trades them by hand in a virtual account (paper and live trading come later). The ott command line, the process
manager and its alerts, and the C++ wxWidgets windows. Not financial advice: for data analysis only (see NOTICE).

%install
mkdir -p %{buildroot}
cp -a $STAGE/. %{buildroot}/

%files
%license /opt/ott/share/ott/licenses/LICENSE
%license /opt/ott/share/ott/licenses/NOTICE
%dir /opt/ott
%dir /opt/ott/share
/opt/ott/bin
/opt/ott/share/ott
/usr/share/applications/ott_launcher.desktop
/usr/share/applications/ott_monitor.desktop
/usr/share/applications/ott_docs.desktop
/usr/share/icons/hicolor/*/apps/ott.*

%post
/usr/bin/update-desktop-database -q /usr/share/applications >/dev/null 2>&1 || :
/usr/bin/gtk-update-icon-cache -q /usr/share/icons/hicolor >/dev/null 2>&1 || :

%postun
/usr/bin/update-desktop-database -q /usr/share/applications >/dev/null 2>&1 || :
EOS
rpmbuild --quiet -bb --define "_topdir $WORK/rpm" --define "_buildhost ott-build" "$WORK/rpm/SPECS/ott.spec" >"$WORK/rpm.log" 2>&1 || { tail -20 "$WORK/rpm.log"; exit 1; }
RPM=$OUT/ott-$RPM_VER-$REL$DIST.x86_64.rpm
cp "$WORK/rpm/RPMS/x86_64/"ott-*.rpm "$RPM"

for f in "$TGZ" "$RPM"; do (cd "$OUT" && sha256sum "$(basename "$f")" >"$(basename "$f").sha256sum"); done
ls -la "$OUT"
