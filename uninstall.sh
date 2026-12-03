#!/usr/bin/env bash
# Removes everything install.sh put in place. Restart Ghostty afterwards.
set -euo pipefail
dropin_dir="$HOME/.config/systemd/user/app-com.mitchellh.ghostty.service.d"

rm -f "$HOME/.local/lib/ghostty-tabclick.so"
rm -f "$dropin_dir/tabclick.conf"
rmdir "$dropin_dir" 2>/dev/null || true

# Only remove the wrapper if it is ours.
if grep -q ghostty-tabclick "$HOME/.local/bin/ghostty" 2>/dev/null; then
  rm -f "$HOME/.local/bin/ghostty"
fi

systemctl --user daemon-reload
echo "uninstalled. Restart Ghostty: systemctl --user restart app-com.mitchellh.ghostty.service"
