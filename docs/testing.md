# Tests

**English** · [Português](testing.pt-BR.md)

The rule of the project: **every change brings a test, which stays and runs on the versions that follow**. There are two layers:

| Layer | Where it runs | What it checks |
|---|---|---|
| No screen (`tests/unit`) | On your computer, in the VM and when building the RPM | Reading of files, including deliberately broken ones; Minefield rules; battery; savers; monitor settings; session scripts; whether icons, sounds, texts, shortcuts and documentation agree with each other; whether the manuals tell everything the programs accept |
| With a screen (`tests/*.py`) | In virtual machines | The real desktop, used with keyboard and mouse, with everyday programs open |

Nothing in the screen suites touches your computer: they build, install and restart the session inside the VMs, which only listen on
`127.0.0.1`. Test names and messages are in Portuguese: `ok` is a pass, `FALHOU` is a failure, `falhas` is the number of failures.

## In short

```sh
vm/setup.sh                 # only once
NOGL=1 vm/run.sh 0 1 2      # starts three VMs
NOGL=1 tests/run.sh         # everything; or just some: tests/run.sh wm1 bar1
vm/stop.sh                  # shuts all of them down; or just some: vm/stop.sh 0 1
```

## The tests without a screen

With the dependencies from the [README](../README.md#install-fedora-45) installed:

```sh
meson setup build && meson test -C build --print-errorlogs
```

To look for memory errors at the same time (needs `libasan` and `libubsan`), `meson setup build -Db_sanitize=address,undefined`. That is how
they run in the VM.

## Preparing the VMs

The computer needs KVM and these packages, about 20 GB of free disk and 5 GB of memory for each running VM:

```sh
sudo dnf install qemu-system-x86 qemu-img genisoimage openssh-clients curl python3-pillow
vm/setup.sh
```

`vm/setup.sh` downloads the Fedora Cloud 45 image, verifies its checksum, creates an SSH key just for this and installs in the VM what the
suites use (the list is in `vm/provision.sh`). It takes about 5
minutes, plus the download; if it stops halfway, run it again. In the end, `vm/` has:

| File | What it is |
|---|---|
| `base.qcow2` | Fedora as it came. VM 3 starts from it, to test the package on a clean system |
| `disk.qcow2` | The same with everything installed. Never started directly: VMs 0 to 2 are layers on top of it |
| `d0.qcow2`, `d1.qcow2`… | What each VM changed. Can be deleted while the VM is off: the next one starts from scratch |

Disks, key and logs stay out of git.

## Running

| Command | What it does |
|---|---|
| `vm/run.sh 0 1 2` | Starts the VMs. Without a number, only VM 0 |
| `tests/run.sh` | Builds in the running VMs, runs the tests without a screen, restarts the sessions and splits the suites among them |
| `tests/run.sh wm1 bar1` | Only these suites. The full run takes about 13 minutes on three VMs |
| `VMS="1" tests/run.sh net1` | Only in that VM |
| `vm/sync.sh 0` | Only copies and builds |
| `W31VM=1 vm/ssh.sh` | Gets into VM 1 (user `dev`, with passwordless `sudo`) |
| `vncviewer 127.0.0.1:5931` | Watches the screen of VM 0; VM 1 is `5932`, and so on |

`NOGL=1` draws without your computer's graphics card. It is slower on screen but always the same, and it is how the suites are run before each
package. Without it, the VM uses the card through virgl; that is worth doing for `share1`, `obs1` and `anim1` when a change is about drawing or
capture.

A single suite, without rebuilding or restarting the session, while you write it: `W31VM=0 python3 tests/wm1.py`. Whatever is new in the code
has to reach the VM first: `vm/sync.sh 0 && W31VM=0 vm/ssh.sh 'bash ~/w31/tests/guest-session.sh'`.

## Reading the result

`tests/run.sh` shows one line per suite and only the failures:

```
== menu1 (vm1, 42s): 38 ok, 0 falhas
== osd1 (vm0, 44s): 22 ok, 3 falhas
FALHOU diminuir: 50%, com o som   (95, ['tick.wav'])
```

What was found instead of the expected value goes at the end, in parentheses. The full output is in `tests/out/<suite>.log`, the screen at the
moment of each failure in `tests/out/falhou-<suite>-N.png`, and the pictures the suite takes along the way in `tests/out/*.png`. In the VM,
`~/w31.log` is what the session wrote.

Every suite ends with two checks that do not depend on it: no program misused memory (everything is built with ASan and UBSan) or the Wayland
protocol, and no dialog that was opened had clipped text, a control outside the window or a repeated Alt letter (`W31_FITS`).

The suites count on a 1600×1000 screen and an interface in English; `pt1` repeats the dialogs in Portuguese.

## What each suite covers

| Suite | Subject |
|---|---|
| `wm1` `wm2` `wm3` | Windows, keyboard, menus, Task List, desktops, dialogs, full screen, X11 |
| `win1` `ins1` `ov12` | Where windows stay, halves and quarters; a new desktop between two; 12 live desktops |
| `edge1` `edge2` `alt1` | Dragging to the edge of the screen, with one monitor and with two; Alt+Tab and Alt+Esc |
| `menu1` `zoom1` `anim1` `anim2` `min1` `min2` | Menus with the mouse, interface size, animations, minimizing and restoring |
| `gest1` `keys1` | Touchpad gestures (simulated), shortcuts and arrangements |
| `pm1` `pm2` `exec1` | Program Manager, Run, changing icons, the surprise |
| `fm1` `fm2` `fm3`* | File Manager; in `fm3`, network folders and a USB drive |
| `ctl1` `ctl2` `ctl3` `net1`* `mon2` `dflt1` | Control Panel; in `net1`, simulated Wi‑Fi and a printer; two monitors; OK without touching anything changes nothing |
| `en1` `pt1` | Every dialog in English and in Portuguese |
| `bar1` `bar2` `bar3` `note1` `osd1` `bat1` | Bar and its launchers, notifications, volume and brightness, battery (simulated) |
| `sav1` `lock1` `awake1` | Savers, lock, a video that keeps the screen on |
| `share1` `xdpw1` `obs1` `shot1` | Screen sharing in Firefox, Chromium and OBS; screenshots |
| `theme1` `dark1` `csd1` `xdg1` `foot1` | Other people's programs: theme, dark mode, frames and accents, default programs, the foot configuration |
| `snd1` `imp1` `mines1` `gpg1` | Sounds, bringing from Windows 3.1, Minefield, gpg and ssh passphrases |
| `ses1` `conf1` `out1` | Crashes of river and of the window manager, configuration folder replaced, a monitor that goes away |
| `man1` | What the manuals promise on the command line: exit codes, output of `w31ctl`, examples |
| `hot1` `off1` `mouse1` | The monitor and the only mouse going away and coming back, as those that sleep do; a screen turned off by inactivity stays off, and notifications that arrive meanwhile do no harm |
| `power1` | Idle, nothing wakes the processor |
| `lid1` `pwr1` | Lid and power button. They suspend and restart the VM: they go last |

\* Not in the full run, because they change the network of the whole VM. Run them apart: `VMS="1" tests/run.sh net1 fm3`.

Other tools, which are not suites:

- `tests/consumo.py` redoes the consumption table of the README. It measures the optimized build, so first:
  `W31VM=0 vm/ssh.sh 'W31_BUILD=build-rel bash ~/w31/tests/guest-session.sh'`.
- `tests/ctlshots.py` and `tests/fmshots.py` take pictures of Control Panel and File Manager, to check by eye.
- `tests/capa.py` redoes the cover picture of the READMEs, in both languages.
- `tests/tela.py name` takes a picture of the VM's monitor from outside, even with no session open.

## Testing the package

```sh
packaging/build-in-vm.sh                                 # builds the RPM in VM 0 (with the tests without a screen) and fetches it
tests/upgrade.sh packaging/out/w31-NEW.rpm               # installs it on a clean Fedora and enters the session
tests/upgrade.sh packaging/out/w31-NEW.rpm w31-OLD.rpm   # from the old one to the new one, with programs open
```

`tests/upgrade.sh` rebuilds VM 3 every time. With both packages, it checks that windows and desktops stay in place, that the old bar gets along
with the new window manager, that the person's configuration does not change, and that one can leave and enter again.

**Before each version:** raise `Release` and write the `%changelog` in `packaging/w31.spec`; run everything, then `net1` and `fm3`; build the
package; and test the update from the version in use.

## Writing a suite

```python
# What it covers, in one line
# limite: 240 segundos          (time limit in seconds, only if it goes over 170)
from lib import *
backup()                                                   # saves the VM's ~/.config/w31
sh('killapps; w31ctl desktop 1; app a foot; app b foot; waitwin 2')  # a command in the VM, with the functions of tests/env.sh
try:
    key('meta_l-shift-n')                                  # a real keyboard; click(x, y) and drag(...) are the mouse
    s = wait(lambda s: s.cur == 2)                         # waits for it to happen; s has the windows and the current desktop
    check('the window went to a desktop of its own', sum(w.desk == 2 for w in s.wins) == 1, s)
    shot('my-picture')
finally: sh('killapps'); restore()
finish()
```

Add its name to the list in `tests/run.sh`. What needs no screen goes in `tests/unit`: C functions in `base.c`, session scripts in `session.py`,
things that have to agree with each other in `consist.py`.

A new option, action, shortcut, settings key or program makes `manual.py` fail until the pages in `man/` and in `man/pt` tell about it.

What has already cost time:

- Wait for the effect (`wait`, `until`), not for a fixed time. The VMs share the processor.
- Check the real effect (the pixels on screen, the file written, the sound played), not just that the command answered.
- Whatever stays running holds the output of `sh()`: `swaylock -f`, `wl-copy` and the like need `>/dev/null 2>&1`.
- Killing swaylock with KILL leaves the VM locked, as the protocol demands. To start over, `guest-session.sh`.
- A newly created sound device still gets the volume PipeWire had stored. Let it settle before measuring.
- Each suite leaves the VM as it found it: the next one can be any other.

## When something does not work

| Symptom | What to do |
|---|---|
| `a sessao nao subiu` (the session did not start) | The log appears right below. Usually it did not build: `vm/sync.sh 0` shows the errors |
| `vmN nao respondeu` (did not answer) | Look at `vm/qemuN.log` and `vm/serialN.log`. A port in use (2231 + N) or lack of memory are the common cases |
| A VM became strange | `vm/stop.sh`, delete `vm/dN.qcow2` and start it again |
| A failure that shows up once and goes away | Run the suite alone on the three VMs at the same time. If it repeats on one, it is real, in the program or in the test |
