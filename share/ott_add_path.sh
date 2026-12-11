#!/bin/bash
# ----------------------------------------------------------- #
# Shell Script File
# Produced By: DataReel Software Development Team
# File Creation Date: 12/09/2026
# Date Last Modified: 12/09/2026
# Copyright (c) 2001-2026 DataReel Software Development
# ----------------------------------------------------------- #
# SPDX-License-Identifier: GPL-3.0-or-later
# ott_add_path [--remove]: put OTT's programs folder (the folder this script is in: /opt/ott/bin for the RPM and
# for linux_install.sh) on your PATH. It adds two lines, marked "# OTT (Open Trading Tools) PATH", to your
# shell start files: ~/.bashrc always, ~/.zshrc and ~/.cshrc / ~/.tcshrc when you have them. Run it as yourself,
# once, then open a new terminal. Running it again replaces the lines; --remove takes them out. Nothing else is
# changed, and no root is needed.
# ----------------------------------------------------------- #
set -euo pipefail
BIN=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
MARK="# OTT (Open Trading Tools) PATH"

if [ "$(id -u)" = 0 ] && [ -n "${SUDO_USER:-}" ]; then
  echo "run ott_add_path as yourself, not with sudo: it changes your own ~/.bashrc"
  exit 1
fi
case "${1:-}" in
  ""|--remove) ;;
  *) echo "usage: $(basename "$0") [--remove]"; exit 2 ;;
esac

# the start files to change: ~/.bashrc (made when missing), the others only when they exist
files=("$HOME/.bashrc")
for f in "$HOME/.zshrc" "$HOME/.cshrc" "$HOME/.tcshrc"; do [ -f "$f" ] && files+=("$f"); done

for f in "${files[@]}"; do
  # take out an earlier block (the mark line and the line after it)
  if [ -f "$f" ] && grep -qxF "$MARK" "$f"; then
    sed -i "\\|^$MARK\$|,+1d" "$f"
    [ "${1:-}" = "--remove" ] && echo "removed OTT's PATH line from $f"
  fi
  [ "${1:-}" = "--remove" ] && continue
  case "$f" in
    *cshrc) line="if ( \"\${path}\" !~ *$BIN* ) set path = ( \$path $BIN )" ;;
    *)      line="case \":\${PATH}:\" in *:$BIN:*) ;; *) export PATH=\"\${PATH:+\$PATH:}$BIN\" ;; esac" ;;
  esac
  printf '%s\n%s\n' "$MARK" "$line" >>"$f"
  echo "added $BIN to the PATH in $f"
done

if [ "${1:-}" != "--remove" ]; then
  case ":$PATH:" in
    *":$BIN:"*) ;;
    *) echo "open a new terminal, or in this one: export PATH=\"\$PATH:$BIN\"" ;;
  esac
fi
