# A Windows 3.11 / NT 3.51 style desktop on Linux: proposal

**English** · [Português](proposal.pt-BR.md)

Date: 2026-12-22. **Approved and implemented**; how to use it is in the [README](../README.md). This text stays as a record of why
things were chosen.

What changed since the proposal: the status area became the floating bar (the author's idea, like the one in Office); the double
title of Emacs and the buttons of libadwaita applications were solved by the session's theme, without touching anybody's
configuration; locking uses swaylock; and xdg-desktop-portal-wlr 0.9.0 needed a fix (`packaging/xdpw-retry-timer.patch`).

## Recommendation

Do not customize GNOME or XFCE, and do not write a compositor from scratch. Use **River** (a Wayland compositor already packaged in
Fedora 45) unmodified, and write on top of it:

| Part | What it is |
|---|---|
| **Window manager** | Frames, control menu, minimized icons, Alt+Tab, virtual desktops, overview |
| **Program Manager** | A normal application with inner group windows (MDI), fed by the installed `.desktop` files |
| **Session services** | Notifications, status area, chooser for screen sharing, screen lock |
| **Session** | An entry in GDM next to GNOME, a systemd target, portal configuration, GTK/Qt themes |

In River, the compositor (video, input, XWayland, capture) and the window manager are separate processes. We only write the second
one, which is exactly where the "face" of Windows 3.1 lives.

## Alternatives

| Path | Why it is not the first choice |
|---|---|
| GNOME extension | Mutter does not draw frames on Wayland windows; it would have to be forced from outside and redone at every release |
| KDE/KWin + own decoration | **Plan B.** Overview and portal ready-made, but it brings KDE along and limits behavior. Not tested here |
| XFCE / progman / FROG | They depend on X11. XFCE's Wayland compositor (xfwl4) is still at an early stage |
| labwc with a theme | Frames limited to its theme format; icons and overview would require a fork |
| Own compositor | Full control, but years of work on things that have nothing to do with Windows 3.1 |

## What was tested (Fedora 45 VM, River 0.5.1, GPU through virgl)

| Requirement | Result |
|---|---|
| 3.1 frame on any application | OK: Firefox, Chromium, Emacs, Telegram, Ptyxis, OBS, KWrite, xterm (X11) |
| Screen sharing in Firefox and Chromium | OK, through the portal |
| OBS screen capture | OK, PipeWire, 30/30 FPS |
| Portal: capturing one window, visible or on another desktop | OK with a test client (not tested from the browsers or OBS) |
| Minimizing to an icon on the desktop | OK |
| Overview with 4 live desktops | OK, including windows on other desktops |
| WM killed with `kill -9` | OK: applications stay alive and the new WM takes the windows over |

### Problems found

1. **Capturing only the Firefox window** brings a black strip at the top and on the left. The same happens on labwc, so it is not
   River's fault (it is wlroots, or Firefox with it). In the overview it can be cropped; when sharing only that window, it needs a
   fix in wlroots. Sharing the whole screen is not affected.
2. **Emacs (GTK3) shows a double title.** `(add-to-list 'default-frame-alist '(undecorated . t))` solves it (tested with the
   equivalent frame parameter). Other common GTK3 applications will have the same problem.
3. **libadwaita applications** keep their inner bar, which now looks like a toolbar. Their own close/minimize buttons showed up in
   the text editor and not in Ptyxis; it remains to make sure they always go away.
4. **The session must export `XDG_SESSION_TYPE=wayland` and activate `graphical-session.target`.** Without that the browsers share a
   black screen, or the portal does not even start.

### Not tested

Real hardware, more than one monitor, fractional scaling, notifications, screen lock, games.

## Risks

- River **forbids contributions made with AI**, bug reports included, and their list of WMs does not accept them either. We may use
  it normally, but any patch or report would have to be written by a person.
- River is young in this architecture (0.4 came out in 2026), although it promises a stable protocol.
- The contents of applications (Firefox, Telegram) remain modern. Themes bring GTK and Qt closer, but not 100%.

## Suggested phases

1. **A WM usable every day:** move, resize, control menu, Alt+Tab, desktops, icons, shortcuts.
2. **Program Manager:** groups, icons, dragging, properties, File > Run, detection of installed applications.
3. **Modern things:** overview, notifications, status area, sharing chooser.
4. **Finish:** GDM entry, lock, GTK/Qt themes, RPM package.

## Folders

- `docs/`: this text and pictures (`docs/img/1` to `6` are from the prototype).
- `vm/`: Fedora 45 VM (`run.sh` starts it, `ssh.sh` gets in, `inp.py` simulates mouse and keyboard).
- The throwaway prototype and the third-party sources used for study were left out of the repository; the list is in the
  [history](../HISTORY.md).
