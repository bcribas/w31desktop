#!/usr/bin/python3
# DENTRO da VM, como root: uma tampa de laptop de mentira. Le 1 (fecha) e 0 (abre) de /run/tampa
import fcntl, os, struct
f = os.open('/dev/uinput', os.O_WRONLY)
fcntl.ioctl(f, 0x40045564, 5)   # UI_SET_EVBIT EV_SW
fcntl.ioctl(f, 0x4004556d, 0)   # UI_SET_SWBIT SW_LID
fcntl.ioctl(f, 0x405c5503, struct.pack('<4H80sI', 0x19, 0, 5, 0, b'Lid Switch', 0))  # UI_DEV_SETUP
fcntl.ioctl(f, 0x5501)          # UI_DEV_CREATE
if not os.path.exists('/run/tampa'): os.mkfifo('/run/tampa')
os.chmod('/run/tampa', 0o666)
while True:
    with open('/run/tampa') as p:
        for l in p:
            for t, c, v in ((5, 0, int(l)), (0, 0, 0)): os.write(f, struct.pack('<qqHHi', 0, 0, t, c, v))
