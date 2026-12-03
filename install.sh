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

# The wrapper only runs if ~/.local/bin comes before /usr/bin in PATH.
# Check this shell and the desktop session (what autostarted/launcher apps get).
wrapper_first() { # $1 = PATH string
  local dir
  local IFS=:
  for dir in $1; do
    case "$dir" in
      "$HOME/.local/bin") return 0 ;;
      /usr/bin | /bin) return 1 ;;
    esac
  done
  return 1
}
session_path=$(systemctl --user show-environment 2>/dev/null | sed -n 's/^PATH=//p')
for what in "this shell:$PATH" "desktop session:$session_path"; do
  if ! wrapper_first "${what#*:}"; then
    echo "warning: ~/.local/bin is not before /usr/bin in PATH (${what%%:*})," >&2
    echo "  so 'ghostty' runs without the shim. See \"PATH\" in README.md." >&2
  fi
done
