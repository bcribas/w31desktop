# DENTRO da VM (root): gasto.py segundos -> por programa: ms de CPU e quantas vezes entrou em execucao, por segundo; e quadros mandados a tela por segundo.
import glob, json, sys, time
T = '/sys/kernel/tracing/'; EV = T + 'events/virtio_gpu/virtio_gpu_cmd_queue/'
def w(f, t):
    try: open(f, 'w').write(t); return True
    except OSError: return False
def snap():
    d = {}
    for p in glob.glob('/proc/[0-9]*/task/[0-9]*/schedstat'):
        try: r, _, n = open(p).read().split(); c = open(p.rsplit('/', 3)[0] + '/comm').read().strip(); a = open(p.rsplit('/', 3)[0] + '/cmdline').read()
        except (OSError, ValueError): continue
        if a: d[p] = (c, int(r), int(n)) # sem linha de comando: e' do kernel
    return d
s = float(sys.argv[1]); w(T + 'trace', ''); w(EV + 'filter', 'type == 0x104') ; ok = w(EV + 'enable', '1') and w(T + 'tracing_on', '1') # 0x104: RESOURCE_FLUSH
a = snap(); t = time.time(); time.sleep(s); b = snap(); t = time.time() - t; w(EV + 'enable', '0')
n = sum('virtio_gpu_cmd_queue' in l for l in open(T + 'trace')) if ok else -1; r = {}
for p, (c, x, k) in b.items():
    _, x0, k0 = a.get(p, (c, 0, 0)); v = r.setdefault(c, [0, 0]); v[0] += (x - x0) / 1e6 / t; v[1] += (k - k0) / t
print(json.dumps({'quadros': round(n / t, 2), 'gasto': {c: [round(v[0], 3), round(v[1], 2)] for c, v in r.items() if v[1]}}))
