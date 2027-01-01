# w31

**English** · [Português](README.pt-BR.md)

A Linux desktop that looks and behaves like Windows 3.11 / NT 3.51 — with today's plumbing.

> **This is a vibe-coded project.** The author says what they want, decides and uses it; the code, the tests and the documentation are
> written by an AI, Claude (Claude Code). What keeps the quality up is the automated tests: every change brings its own, and all of them
> run on every version. How it went, step by step, is in the [history](HISTORY.md).

![Program Manager, File Manager, Control Panel and the floating bar](docs/img/w31-en.png)

[One-minute video](https://github.com/bcribas/w31desktop/releases/download/v0.1.0-9/w31-x-en.mp4)

It is nine small C programs on top of the [river](https://codeberg.org/river/river) compositor, which is used unmodified:

| Program | What it does |
|---|---|
| `w31-wm` | Windows: frames, control menu, minimized icons on the background, Task List, Alt+Tab, desktops, overview |
| `w31-progman` | Program Manager: groups, items, drag and drop, Properties, Run, StartUp group |
| `w31-fileman` | File Manager: tree and folder side by side, drives, thumbnails, network, trash, search, archives |
| `w31-control` | Control Panel: colors, pointer, shortcuts, printers, network and the rest |
| `w31-bar` | The floating bar: launchers, current desktop, notifications, tray, volume, network, battery, clock; and the "What do you want to do?" window of the power button |
| `w31-share` | The window that asks what to share when a browser or OBS wants the screen |
| `w31-saver` | The screen savers |
| `w31-mines` | Minefield |
| `w31ctl` | Drives the window manager from the command line |

The interface is in English or Portuguese, following the language of the session.

More: [running the tests](docs/testing.md) · [history of the project](HISTORY.md) ·
[the original proposal, with the alternatives compared](docs/proposal.md)

## Install (Fedora 45)

Download the `.rpm` from the [latest release](https://github.com/bcribas/w31desktop/releases/latest) and install it:

```sh
sudo dnf install --no-gpgchecks ./w31-0*.rpm
```

Or build it yourself:

```sh
sudo dnf install rpm-build gcc meson 'pkgconfig(wayland-client)' 'pkgconfig(wayland-protocols)' 'pkgconfig(cairo)' \
  'pkgconfig(pangocairo)' 'pkgconfig(librsvg-2.0)' 'pkgconfig(xkbcommon)' 'pkgconfig(libsystemd)' \
  'pkgconfig(gio-unix-2.0)' 'pkgconfig(json-glib-1.0)' 'pkgconfig(gdk-pixbuf-2.0)' \
  'pkgconfig(libinput)' 'pkgconfig(libudev)' python3 bsdtar
packaging/build-rpm.sh
sudo dnf install --no-gpgchecks packaging/out/w31-0*.rpm
```

If you already have the test VMs, the package can be built inside one of them, with nothing of the above installed on your
computer: `packaging/build-in-vm.sh`.

Log out and pick **W31** from the gear on the login screen. GNOME stays there, untouched: the session reads the keyboard, mouse
and cursor settings you made in it, but changes nothing in its configuration.

**xdg-desktop-portal-wlr 0.9.0** has a bug that sometimes crashes it when a screen share ends.
`packaging/build-xdpw.sh` rebuilds the Fedora package with the fix (`packaging/xdpw-retry-timer.patch`).

## Keys

| | |
|---|---|
| Super (alone) | Overview of all desktops |
| Super+1…9, 0, -, = | Go to desktop 1 to 12 (with Shift, take the window along) |
| Super+PgUp/PgDn, Ctrl+Alt+←/→ | Previous/next desktop (with Shift, take the window along) |
| Super+` | Back to the last desktop |
| Super+N, Super+Shift+N | Open a new desktop right after this one; move the window to a new one, by itself. The following ones shift by one |
| Super+←/→, Super+↑/↓ | Snap the window to half of the screen; maximize/restore. Then, from a half: ↑/↓ goes to the upper/lower quarter |
| Super+Ctrl+↑/↓ | Upper half, lower half |
| Super+Ctrl+U, I, J, K | Quarters: top left, top right, bottom left, bottom right |
| Super+Ctrl+=, -, 0 | Make the whole interface larger, smaller, original size |
| Super+T, Super+C | Tile everything that is not minimized (Program Manager too); cascade |
| Super+V, Super+H | In columns, in rows |
| Super+M | The active window large on the left, the others stacked on the right |
| Super+Z | Undo the last arrangement |
| Super+Shift+arrows | Move the window to the other monitor |
| Super+drag | Move the window (right button: resize) |
| Drag to the edge of the screen | The window stops at the edge, and goes through if you insist. With the pointer on the edge itself, a frame shows where the window will snap when released: left, right, upper or lower half, or a quarter near the corners |
| Alt+Tab, Super+Tab | Switch windows (this desktop / all of them). A border shows which one will get the focus; minimized ones are left out |
| Ctrl+Esc | Task List |
| Super+P / Super+Space | Program Manager / Run |
| Super+E, Super+I | File Manager, Control Panel |
| Super+Enter | Terminal |
| Alt+Space | Window control menu |
| Alt+F4 | Close |
| Super+L | Lock the screen |
| Super+D, Super+Shift+D | Show the background; restore everything that is minimized |
| Super+F11 | Full screen |
| Super+Shift+Space | Next keyboard layout |
| Print, Shift+Print | Screenshot (or part of the screen) to Pictures and to the clipboard, with a sound and a flash |
| Click on a bar launcher | Opens the program, or goes to its window if it is already open. Ctrl+click or the middle button open one more; terminals open one more on every click |
| Volume and brightness keys | Change by 5% and show a percentage bar; volume also plays a short sound |
| Super+Shift+R | Reread the configuration without closing anything |

To change them: Control Panel › Shortcuts. You can replace, disable and create shortcuts for any program.

## Desktops

They are created as you go: there is always an empty one at the end, and the ones left empty go away. To put something **in the
middle** without rearranging the rest: Super+N opens an empty one right after the current one (whatever you open there stays
there), and Super+Shift+N moves the active window to one of its own. The window menu does it too (Send to Desktop › New), as does
right-clicking the desktop number on the bar and, on the screen with all desktops, dropping the window in the gap between two.
For any position: `w31ctl desktop insert 2`.

## Touchpad

With three fingers (or four): right goes to the desktop on the left, left to the one on the right, following your fingers; up
opens the screen with all desktops; down goes back. Turn it off in Control Panel › Mouse › Touchpad.

River only reports these gestures to the window under the pointer, so the window manager reads the touchpad by itself. The
`70-w31-touchpad.rules` rule grants that access to whoever is sitting at the computer, and to the touchpad only: keyboards and mice
remain closed.

## Size and animations

Control Panel › Fonts has the size of the interface (from 100% to 400%, as far as the windows fit the monitor) and font smoothing;
the Options menu of Program Manager also makes it larger and smaller. It applies at once, without closing anything. The first time,
the size is chosen from the density of the screen.

Animations (none, fast, normal, slow) are under Desktop: switching desktops, the screen with all desktops, maximizing and snapping,
and the window that shrinks into its icon when minimized and grows back from it. Focus changes on the first instant; the animation
does not delay the keyboard.

The size of the bar is separate: right-click it › Change Bar Size.

## Control Panel

In the Main group, or Super+I. Color (ready-made schemes and a palette), Fonts, Desktop (pattern and wallpaper), Mouse (speed,
touchpad, pointer colors and size), Keyboard, Shortcuts, Printers, Network (Wi‑Fi, addresses, VPN, hotspot), Bluetooth, Sound (what
plays on each event), Volume, Icons, Displays (drag, resolution, scale, night light), Power, Date/Time, International, Default
Programs, Notifications and System. Each item also opens directly: `w31-control network`.

Appearance, keys, displays, language and default programs apply to **this session only**. Network, printers, Bluetooth, sound, time
zone and computer name belong to the system, so they show up in GNOME too.

**Laptop lid** (Power): suspend, lock or just turn the screen off, on AC and on battery. By default it suspends and asks for the
password on the way back. With another monitor in use, closing the lid only turns off the built-in screen, and its windows move to
the other one. systemd does the suspending; the session only takes over the lid when you choose something else, and if it fails,
suspending is back in force. If the built-in screen is not called `eDP-…`, say so in `~/.config/w31/env`: `W31_PANEL=…`.

**Power button** (Power): by default it asks: suspend, restart, shut down, lock or exit the session. Before shutting down or
restarting it waits for the programs to close, since one of them may have something to save. With the screen off, the button only
turns it on; with the screen locked, it suspends. If the bar is not running, the system's behavior applies.

**Battery**: shown on the bar if the computer has one, with warnings at 20, 10 and 5%.

**Screen saver** (Desktop): starfield, marquee, colored lines or blank screen; with a password, the screen is already locked
underneath the drawing. Out of the box: stars after 5 minutes, no password.

**Screen turned off by inactivity** (Power): it stays off until someone touches the keyboard or the mouse, also on monitors that
disconnect when they go to sleep and come right back. Until then programs see no monitor at all: the open ones carry on, but foot
does not open a new window.

**Videos and presentations**: programs that ask to keep the screen on are heard (Firefox, Chrome, VLC, mpv, Flatpak programs,
`systemd-inhibit --what=idle`): no saver, no lock, no idle suspend until the video stops. If you locked the screen yourself, it
turns off all the same.

**Notifications**: the list behind the envelope clears itself. A notification leaves it when it is clicked or closed, when the
program withdraws it, when you go to the program's window, or after one hour (from 10 minutes to "Until I clear it"); time away
from the computer does not count.

**Default Programs**: the choice applies to File Manager, to `xdg-open` and to whatever opens files through them. Changing the
Text program also changes the one for source code, if that was the same. It is kept in `~/.config/w31-mimeapps.list`; GNOME keeps
its own choices.

**gpg and ssh passphrases**: typed once, they last until the end of the session. If you set limits in `~/.gnupg/gpg-agent.conf`
(`default-cache-ttl`, `max-cache-ttl`), yours are kept. To forget them earlier: `gpgconf --reload gpg-agent`.

**Accents and compose** in GTK 4 programs depend on `GTK_IM_MODULE=gtk-im-context-simple`, which the session sets. If you use fcitx
or ibus, put yours in `~/.config/w31/env`.

## Terminal: foot dressed as MS-DOS

The default terminal is Ptyxis. For something closer to the mood, `docs/foot.ini` is a ready-made configuration for foot: 80×25,
bitmap letters (Terminus), the 16 VGA colors, an underline cursor, and a light theme like Notepad's on Ctrl+Shift+F10. It is only a
recommendation and is not in the package.

```sh
sudo dnf install foot terminus-fonts
mkdir -p ~/.config/foot && cp docs/foot.ini ~/.config/foot/
```

Then Control Panel › Default Programs › Terminal › Foot: it now applies to Super+Enter, to File Manager and to programs that run
in a terminal.

It is also what we recommend for programs such as Claude Code. Compared using its version 2.1.358:

| | foot, with this configuration | Ptyxis |
|---|---|---|
| Pasting an image | **Ctrl+V** (Ctrl+Shift+V pastes text only) | Ctrl+V or Ctrl+Shift+V |
| Shift+Enter starts a new line | Yes | No: it sends the message |
| Over ssh | `TERM=xterm-256color`: nothing to install on the other side | Same |

The program itself fetches the image, with `wl-paste` (package `wl-clipboard`), so this works for programs running on your computer, not
for those on the other side of an ssh connection. If you already have a `foot.ini`, just add `term=xterm-256color` under `[main]`.

When started from another terminal (`foot top`), foot 1.28 prints `compositor does not implement the xdg-toplevel-icon protocol`. It is only a
warning and nothing stops working: river does not have this protocol, which gives each window an icon of its own. `foot.ini` has no option to
silence it; a line in `~/.bashrc` does, and real errors still show up:

```sh
alias foot='foot --log-level=error'
```

## Power consumption

When idle, the desktop does not wake the processor: no internal clock, animation or polling, just the minute change on the bar and a
look at the battery every two minutes (changes are announced by UPower). Whatever is minimized, on another desktop, behind a
maximized window or on a screen that is off is not drawn.

Measured in a virtual machine, in milliseconds of processor per second (10 = 1% of a core) and wakeups per second:

| Situation | w31 (everything that is ours) | river | frames/s |
|---|---|---|---|
| Idle, with or without programs open | 0.03 · 0.3 | 0.03 · 0.8 | 0 |
| Typing in a terminal | 0.1 · 0.4 | 8 · 124 | 5 |
| Finger moving on the touchpad | 4.7 · 49 (0 with gestures off) | 4 · 48 | 0 |
| Dragging a window | 2 · 34 | 300 · 605 | 26 |
| Terminal scrolling non-stop, in view | 0 | 260 · 810 | 36 |
| The same, minimized, covered or on another desktop | 0 | 0 to 3 | 0 |
| Screen with all desktops open, nothing moving | 0 | 0 | 0 |
| A notification on screen, dialogs open | 0 to 2 | 0 to 7 | 0 to 1 |
| Screen saver, on AC / on battery | 24 to 36 | 140 to 540 | 30 to 60 / 15 to 30 |
| "Blank screen" saver, screen off | 0 | 0 | 0 |

River draws without a graphics card there; on a real computer it uses much less than that. On the same machine, idle, `gnome-shell`
wakes up 5 to 7 times per second and uses 0.7 to 2.6 ms.

What really costs power is a lit screen. On battery: a blank screen instead of a drawing as the saver, turning the screen off
sooner, and choosing a time to suspend on battery (Power; out of the box, never).

The MATE password agent and the GTK portal (the file chooser of the browsers), after their first use, wake up twice per second
(0.05 ms): that comes from Fedora's image library (glycin), not from here.

`tests/consumo.py` redoes the table; `tests/power1.py` fails if any part goes back to wasting power.

## The original icons and sounds

The package ships nothing from Microsoft. If you own a copy of Windows 3.1, 3.11 or NT 3.51 you can use what is in it: Control
Panel › Icons (or Sound) › **Bring from Windows 3.1**, and point to the `WINDOWS` folder, the installation floppies, images of them
(`.img`), or a `.zip`, `.7z` or `.iso` with that. The files are copied to `~/.local/share/w31/win31`, read as data and never executed.
From then on each icon can be changed by hand, including that of any program, in Properties › Change Icon.

## File Manager

In the Main group, or Super+E. The windows, the tree, the drives and the keys (F7 moves, F8 copies, Tab switches sides) are those of
1992. The rest is from today: thumbnails, trash with restore and undo, back and forward, search by name and content, batch rename,
zip/tar/7z, network drives (`\\server\folder`, sftp, ftp, WebDAV), bookmarks, recent files, USB drives and dragging between
programs. Bookmarks are shared with Nautilus (`~/.config/gtk-3.0/bookmarks`), and the browser's "show in folder" opens here.

## Manuals

`man w31` is the starting point: keys, mouse and the list of the other pages. There is one for each program, including those the session
calls by itself, and two for the settings: `man w31.ini` and `man w31-wm.ini`. They are in English and in Portuguese, following the
language of the session.

## Configuration

Everything is in `~/.config/w31/` (Control Panel writes almost all of it):

- `wm.ini` — colors, wallpaper, `zoom`, `smooth-fonts`, `animation`, shortcuts, background menu, `[input]`
- `colors.ini`, `schemes.ini`, `pointer.ini` — colors in use, saved schemes, pointer colors
- `displays.ini`, `night.ini`, `power.ini`, `session.ini` — displays, night light, lock and suspend, language
- `saver.ini`, `sounds.ini`, `icons.ini`, `mines.ini` — screen saver, sounds, replaced icons, Minefield best times
- `bar.ini` — launchers on the bar (or right-click it › Customize), clock format, notifications
- `fileman.ini` — views, open windows and servers of File Manager
- `../w31-mimeapps.list` — default programs of this session
- `progman.ini` — the groups (written by Program Manager itself)
- `env` — session variables (those of your `~/.bash_profile` count too): `W31_THEME=0` turns off the gray in applications, `W31_IDLE=900` is the number of seconds until locking, unless `power.ini` says otherwise (0 disables it), `XKB_DEFAULT_LAYOUT=…`
- `autostart` — an executable called on login
- `lock` — an executable that replaces swaylock

## Known limits

- GTK 4/libadwaita and GTK 3 applications turn gray and beveled, but they are still themselves. Telegram and OBS use their own themes.
- Opening GTK programs from a terminal prints "Mapped file … as a resource overlay" lines: that is the theme, and it is harmless.

## Where things are

| Folder | What is in it |
|---|---|
| `src/wm` | The window manager: windows, desktops, overview, animations, gestures, shortcuts and the `w31ctl` socket |
| `src/progman`, `src/fileman`, `src/control` | Program Manager, File Manager, Control Panel (one file per subject) |
| `src/bar` | The bar and what it serves: notifications, tray, battery, volume and brightness, lid, night light, keep-the-screen-on requests |
| `src/saver`, `src/mines`, `src/share` | Screen savers, Minefield, the sharing window |
| `src/common` | The shared library: drawing, menus, dialogs, inner windows (MDI), icons, reading of Windows 3.1 files |
| `man/` | The manual pages in English; those in Portuguese are in `man/pt` |
| `session/` | The session scripts: startup, lock, theme for GTK and Qt programs, sounds, screenshot |
| `data/`, `tools/` | Icons, sounds, themes and factory defaults; the programs that generate the icons and the sounds |
| `protocol/` | The river and wlroots Wayland protocols |
| `video/` | The scripts that record and assemble the presentation video |
| `packaging/` | The RPM and the xdg-desktop-portal-wlr fix |
| `tests/`, `vm/` | The suites and the virtual machines they run in |

Code comments are in Portuguese. Each interface text is written in both languages in the same place: `_("Open", "Abrir")`.

## Tests

Every change comes with a test. `meson test -C build` runs the ones that need no screen, and building the RPM runs them too: if one
fails, there is no package. The others use the real desktop, with keyboard and mouse, in disposable virtual machines:

```sh
vm/setup.sh                 # once: downloads Fedora and prepares the VM disk
NOGL=1 vm/run.sh 0 1 2      # starts three
NOGL=1 tests/run.sh         # builds, installs and runs everything
vm/stop.sh
```

The walkthrough, what each suite covers and how to write a new one are in [docs/testing.md](docs/testing.md).

Not affiliated with Microsoft and uses none of its art: every icon and drawing was redone.

GPL-3.0-or-later. The protocols in `protocol/` carry the licenses stated in each file.
