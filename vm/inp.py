#!/usr/bin/env python3
# entrada real na VM via QMP: inp.py click X Y | dbl X Y | drag X1 Y1 X2 Y2 | move X Y | key a [ctrl-a] | shot arq.ppm   (coordenadas 1600x1000)
import socket, json, sys, os, time
W, H = 1600, 1000
s = socket.socket(socket.AF_UNIX); s.connect(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'qmp%s.sock' % os.environ.get('W31VM', '0'))); f = s.makefile('rw')
def q(c, **a):
    f.write(json.dumps({'execute': c, 'arguments': a}) + '\n'); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r: return r['return']
        if 'error' in r: sys.exit(str(r['error']))
f.readline(); q('qmp_capabilities')
def ev(*e): q('input-send-event', events=list(e)); time.sleep(.03)
def mv(x, y): ev({'type': 'abs', 'data': {'axis': 'x', 'value': int(x * 32767 / W)}}, {'type': 'abs', 'data': {'axis': 'y', 'value': int(y * 32767 / H)}})
def bt(d): ev({'type': 'btn', 'data': {'button': 'left', 'down': d}})
c, a = sys.argv[1], sys.argv[2:]
if c == 'key':
    for k in a: q('send-key', keys=[{'type': 'qcode', 'data': x} for x in k.split('-')]); time.sleep(.12)
elif c == 'shot': q('screendump', filename=os.path.abspath(a[0]))
else:
    n = list(map(float, a)); mv(n[0], n[1]); time.sleep(.05)
    if c in ('click', 'dbl'): bt(True); bt(False)
    if c == 'dbl': bt(True); bt(False)
    if c == 'drag':
        bt(True)
        for i in range(1, 13): mv(n[0] + (n[2] - n[0]) * i / 12, n[1] + (n[3] - n[1]) * i / 12)
        bt(False)
