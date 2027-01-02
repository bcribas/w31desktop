# History

**English** · [Português](HISTORY.pt-BR.md)

The project entered git on December 28, 2026, already at package 0.1.0-7. This file tells what came before: what was asked for, what
was decided and what was learned, in the order it happened. From here on, `git log` tells the story. The short list for each package is
in the `%changelog` of `packaging/w31.spec`.

The code, the tests and the texts were written by Claude (Claude Code), from the requests, decisions and daily use of the author.

| When | Package | What came in |
|---|---|---|
| Dec 22 | — | Research, a throwaway prototype and a proposal |
| Dec 23, small hours | 0.1.0-1 | Window manager, Program Manager, bar, notifications, overview, lock, screen sharing |
| Dec 23, morning | 0.1.0-2 | Control Panel, File Manager, window arrangements |
| Dec 23, evening | 0.1.0-3 | Laptop lid |
| Dec 24, small hours | 0.1.0-4 | Battery, power button, screen savers, sounds, Minefield, original icons and sounds, the surprise |
| Dec 24, noon | 0.1.0-5 | The 9 notes from the first use on a laptop: size, gestures, animations, menus |
| Dec 24, afternoon | 0.1.0-6 | Minimize animation, Ptyxis, gpg passphrases, default programs, power consumption |
| Dec 27, evening | 0.1.0-7 | The 8 notes from the second use: notifications, volume and brightness, videos, a desktop in the middle, screenshots |

## December 22: the idea

The request: the interface of Windows 3.11, "with the simple window manager and the program manager", on a Linux of today. It had to
share the screen from the browser and from OBS, have several desktops, a screen showing all of them, and notifications. And, before
rushing into it, think about how, ask questions and test in a virtual machine.

A GNOME extension, KWin, XFCE, labwc with a theme and an own compositor were compared.
[river](https://codeberg.org/river/river) was chosen: in it the compositor and the window manager are separate processes, and only the
second one had to be written. A throwaway prototype showed that what could sink the idea worked: frames on any program, screen sharing in
Firefox, Chromium and OBS, live desktops in the overview, and a window manager that can crash without taking the programs along. The
comparison is in the [proposal](docs/proposal.md).

Decisions by the author, still in force:

- Frames and Program Manager faithful to 3.1; GTK and Qt programs get an approximate gray.
- Clock, volume, network and launchers on a **floating bar**, like the one Microsoft Office installed on Windows 3.1. Not a fixed bar.
- Closing Program Manager ends the session, after confirmation.
- Pixels at their original size, with the option to enlarge.
- Dynamic desktops: there are 10 to 12 at peak, and the overview has to cope.
- C, on top of unmodified river.
- Personal use, maybe public someday: no art and no names from Microsoft.

## December 23: 0.1.0-1 to 0.1.0-3

**0.1.0-1.** The whole desktop standing. The group windows of Program Manager are drawn by the program itself (Wayland does not allow an
ordinary window inside another), with the same function that draws the frames of the outer windows. Found along the way:
xdg-desktop-portal-wlr 0.9.0 sometimes crashes when a share ends; the one-line fix is in `packaging/`.

**0.1.0-2.** The Main group, with what was missing to never need to go back to GNOME: a Control Panel (colors, shortcuts, printers,
network and the rest) and a File Manager with the windows and keys of 1992 and the features of Nautilus. The shortcuts that arrange
windows came in. A rule that stayed: appearance, keys and default programs apply to this session only, and GNOME remains as it was.

**0.1.0-3.** Before installing on a laptop, the question: what if the lid is closed? systemd already suspended, but with an external
monitor the inner screen would stay lit, with windows stuck on it. The choice of what to do went into Power.

## December 24: 0.1.0-4 to 0.1.0-6

**0.1.0-4.** From a list of ideas to bring the mood back, the author picked the screen savers, Minefield, the sounds, the option of using
icons and sounds from one's own copy of Windows 3.1, and the hidden surprise; and, for the laptop, the battery and the question on the
power button. Solitaire, the MS-DOS Prompt and the Accessories were left out.

This is where the rule of the project comes from: **every change brings a test, which stays and runs on the versions that follow**. The
first full test runs found 15 pairs of buttons with the same Alt letter, an Enter that reopened the previous window, and leftovers from a
crashed session getting in the way of the next one. Since then every dialog checks itself during the tests, in both languages.

**0.1.0-5.** The first use on a real laptop yielded nine notes:

| Note | What changed |
|---|---|
| Double-clicking the control box did not always close | A larger target, and the second click tolerates some drift |
| Menus and lists only closed by choosing something or with Esc | They close when clicking outside or again on the same place |
| Small, jagged interface | From 100% to 400%, at once, with smooth letters |
| Changing a setting sent the windows to desktop 1 | The configuration is reread without restarting anything, and a new window manager puts each window back on its desktop |
| Touchpad gestures were missing | Three fingers switch desktops and open the screen with all of them |
| "About" of GNOME programs unreadable | Theme fixed, in dark mode too |
| Only part of the bar changed size | All of it does |
| Animations were missing | When switching desktops, opening the screen of desktops, maximizing and snapping; they can be turned off |
| Quarters of the screen and an arrangement of everything were missing | Super+Ctrl+U/I/J/K, and Super+T shows everything that is not minimized |

**0.1.0-6.** Requests from daily use: the minimize animation, "Windows 3.11 did that"; Ptyxis, which ignored the compose key and whose title
bar did not always respond; gpg, which forgot the passphrase quickly; the preferred program, which `xdg-open` did not follow; and a
minimized icon that landed on top of Program Manager. The Ptyxis problem was ours: GNOME programs have an invisible border around
them, and it covered our title bar.

There was also the request to measure consumption, because the desktop "needs to be as light as possible, so as not to waste energy managing
windows". Out went a battery reading every 20 seconds, notifications that kept waking the processor, a touchpad read even with
gestures off, and thumbnails that never rested. The table is in the [README](README.md#power-consumption), and a test fails if anything
goes back to wasting power.

An own terminal, with several windows inside one, was considered and postponed: Ptyxis stays.

## December 27: 0.1.0-7

The second use on the laptop yielded eight notes:

| Note | What changed |
|---|---|
| Run did not look in `~/.local/share/applications` | It does, subfolders included, and searches keywords too. The session now loads the login profile, as GNOME does, and `~/.local/bin` with it |
| Screenshots gave no sign | A sound and a flash; and a notification if it fails |
| Notifications piled up | The list clears itself |
| Volume changed without feedback | A percentage bar and a short sound |
| So did brightness | The same bar, without sound; and it never reaches zero |
| The screen saver came on in the middle of a video | Programs that ask to keep the screen on are heard |
| No way to open a desktop between two others | Super+N, Super+Shift+N, menus, or dropping the window in the gap |
| A retro configuration for foot | `docs/foot.ini`, as a recommendation only |

The tests found two more defects: a program uninstalled and installed again did not return to Program Manager, and the volume keys went
dead between updating the package and leaving the session.

## December 28 to 30: 0.1.0-8 to 0.1.0-11

0.1.0-8 brought the repository and the documentation in English. 0.1.0-9 made the refresh rate chosen in Displays take effect, and was the first
one published. A day of use on a desktop computer, with an HDMI monitor and a Bluetooth mouse, yielded five more notes, answered in 0.1.0-10:

| Note | What changed |
|---|---|
| Windows slip off the screen when dragged | The edge holds them a little, and lets go if you insist. With the pointer on the edge, a frame shows the half or quarter where the window will snap |
| foot does not paste images into Claude Code | It does, with Ctrl+V; it is Ptyxis that also accepts Ctrl+Shift+V, by accident. The recommended configuration says so, and uses a `TERM` that every computer knows |
| Alt+Tab goes through minimized windows | Not anymore, and neither does Alt+Esc. A border shows where the focus is going |
| After the lock, the monitor comes back at 59 Hz | The monitor disconnects when it sleeps. The saved arrangement was requested before it was ready; now it waits, and insists |
| The window manager stopped answering the mouse | The Bluetooth mouse slept and came back as another device, and we kept listening to the old one. The same went for our programs and the savers |

And, with 0.1.0-10 installed, two more, answered in 0.1.0-11:

| Note | What changed |
|---|---|
| foot on the bar does not open a new window on every click | The bar went to the window already open. For terminals, every click now opens one more; other programs stay as they were |
| `foot top` prints a warning about `xdg-toplevel-icon` | It comes from foot, about something river does not have, and does no harm. The README shows how to silence it |

## January 1, 2027: 0.1.0-12 and 0.1.0-13

The monitor, turned off by inactivity, came back on a few seconds later, showing the screen saver. It is the same monitor that disconnects
when it sleeps: when it returns, river sees a new monitor, and new monitors start on. Turning it off again would not help, since that
instant of signal already wakes it. Now the window manager holds the answer river waits for before lighting it, until someone touches the
keyboard or the mouse.

Then the manuals: one page for each program, two for the settings files and one to start from, `man w31`. They were written from what the
code accepts, not from the README, and a test compares the two from now on: every option, action, shortcut, settings key and variable has
to be there, in both languages, and nothing that no longer exists.

## January 2, 2027: 0.1.0-14

The session crashed, and it was the fault of 0.1.0-12. While the window manager holds the answer that would light the screen, river does not
remove from its list the monitors that are gone. One disconnection did no harm; that day the monitor disconnected two more times in the dark,
and the next notification was placed on a monitor that no longer existed, where river aborts. Now the window manager leaves an empty window,
which never appears, on each monitor it keeps dark. River closes it the moment the monitor goes away, and that is the signal to let river clean
its list and to hold again, without lighting anything. Our notifications also wait until there is a monitor.

The test written for this found a second crash: with a notification on the screen when the monitor went away, the next one brought the bar down.

## What was learned

- **No internal clock.** No process that stays open uses a periodic timer: just one alarm, for the next thing that is due.
- **No gdk-pixbuf in a process that stays open.** On Fedora it loads images through glycin, which from then on wakes up twice per second
  forever. Thumbnails are made in a process that ends.
- **River only reports gestures to the window under the pointer.** That is why the window manager reads the touchpad by itself.
- **An idle inhibitor on Wayland needs a surface on screen.** The one on the bar serves every program that asks through D-Bus, and is
  released when the screen is locked.
- **After an update, the bar is the old one and the window manager may be the new one.** What one sends to the other has to work with the
  previous version on the other side.
- **Devices come and go.** A wireless mouse that sleeps, or a monitor that turns off, disappears from Wayland and comes back as another object.
  Everything kept from the old one has to be requested again.
- **River only lights a new monitor after the window manager answers**, and it waits with no time limit. Locking the screen and noticing that
  someone is back do not depend on it.
- **River accepts neither contributions nor bug reports made with AI.** Nothing from here should be sent there.

## Not yet seen on real hardware

The tests use simulated devices: touchpad, lid, battery, brightness, Wi‑Fi and Bluetooth. The original icons and sounds were only tested
with files fabricated in the same format. Consumption was measured in a virtual machine, without a graphics card.

## Sources consulted

The prototype and these sources, used for study or as a visual reference, were left out of the repository (the commit is that of the copy
consulted):

| Project | Commit |
|---|---|
| [river](https://codeberg.org/river/river), and the [wiki](https://codeberg.org/river/wiki) | `2ea74a2`, `39e6b04` |
| [tinyrwm](https://codeberg.org/river/tinyrwm) | `c3aceb3` |
| [labwc](https://github.com/labwc/labwc) | `907c695` |
| [xdg-desktop-portal-wlr](https://github.com/emersion/xdg-desktop-portal-wlr) | `670b588` |
| [progman](https://github.com/jcs/progman) | `696aedc` |
| [FROG](https://github.com/arthurchoung/FROG), [HOTDOG](https://github.com/arthurchoung/HOTDOG) | `45ffce0`, `4c7ce3d` |
