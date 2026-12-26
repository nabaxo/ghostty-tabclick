# ghostty-tabclick

Personal `LD_PRELOAD` shim for Ghostty's GTK build (Fedora package, KDE Plasma
Wayland). Adds double-click-empty-tab-bar → new tab, a `+` new-tab button, mouse
wheel over the tab bar → switch tabs, and closing the selected tab → previously
used tab.
Ghostty has no plugin system and no setting for any of these; upstream contribution
was rejected as too much overhead (vouch system, discussion-first). Do not
suggest patching or rebuilding Ghostty.

## Files

- `tabclick.c`: the whole shim.
- `build.sh`: `${CC:-gcc} -shared` → `build/ghostty-tabclick.so`.
- `install.sh` / `uninstall.sh`: copy the `.so`, wrapper and systemd drop-in into `~`.
- `files/ghostty-wrapper`: installed as `~/.local/bin/ghostty`; prepends the shim
  to `LD_PRELOAD`, then `exec /usr/bin/ghostty`. Only used if `~/.local/bin`
  precedes `/usr/bin` in `PATH` (not the default on Arch/CachyOS). On KDE
  Plasma the session `PATH` comes from the login shell, not `environment.d`:
  fix it in `~/.zshenv`/`~/.profile` (see README "PATH"). `install.sh` warns.
- `files/tabclick.conf`: systemd drop-in for `app-com.mitchellh.ghostty.service`
  (the D-Bus activated single instance that the `.desktop` file launches).

## How it works

- Interposes `gtk_window_present()` (Ghostty imports it dynamically). On each
  present, walks the window's widget tree for CSS name `tabbar` (AdwTabBar) and
  attaches once per tab bar (marked with `g_object_set_data`).
- Double-click: `GtkGestureClick`, button 1, **capture** phase on the tab bar.
  On `n_press == 2`, `gtk_widget_pick` the hit widget; if it or an ancestor
  is CSS `tab` or `button`, ignore. Otherwise claim the sequence (stops the
  `GtkWindowHandle` from AdwToolbarView's bottom bar maximizing the window) and
  `gtk_widget_activate_action(tabbar, "win.new-tab", NULL)`.
- `+` button: Ghostty already sets a (normally hidden) box in the tab bar's
  end-action slot (tab overview toggle + main menu). The shim takes it out,
  puts `[+][ghostty box]` in a new `GtkBox`, and sets that as end action.
  Do not replace or drop Ghostty's box; its visibility is bound by Ghostty.
- Wheel: `GtkEventControllerScroll` (VERTICAL | DISCRETE), capture phase on
  the tab bar. Only acts when `gtk_event_controller_scroll_get_unit` is
  WHEEL (touchpad passes through). `adw_tab_bar_get_view` →
  `adw_tab_view_select_next_page` / `_previous_page`; on FALSE (at an end) wraps via
  `adw_tab_view_set_selected_page` with the first/last page. Off with
  `GHOSTTY_TABCLICK_SCROLL=0`.
- Last used tab on close: per `AdwTabView`, a most-recently-used list fed by
  `notify::selected-page`. libadwaita's `detach_page()` selects a neighbour
  first, then emits `page-detached`, synchronously in one event. So each
  selection change records the old tab + a history snapshot, cleared by a
  `g_idle_add` callback (holds a view ref). If `page-detached` fires for that
  old tab before the idle runs, restore the snapshot minus the closed tab and
  select its head. Off with `GHOSTTY_TABCLICK_LAST_USED=0`.
- Constructor strips the shim from `LD_PRELOAD` so shells and child processes
  inside Ghostty don't inherit it, and only enables itself when
  `/proc/self/exe` is named `ghostty`.

## Constraints

- No GTK/libadwaita headers and no new build deps. GTK functions are declared
  by hand as `extern` with opaque `void *` types and resolved at runtime from
  the libraries Ghostty already loaded. Enum values are hardcoded with a
  comment; check them against GTK 4 headers if adding more.
- `g_signal_connect` is a macro; use `g_signal_connect_data(..., NULL, 0)`.
- Variadic `gtk_widget_activate_action` takes a format string; pass `NULL`.
- Keep it one small C file. No dependencies.

## Verify

No mouse-click simulator is installed (Wayland, no ydotool), so the
double-click can't be automated:

```
./build.sh
GHOSTTY_TABCLICK_DEBUG=1 LD_PRELOAD=$PWD/build/ghostty-tabclick.so \
  /usr/bin/ghostty --gtk-single-instance=false
```

- Don't wrap the launch in `timeout`, `env` etc.: that binary loads the shim
  first, strips it from `LD_PRELOAD`, and Ghostty starts without it. Run
  Ghostty in the background and `kill` it instead.
- stderr shows `attached to tab bar` per window.
- Wheel over tab bar switches tabs, log line `wheel next|previous`.
- Tabs A, B, C; use C, then A; close A → C selected (not B), log line
  `previously used tab`. With B selected, close A via its close button → B stays.
- Double-click empty tab-bar space → new tab, no maximize, log line `(ok)`.
- `+` visible at the right end; check that the tab bar height doesn't grow
  (a `gtk-custom-css` file may style `.ghostty-tabclick-new`).
- Screenshot the active window: `spectacle -b -n -a -o <file>.png`.
- A shell inside Ghostty must have no `ghostty-tabclick` in `$LD_PRELOAD`.

Changes take effect in the main instance only after
`systemctl --user restart app-com.mitchellh.ghostty.service`, which closes all
its windows. Ask the user before running it.
