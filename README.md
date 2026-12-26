# ghostty-tabclick

> [!WARNING]
> This repo lives on GitHub because that's where people are. Doesn't mean I like it: [fuck apartheid](https://bdsmovement.net/news/sign-pledge-boycott-microsoft%E2%80%99s-xbox). ¯\\\_(ツ)\_/¯

`LD_PRELOAD` shim for [Ghostty](https://ghostty.org)'s GTK build. Adds four things
Ghostty has no setting for:

- Double-clicking empty space in the tab bar opens a new tab (instead of
  maximizing the window).
- A `+` (new tab) button at the end of the tab bar.
- Mouse wheel over the tab bar switches tabs.
- Closing the selected tab goes back to the tab you used before it, not the
  neighbouring one.

The first two run Ghostty's own `win.new-tab` action. Ghostty itself is not modified or
rebuilt; distro updates keep working as long as Ghostty keeps that action name
and the libadwaita tab bar.

> [!CAUTION]
> This project was written entirely by AI (Claude, via Claude Code),
> including the code, scripts and this README. It was tested by hand on one
> machine (Fedora 45, KDE Plasma Wayland; Ghostty 1.4.0, libadwaita 1.10.0,
> GTK 4.24.2). Read `tabclick.c` before trusting it.

Not affiliated with or endorsed by the Ghostty project. If Ghostty misbehaves,
uninstall the shim and reproduce before reporting anything to Ghostty.

## Usage

- Double-click empty space in the tab bar (not on a tab) → new tab.
- Click `+` at the right end of the tab bar → new tab.
- Mouse wheel over the tab bar: down → next tab, up → previous tab. Wraps
  around at the first and last tab. Touchpad scrolling is left alone (Ghostty's own
  `gtk-horizontal-tab-scroll` covers that).
- Close the selected tab (close button, `ctrl+shift+w`, shell exits) → the
  previously used tab is selected.
- Everything else (dragging the window by the tab bar, tab close buttons,
  shortcuts) works as before.

Works for Ghostty started any of these ways: app launcher / `.desktop`
(systemd drop-in), or `ghostty ...` from a shell (wrapper), including
separate instances like `ghostty --class=com.example.other`.

## Install

Needs `gcc`, or another C compiler via `CC` (e.g. `CC=clang ./install.sh`). No
GTK headers.

```
./install.sh
systemctl --user restart app-com.mitchellh.ghostty.service   # closes open Ghostty windows
```

`install.sh` puts:

| File | Purpose |
|---|---|
| `~/.local/lib/ghostty-tabclick.so` | the shim |
| `~/.local/bin/ghostty` | wrapper: preloads the shim when Ghostty is started from a shell (needs `~/.local/bin` before `/usr/bin` in `PATH`) |
| `~/.config/systemd/user/app-com.mitchellh.ghostty.service.d/tabclick.conf` | preloads the shim into the systemd/D-Bus instance (app launcher, `.desktop`) |

Remove with `./uninstall.sh`.

### PATH

The wrapper only runs if `~/.local/bin` comes before `/usr/bin` in `PATH`,
both in your shell and in the desktop session (which is what autostarted apps
and anything else that runs `ghostty` by name get). Otherwise
`/usr/bin/ghostty` starts without the shim. `install.sh` warns if either is
wrong.

Fedora puts `~/.local/bin` first by default. Arch-based distros (e.g. CachyOS)
don't: there the session `PATH` may not contain it at all, and shell configs
often append it.

On KDE Plasma, the session takes its `PATH` from your login shell
(`startplasma` runs it and imports its environment), which overrides
`~/.config/environment.d`. So set it in a file the login shell reads, then log
out and back in:

```
# zsh: ~/.zshenv (read by every zsh, including Plasma's login shell)
typeset -U path; path=("$HOME/.local/bin" $path)

# bash: ~/.profile or ~/.bash_profile
export PATH="$HOME/.local/bin:$PATH"
```

On other desktops, `~/.config/environment.d/*.conf` with
`PATH=$HOME/.local/bin:${PATH}` may be enough.

To check a running Ghostty: `grep -c tabclick /proc/<pid>/maps` is non-zero
when the shim is loaded.

## Updating

- After editing `tabclick.c`: run `./install.sh` again and restart Ghostty.
- After a Ghostty update: nothing to do. If the `+` or double-click stops
  working, run with debug (below). No `attached to tab bar` line means Ghostty
  changed its window layout; a `(failed)` line means the `win.new-tab`
  action was renamed.
- If Ghostty misbehaves, `./uninstall.sh` and restart to rule the shim out.

## Settings

Set as environment variables. To set one for the app launcher instance, add
an `Environment=` line to the systemd drop-in (`tabclick.conf`); for shell
launches, export it in your shell.

| Variable | Default | Effect |
|---|---|---|
| `GHOSTTY_TABCLICK_SCROLL=0` | on | turns off mouse wheel tab switching |
| `GHOSTTY_TABCLICK_LAST_USED=0` | on | closing a tab selects the neighbour again (libadwaita default) |
| `GHOSTTY_TABCLICK_DEBUG=1` | off | logs to stderr (see Debug) |

## Styling the + button

The button has CSS class `ghostty-tabclick-new`. Add to a file loaded with
Ghostty's `gtk-custom-css`, e.g. to keep a compact tab bar:

```css
tabbar .ghostty-tabclick-new {
  min-height: 20px;
  min-width: 20px;
  padding: 0 2px;
}
```

## Debug

```
GHOSTTY_TABCLICK_DEBUG=1 ghostty --gtk-single-instance=false
```

Logs to stderr when the shim attaches to a tab bar and on each double-click.

## License

MIT. See `LICENSE`.
