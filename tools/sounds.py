#!/usr/bin/env python3
"""Gera data/sounds/*.wav: sons originais, compostos aqui, em 22 kHz mono como os de 1992."""
import math, os, random, struct, wave
R = 22050
out = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'data/sounds')
N = {n: i for i, n in enumerate('C C# D D# E F F# G G# A A# B'.split())}
def hz(n): return 440 * 2 ** ((N[n[:-1]] + 12 * (int(n[-1]) + 1) - 69) / 12)

class S:
    def __init__(s, sec): s.b = [0.0] * int(R * sec)
    def add(s, at, sec, f):                         # f(t) -> amplitude
        o = int(at * R)
        for i in range(min(int(sec * R), len(s.b) - o)): s.b[o + i] += f(i / R)
        return s
    def save(s, name, gain=.8):
        n = len(s.b); fade = int(.02 * R)
        for i in range(fade): s.b[n - 1 - i] *= i / fade
        pk = max(map(abs, s.b)) or 1
        with wave.open(os.path.join(out, name + '.wav'), 'wb') as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(R)
            w.writeframes(b''.join(struct.pack('<h', int(32000 * gain * v / pk)) for v in s.b))

tau = 2 * math.pi
def env(t, a, d): return min(1, t / a) * math.exp(-t / d)
def bell(f, v=1, d=.35, k=2.76): return lambda t: v * env(t, .002, d) * math.sin(tau * f * t + 1.6 * math.exp(-t / (d * .4)) * math.sin(tau * f * k * t))
def brass(f, v=1, hold=.3):                         # harmonicos que abrem com o ataque
    def g(t):
        e = min(1, t / .03) * (1 if t < hold else math.exp(-(t - hold) / .16)); br = min(1, t / .09)
        return v * e * sum(math.sin(tau * f * h * t * (1 + .0008 * h)) / h ** (2.1 - 1.0 * br) for h in range(1, 9) if f * h < R / 2.2)
    return g
def pluck(f, v=1, d=.5): return lambda t: v * env(t, .003, d) * sum(math.sin(tau * f * h * t) * math.exp(-t * h * 2.2) / h for h in range(1, 7))
def square(f, v=1, d=.12): return lambda t: v * env(t, .002, d) * (1 if (f * t) % 1 < .5 else -1)

s = S(1.75)                                         # inicio: tres degraus e a porta se abre
for i, n in enumerate(('D4', 'A4', 'E5')): s.add(i * .11, .3, brass(hz(n), .5, .08))
for n, v in (('G3', .7), ('D4', .5), ('B4', .5), ('E5', .45), ('A5', .35)): s.add(.36, 1.35, brass(hz(n), v, .5))
s.add(.36, 1.3, bell(hz('E6'), .35, .5)); s.save('fanfare', .7)
s = S(1.5)                                          # fim: caixinha de musica descendo
for i, n in enumerate(('B5', 'G5', 'E5', 'D5', 'G4')): s.add(i * .15, 1.0, bell(hz(n), .7 - .06 * i, .32, 3.0))
s.add(.6, .9, bell(hz('G3'), .6, .4, 2.0)); s.save('farewell', .6)
S(.7).add(0, .7, bell(hz('F6'), 1, .16, 2.4)).add(0, .7, bell(hz('F5'), .4, .2, 1.5)).save('bell', .55)
S(.6).add(0, .3, pluck(hz('E5'), .8, .12)).add(.09, .5, pluck(hz('B5'), .9, .22)).save('knock', .55)
s = S(.8)
for i, n in enumerate(('E3', 'B3', 'F4', 'A4')): s.add(i * .012, .8, pluck(hz(n), .8, .3))
s.save('thud', .75)
S(.65).add(0, .25, pluck(hz('D5'), .8, .15)).add(.15, .5, pluck(hz('G#5'), .8, .25)).save('question', .55)
s = S(.75)
for i, n in enumerate(('A5', 'A5', 'E5')): s.add(i * .16, .4, brass(hz(n), .7, .06))
s.save('warning', .6)
random.seed(31); lp = [0.0, 0.0]                    # explosao: ruido que vai ficando grave
def boom(t):
    c = .02 + .5 * math.exp(-t / .07)
    lp[0] += c * (random.uniform(-1, 1) - lp[0]); lp[1] += c * (lp[0] - lp[1])
    return 3 * lp[1] * env(t, .001, .22) + .8 * env(t, .002, .16) * math.sin(tau * (38 + 60 * math.exp(-t / .06)) * t)
S(1.0).add(0, 1.0, boom).save('boom', .85)
s = S(.95)
for i, n in enumerate(('C5', 'E5', 'G5', 'C6', 'G5', 'C6')): s.add(i * .085, .4, square(hz(n), .5, .09 if i < 5 else .25))
s.save('win', .4)
def shutter(t):                                     # maquina fotografica: o espelho sobe, a cortina fecha
    g = lambda at, d, v: v * env(t - at, .0008, d) if t >= at else 0
    n = random.uniform(-1, 1)
    return n * (g(0, .006, 1) + g(.012, .012, .5) + g(.085, .007, .9) + g(.1, .02, .45)) + .35 * math.sin(tau * 1900 * t) * (g(0, .01, 1) + g(.085, .012, .8)) + .12 * n * (1 if .02 < t < .085 else 0)
S(.22).add(0, .22, shutter).save('shutter', .6)
S(.12).add(0, .12, bell(hz('A5'), 1, .03, 2.0)).add(0, .1, bell(hz('A4'), .5, .02, 1.5)).save('tick', .45)
