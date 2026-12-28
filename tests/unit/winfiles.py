"""Fabrica arquivos no formato do Windows 3.1 para os testes, com desenhos nossos: .ico, .exe de 16 e 32 bits, SZDD, .wav e disquete FAT12.
Nada daqui vem da Microsoft. "winfiles.py PASTA" enche uma pasta como se fosse a WINDOWS, e outra com os disquetes."""
import io, math, os, struct, sys, wave
PAL = [(0, 0, 0), (128, 0, 0), (0, 128, 0), (128, 128, 0), (0, 0, 128), (128, 0, 128), (0, 128, 128), (128, 128, 128), (192, 192, 192), (255, 0, 0), (0, 255, 0), (255, 255, 0), (0, 0, 255), (255, 0, 255), (0, 255, 255), (255, 255, 255)]

def dib(cor, w=32, h=32, bpp=4):                    # quadrado da cor pedida; o canto de cima a direita e' transparente
    pal = PAL if bpp == 4 else [PAL[0], PAL[cor]]
    xs = (w * bpp + 31) // 32 * 4; as_ = (w + 31) // 32 * 4; xor = bytearray(xs * h); a = bytearray(as_ * h)
    for y in range(h):
        for x in range(w):
            r = h - 1 - y; dentro = not (x >= w - 4 and y < 4)
            if dentro:
                if bpp == 4: xor[r * xs + x // 2] |= cor << (0 if x & 1 else 4)
                else: xor[r * xs + x // 8] |= 128 >> (x & 7)
            else: a[r * as_ + x // 8] |= 128 >> (x & 7)
    return struct.pack('<IiiHHIIiiII', 40, w, h * 2, 1, bpp, 0, len(xor) + len(a), 0, 0, 0, 0) + b''.join(bytes((b, g, r, 0)) for r, g, b in pal) + bytes(xor) + bytes(a)
def ico(*cores):                                    # varios tamanhos do mesmo desenho
    im = [(16, 1, dib(cores[0], 16, 16, 1)), (32, 4, dib(cores[0]))]; o = 6 + 16 * len(im); d = struct.pack('<HHH', 0, 1, len(im))
    for w, bpp, b in im: d += struct.pack('<BBBBHHII', w, w, 2 if bpp == 1 else 16, 0, 1, bpp, len(b), o); o += len(b)
    return d + b''.join(b for _, _, b in im)
def grupos(cores):                                  # recursos: [(grupo, [(id, dib)])]
    g = []; n = 1
    for c in cores:
        im = [(n, 32, 1, dib(c, bpp=1)), (n + 1, 32, 4, dib(c))]; n += 2
        g.append((struct.pack('<HHH', 0, 1, 2) + b''.join(struct.pack('<BBBBHHIH', w, w, 2 if b == 1 else 16, 0, 1, b, len(d), i) for i, w, b, d in im), [(i, d) for i, _, _, d in im]))
    return g
def ne(*cores):                                     # programa de 16 bits
    g = grupos(cores); icons = [x for _, l in g for x in l]; sh = 4; al = 1 << sh
    ro = 0x40; tab = 2 + (8 + 12 * len(icons)) + (8 + 12 * len(g)) + 2; pos = (0x80 + ro + tab + al * 4) // al * al; body = b''; ents = {}
    for k, d in [(('i', i), d) for i, d in icons] + [(('g', n), d) for n, (d, _) in enumerate(g, 1)]:
        ents[k] = (pos + len(body)) >> sh, (len(d) + al - 1) >> sh; body += d + bytes(-len(d) % al)
    def typ(t, ks): return struct.pack('<HHI', 0x8000 | t, len(ks), 0) + b''.join(struct.pack('<HHHHHH', *ents[k], 0x1030, 0x8000 | k[1], 0, 0) for k in ks)
    r = struct.pack('<H', sh) + typ(3, [('i', i) for i, _ in icons]) + typ(14, [('g', n) for n in range(1, len(g) + 1)]) + b'\0\0'
    mz = bytearray(0x80); mz[:2] = b'MZ'; mz[0x3C:0x40] = struct.pack('<I', 0x80); h = bytearray(ro); h[:2] = b'NE'; h[0x24:0x26] = struct.pack('<H', ro)
    d = bytes(mz) + bytes(h) + r; return d + bytes(pos - len(d)) + body
def pe(*cores):                                     # programa de 32 bits (NT)
    g = grupos(cores); icons = [x for _, l in g for x in l]; VA = 0x3000; RAW = 0x400
    tree = [(3, [(i, d) for i, d in icons]), (14, [(n, d) for n, (d, _) in enumerate(g, 1)])]
    size = 16 + 8 * 2 + sum(16 + 8 * len(l) for _, l in tree) + sum((16 + 8 + 16) * len(l) for _, l in tree); root = bytearray(size); data = b''
    def dirh(o, n): root[o:o + 16] = struct.pack('<IIHHHH', 0, 0, 0, 0, 0, n)
    dirh(0, 2); l2 = 32; l3 = 32 + sum(16 + 8 * len(l) for _, l in tree)
    for k, (t, l) in enumerate(tree):
        root[16 + k * 8:24 + k * 8] = struct.pack('<II', t, 0x80000000 | l2); dirh(l2, len(l))
        for j, (i, d) in enumerate(l):
            root[l2 + 16 + j * 8:l2 + 24 + j * 8] = struct.pack('<II', i, 0x80000000 | l3); dirh(l3, 1); root[l3 + 16:l3 + 24] = struct.pack('<II', 1033, l3 + 24)
            root[l3 + 24:l3 + 40] = struct.pack('<IIII', VA + size + len(data), len(d), 0, 0); data += d + bytes(-len(d) % 4); l3 += 40
        l2 += 16 + 8 * len(l)
    sec = bytes(root) + data; mz = bytearray(0x80); mz[:2] = b'MZ'; mz[0x3C:0x40] = struct.pack('<I', 0x80); opt = bytearray(224); opt[:2] = struct.pack('<H', 0x10B); opt[112:120] = struct.pack('<II', VA, len(sec))
    d = bytes(mz) + b'PE\0\0' + struct.pack('<HHIIIHH', 0x14C, 1, 0, 0, 0, 224, 0x102) + bytes(opt) + b'.rsrc\0\0\0' + struct.pack('<IIIIIIHHI', len(sec), VA, len(sec), RAW, 0, 0, 0, 0, 0x40000040)
    return d + bytes(RAW - len(d)) + sec
def szdd(d, ultima):                                # comprime de verdade, para testar as referencias a janela
    win = bytearray(b' ' * 4096); p = 4096 - 16; o = b''; i = 0
    while i < len(d):
        ctl = 0; bloco = b''
        for k in range(8):
            if i >= len(d): break
            best = 0; at = 0
            for back in range(1, min(i, 200) + 1):
                n = 0
                while n < 18 and i + n < len(d) and n < back and d[i - back + n] == d[i + n]: n += 1
                if n > best: best, at = n, (p - back) & 4095
            n = best if best >= 3 else 1
            if best >= 3: bloco += bytes((at & 255, (at >> 4 & 0xF0) | (n - 3)))
            else: ctl |= 1 << k; bloco += d[i:i + 1]
            for c in d[i:i + n]: win[p] = c; p = (p + 1) & 4095
            i += n
        o += bytes((ctl,)) + bloco
    return b'SZDD\x88\xf0\x27\x33A' + ultima.encode() + struct.pack('<I', len(d)) + o
def wav(hz, seg=.15, bits=8, rate=11025):
    b = io.BytesIO(); w = wave.open(b, 'wb'); w.setnchannels(1); w.setsampwidth(bits // 8); w.setframerate(rate)
    w.writeframes(b''.join(struct.pack('<B', int(128 + 90 * math.sin(6.283 * hz * t / rate))) if bits == 8 else struct.pack('<h', int(20000 * math.sin(6.283 * hz * t / rate))) for t in range(int(seg * rate)))); w.close()
    return b.getvalue()
def floppy(files, sub=()):                          # 1,44 MB, FAT12; sub: arquivos dentro da pasta DISCO
    fat = [0xFF0, 0xFFF]; data = bytearray(2847 * 512); ent = b''
    def put(d):
        n = max(1, (len(d) + 511) // 512); c = len(fat); 
        for k in range(n): fat.append(c + k + 1 if k < n - 1 else 0xFFF)
        data[(c - 2) * 512:(c - 2) * 512 + len(d)] = d; return c
    def entry(n, at, c, size): b, _, e = n.partition('.'); return b[:8].ljust(8).encode() + e[:3].ljust(3).encode() + bytes((at,)) + bytes(14) + struct.pack('<HI', c, size)
    for n, d in files: ent += entry(n, 0x20, put(d), len(d))
    if sub: s = b''.join(entry(n, 0x20, put(d), len(d)) for n, d in sub); c = put(s); ent += entry('DISCO', 0x10, c, 0)
    ent = b'\xe5' + bytes(31) + entry('ROTULO', 8, 0, 0) + ent; f = bytearray(9 * 512)
    for i, v in enumerate(fat):
        o = i + i // 2; w = f[o] | f[o + 1] << 8; w = (w & 0x000F) | v << 4 if i & 1 else (w & 0xF000) | v; f[o] = w & 255; f[o + 1] = w >> 8
    boot = bytearray(512); boot[:3] = b'\xeb\x3c\x90'; boot[11:36] = struct.pack('<HBHBHHBHHHII', 512, 1, 1, 2, 224, 2880, 0xF0, 9, 18, 2, 0, 0)[:25]; boot[510:] = b'\x55\xaa'
    return bytes(boot) + bytes(f) * 2 + ent + bytes(224 * 32 - len(ent)) + bytes(data)

def encher(p):
    w = os.path.join(p, 'WINDOWS'); s = os.path.join(w, 'SYSTEM'); d = os.path.join(p, 'DISCOS'); os.makedirs(s, exist_ok=True); os.makedirs(d, exist_ok=True)
    def g(*a): open(os.path.join(*a[:-1]), 'wb').write(a[-1])
    g(w, 'PROGMAN.EXE', ne(9, 10, 12)); g(w, 'winfile.exe', ne(11)); g(w, 'CONTROL.EXE', ne(13)); g(w, 'WINMINE.EXE', ne(14)); g(s, 'MORICONS.DLL', ne(*range(1, 16)))
    g(w, 'TADA.WAV', wav(660)); g(w, 'DING.WAV', wav(990)); g(w, 'WIN.INI', b'[windows]\r\n'); g(w, 'README.WRI', b'nada aqui' * 9); g(w, 'NT.EXE', pe(4, 2)); g(w, 'CASA.ICO', ico(12))
    g(d, 'DISCO1.IMG', floppy([('CALC.EX_', szdd(ne(3), 'E')), ('CHORD.WA_', szdd(wav(220), 'V')), ('SETUP.INF', b'[x]')], [('CLOCK.EX_', szdd(ne(6), 'E'))]))
if __name__ == '__main__': encher(sys.argv[1])
