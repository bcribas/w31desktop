# Captura o que sai no monitor da VM, via VNC (nao depende do grim nem de sessao): W31VM=3 python3 tests/tela.py nome
import os, socket, struct, sys, time
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def tela(name, vm=int(os.environ.get('W31VM', 0))):
    s = socket.create_connection(('127.0.0.1', 5931 + vm), 5); s.settimeout(8); f = s.makefile('rb')
    f.read(12); s.sendall(b'RFB 003.008\n'); n = f.read(1)[0]; f.read(n); s.sendall(b'\1'); f.read(4); s.sendall(b'\1')
    w, h = struct.unpack('>HH', f.read(4)); f.read(16); f.read(struct.unpack('>I', f.read(4))[0])
    s.sendall(struct.pack('>BxH', 2, 2) + struct.pack('>ii', 0, -223)) # raw + DesktopSize
    im = Image.new('RGB', (w, h)); t0 = time.time(); got = 0
    s.sendall(struct.pack('>BBHHHH', 3, 0, 0, 0, w, h))
    while time.time() - t0 < 2.5:
        try: t = f.read(1)
        except TimeoutError: break
        if t != b'\0': break
        f.read(1); n = struct.unpack('>H', f.read(2))[0]
        for _ in range(n):
            x, y, rw, rh, e = struct.unpack('>HHHHi', f.read(12))
            if e == -223: w, h = rw, rh; im = im.resize((w, h))
            else: im.paste(Image.frombytes('RGB', (rw, rh), f.read(rw * rh * 4), 'raw', 'BGRX'), (x, y)); got += rw * rh
        s.settimeout(1.2); s.sendall(struct.pack('>BBHHHH', 3, 1, 0, 0, w, h))
    if name: im.save(f'{ROOT}/tests/out/{name}.png')
    return im
if __name__ == '__main__': im = tela(sys.argv[1]); print(im.size, 'cores', len(im.getcolors(1 << 24)))
