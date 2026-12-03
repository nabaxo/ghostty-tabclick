#!/usr/bin/env bash
# Builds and installs ghostty-tabclick for the current user:
#   ~/.local/lib/ghostty-tabclick.so
#   ~/.local/bin/ghostty                     (wrapper for shell launches)
#   ~/.config/systemd/user/app-com.mitchellh.ghostty.service.d/tabclick.conf
#                                            (systemd/D-Bus launched instance)
# Restart Ghostty afterwards (see README.md).
set -euo pipefail
here=$(dirname "$(readlink -f "$0")")

"$here/build.sh"

dropin_dir="$HOME/.config/systemd/user/app-com.mitchellh.ghostty.service.d"
mkdir -p "$HOME/.local/lib" "$HOME/.local/bin" "$dropin_dir"

install -m 0755 "$here/build/ghostty-tabclick.so" "$HOME/.local/lib/ghostty-tabclick.so"
install -m 0755 "$here/files/ghostty-wrapper" "$HOME/.local/bin/ghostty"
install -m 0644 "$here/files/tabclick.conf" "$dropin_dir/tabclick.conf"

systemctl --user daemon-reload
echo "installed. Restart Ghostty: systemctl --user restart app-com.mitchellh.ghostty.service"
