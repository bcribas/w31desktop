# Trilha original do video, no espirito das placas de som FM de 1992: video/musica.py SAIDA.wav COMPASSOS
# Tudo sintetizado aqui (FM de dois operadores e ruido): nada de amostra nem de melodia dos outros. 120 BPM: um compasso = 2 s
import sys, wave
import numpy as np
SR = 48000; BEAT = .5; BAR = 4 * BEAT
N = int(sys.argv[2]); total = N * BAR + 1.5
seco = np.zeros((int(total * SR), 2)); eco = np.zeros_like(seco); rng = np.random.default_rng(31)
hz = lambda m: 440 * 2 ** ((m - 69) / 12)
def env(n, a, d, s, r, dur): # ataque, queda, sustentacao, soltura
    t = np.arange(n) / SR; e = np.minimum(t / a, 1) * (s + (1 - s) * np.exp(-np.maximum(t - a, 0) / d)); return e * np.clip((dur + r - t) / r, 0, 1)
def fm(m, dur, ratio, idx, a=.004, d=.25, s=.4, r=.08, di=.15, vib=0): # portadora modulada: o som das placas daquela epoca
    n = int((dur + r) * SR); t = np.arange(n) / SR; f = hz(m); ph = 2 * np.pi * f * t + (vib * np.sin(2 * np.pi * 5.5 * t) * np.clip(t * 4 - .6, 0, 1))
    return np.sin(ph + idx * (.25 + .75 * np.exp(-t / di)) * np.sin(ratio * ph)) * env(n, a, d, s, r, dur)
def poe(x, t, g, pan=0., e=0.):
    i = int(t * SR); x = x[:len(seco) - i]
    if len(x) <= 0: return
    st = np.stack([x * np.cos((pan + 1) * np.pi / 4), x * np.sin((pan + 1) * np.pi / 4)], 1) * g; seco[i:i + len(x)] += st; eco[i:i + len(x)] += st * e
def bumbo(t, g=.62): k = np.arange(int(.22 * SR)) / SR; poe(np.sin(2 * np.pi * (48 * k + 95 * .03 * (1 - np.exp(-k / .03)))) * np.exp(-k / .07), t, g)
def caixa(t, g=.26):
    k = np.arange(int(.2 * SR)) / SR; r = rng.normal(0, .5, len(k)); r -= np.convolve(r, np.ones(12) / 12, 'same'); poe(r * np.exp(-k / .055) + .5 * np.sin(2 * np.pi * 190 * k) * np.exp(-k / .04), t, g, 0, .25)
def prato(t, g=.06, d=.02): k = np.arange(int(.25 * SR)) / SR; r = rng.normal(0, 1, len(k)); r = np.diff(np.diff(r, prepend=0), prepend=0); poe(r * np.exp(-k / d) * .4, t, g, .3)
# Re maior: D  A/C#  Bm  G  |  D  A  G  A. Um compasso por acorde
ACO = [(38, (62, 66, 69)), (37, (61, 64, 69)), (35, (62, 66, 71)), (31, (62, 67, 71)), (38, (62, 66, 69)), (33, (61, 64, 69)), (31, (59, 62, 67)), (33, (61, 64, 69))]
# melodia: (tempo no compasso, nota, duracao) em batidas
MEL = [[(0, 78, .75), (1, 81, .5), (1.5, 83, .5), (2, 81, 1), (3, 78, .5), (3.5, 76, .5)], [(0, 76, 1.25), (1.5, 73, .5), (2, 76, .5), (2.5, 78, 1.25)],
       [(0, 74, .75), (1, 78, .5), (1.5, 81, .5), (2, 86, 1), (3, 85, .5), (3.5, 83, .5)], [(0, 83, 1.5), (2, 81, .5), (2.5, 79, .5), (3, 78, .5), (3.5, 79, .5)],
       [(0, 81, .75), (1, 78, .5), (1.5, 81, .5), (2, 86, 1), (3, 88, .5), (3.5, 86, .5)], [(0, 85, 1.25), (1.5, 81, .5), (2, 83, .5), (2.5, 85, 1.25)],
       [(0, 86, .5), (.5, 83, .5), (1, 79, .5), (1.5, 83, .5), (2, 81, .5), (2.5, 79, .5), (3, 78, .5), (3.5, 74, .5)], [(0, 76, 1.5), (2, 81, .5), (2.5, 83, .5), (3, 85, .75)]]
for b in range(N):
    T = b * BAR; fim = b == N - 1; intro = b < 1; bx, ac = ACO[b % 8] if not fim else (38, (62, 66, 69, 74))
    if fim: # acorde final
        poe(fm(26, 2.2, 1, 1.6, d=1.2, s=.3, r=.8), T, .3); bumbo(T); prato(T, .2, .5)
        for i, m in enumerate(ac): poe(fm(m, 2, 2, 1.6, d=1.4, s=.2, r=.9), T + i * .04, .13, (i - 1.5) * .3, .6)
        for i, m in enumerate((86, 90, 93, 98)): poe(fm(m, .3, 3.5, 1.1, d=.3, s=0, r=.4), T + .25 * i, .08, .2, .8)
        continue
    for i, o in enumerate((0, 0, 12, 0, 0, 12, 0, 12)): # baixo
        if intro and i % 4: continue
        poe(fm(bx + o, .2 if not intro else .8, 1, 2.6, d=.16, s=.35, di=.07), T + i * BEAT / 2, .27)
    for i in ((0, 3, 6) if not intro else (0,)): # acordes sincopados
        for j, m in enumerate(ac): poe(fm(m, .28 if not intro else 1.6, 2, 1.5, d=.35, s=.3), T + i * BEAT / 2, .085, (j - 1) * .55, .3)
    for i in range(16): # arpejo cintilante
        if b >= 2 or i >= 8: m = (*ac, ac[1] + 12)[(i * 3 + b) % 4] + 12; poe(fm(m, .07, 3.5, .9, d=.09, s=0, r=.06), T + i * BEAT / 4, .034, -.5 if i % 2 else .5, .6)
    if b >= 2: # melodia, com uma oitava de reforco na segunda volta
        for t, m, d in MEL[(b - 2) % 8 if (b - 2) % 8 < 8 else 0] if ACO[b % 8] is ACO[(b - 2) % 8] else [x for x in MEL[b % 8]]:
            poe(fm(m, d * BEAT * .92, 1, 2.1, a=.012, d=.5, s=.6, di=.3, vib=.09), T + t * BEAT, .13, -.08, .45)
            if b >= 10: poe(fm(m - 12, d * BEAT * .9, 1, 1.2, a=.01, s=.5), T + t * BEAT, .055, .3, .3)
    if not intro:
        for i in (0, 2): bumbo(T + i * BEAT)
        bumbo(T + 2.75 * BEAT, .4) if b % 2 else None
        for i in (1, 3): caixa(T + i * BEAT)
        for i in range(8): prato(T + i * BEAT / 2, .075 if i % 2 else .045, .035 if i % 2 else .015)
        if b % 8 == 7 or b == 1:
            for i in range(4): caixa(T + (3 + i / 4) * BEAT, .12 + .05 * i)
    if b in (1, 2, 10, 18): prato(T, .16, .35)
for k, (at, g) in enumerate(((.25, .42), (.5, .24), (.75, .13))): # eco de colcheia, alternando os lados
    n = int(at * SR); e = np.zeros_like(eco); e[n:] = eco[:-n] * g; seco += e[:, ::-1] if k % 2 else e
x = np.tanh(seco * 1.15); x *= .8 / np.abs(x).max()
with wave.open(sys.argv[1], 'wb') as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype('<i2').tobytes())
