#!/usr/bin/python3
# DENTRO da VM, como root: um touchpad de mentira (multitoque). Le comandos de /run/touchpad:
#   swipe <dedos> <dx> <dy> [ms] [parado]    arrasta aquele tanto de milimetros, em tantos ms, e fica parado antes de soltar      hold <dedos>   so encosta e solta
import fcntl, os, struct, time
SYN, KEY, ABS = 0, 1, 3
SLOT, TX, TY, ID = 0x2f, 0x35, 0x36, 0x39
LEFT, TOUCH, FINGER = 0x110, 0x14a, {1: 0x145, 2: 0x14d, 3: 0x14e, 4: 0x14f}
f = os.open('/dev/uinput', os.O_WRONLY)
for t in (KEY, ABS): fcntl.ioctl(f, 0x40045564, t)
for k in (LEFT, TOUCH, *FINGER.values()): fcntl.ioctl(f, 0x40045565, k)
fcntl.ioctl(f, 0x4004556e, 0)                # INPUT_PROP_POINTER
fcntl.ioctl(f, 0x4004556e, 2)                # INPUT_PROP_BUTTONPAD
R = 40                                       # pontos por milimetro
def absinfo(code, top, res=0): fcntl.ioctl(f, 0x401c5504, struct.pack('<HHiiiiii', code, 0, 0, 0, top, 0, 0, res))
for c, m in ((0, 110), (1, 70), (TX, 110), (TY, 70)): absinfo(c, m * R, R)
absinfo(SLOT, 4); absinfo(ID, 65535)
fcntl.ioctl(f, 0x405c5503, struct.pack('<4H80sI', 0x18, 0x6cb, 0x7e7e, 1, b'W31 Test Touchpad', 0))
fcntl.ioctl(f, 0x5501)
serial = 0
def ev(*e):
    for t, c, v in (*e, (SYN, 0, 0)): os.write(f, struct.pack('<qqHHi', 0, 0, t, c, v))
def swipe(n, dx, dy, ms=290, stay=30):
    steps = max(6, int(ms / 12)); dt = ms / steps / 1000
    global serial
    x0, y0 = 55 - dx / 2 - 10 * (n - 1), 35 - dy / 2
    def at(k): return [(int((x0 + 20 * i + dx * k / steps) * R), int((y0 + dy * k / steps) * R)) for i in range(n)]
    down = []
    for i, (x, y) in enumerate(at(0)): serial += 1; down += [(ABS, SLOT, i), (ABS, ID, serial), (ABS, TX, x), (ABS, TY, y)]
    ev(*down, (KEY, TOUCH, 1), (KEY, FINGER[n], 1), (ABS, 0, at(0)[0][0]), (ABS, 1, at(0)[0][1])); time.sleep(.05)
    for k in range(1, steps + 1):
        ev(*[e for i, (x, y) in enumerate(at(k)) for e in ((ABS, SLOT, i), (ABS, TX, x), (ABS, TY, y))], (ABS, 0, at(k)[0][0]), (ABS, 1, at(k)[0][1])); time.sleep(dt)
    time.sleep(stay / 1000)
    ev(*[e for i in range(n) for e in ((ABS, SLOT, i), (ABS, ID, -1))], (KEY, TOUCH, 0), (KEY, FINGER[n], 0))
if not os.path.exists('/run/touchpad'): os.mkfifo('/run/touchpad')
os.chmod('/run/touchpad', 0o666)
while True:
    with open('/run/touchpad') as p:
        for l in p:
            w = l.split()
            try:
                if w and w[0] == 'swipe': swipe(int(w[1]), *map(float, w[2:]))
                if w and w[0] == 'hold': swipe(int(w[1]), 0, 0)
            except Exception as e: print('erro:', e, flush=True)
            time.sleep(.15)
