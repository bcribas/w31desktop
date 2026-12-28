# Program Manager: abrir, grupos, lancar, menus, dialogos, arrastar, persistencia.
from lib import *
ini = lambda: sh('cat ~/.config/w31/progman.ini')
def groups():
    g, cur = {}, None
    for l in ini().splitlines():
        if l.startswith('name = '): cur = g.setdefault(l[7:], {'items': []})
        elif cur is not None and l.startswith('item = '): cur['items'].append(l[7:])
        elif cur is not None and ' = ' in l and not l.startswith('id'): k, v = l.split(' = ', 1); cur[k] = v
        elif l.startswith('[known'): cur = None
    return g
sh('rm -f ~/.config/w31/progman.ini; w31ctl desktop 1; killapps; pkill -x w31-progman; sleep 2')
s = wait(lambda s: s['w31-progman'] and s['w31-progman'].w); p = s['w31-progman']; time.sleep(.5); shot('pm-inicio')
check('abre em todos os desktops', p and p.desk == 0, s); g = groups(); print({k: len(v['items']) for k, v in g.items()})
check('grupo Main com os programas do dia a dia', {'org.mozilla.firefox', 'emacs', 'org.gnome.Ptyxis'} <= set(g['Main']['items']), g['Main'])
P = lambda x, y: (p.x + x, p.y + y)
click(*P(20, 9)); time.sleep(.3); shot('pm-menu'); move(*P(110, 9)); time.sleep(.3); shot('pm-menu2'); key('esc')
r = list(map(float, g['Main']['rect'].split())); gx, gy = r[0], r[1] + 20
i = g['Main']['items'].index('foot') if 'foot' in g['Main']['items'] else 0
cols = int((r[2] - 28) // 80); ix, iy = gx + 5 + i % cols * 80 + 40, gy + 24 + i // cols * 68 + 20
dbl(*P(ix, iy)); s = wait(lambda s: len(s.wins) == 2, 5); check('duplo clique lanca o programa', len(s.wins) == 2, s)
new = [w for w in s.wins if w.app != 'w31-progman']; print(new); sh(f'w31ctl win-close {new[0].id}' if new else ''); wait(lambda s: len(s.wins) == 1)
sh('w31ctl win-focus $(idof w31-progman)')
drag(*P(gx + 150, gy + 14), *P(gx + 250, gy + 64)); time.sleep(.6); r2 = list(map(float, groups()['Main']['rect'].split())); check('grupo move', (r2[0] - r[0], r2[1] - r[1]) == (100, 50), (r, r2))
gx += 100; gy += 50
drag(*P(gx + r[2] - 2, gy + r[3] - 2), *P(gx + r[2] - 82, gy + r[3] + 28)); time.sleep(.6); r3 = list(map(float, groups()['Main']['rect'].split())); check('grupo redimensiona', abs(r3[2] - r[2] + 80) < 3 and abs(r3[3] - r[3] - 30) < 3, (r, r3))
# novo grupo pelo menu
key('alt-f'); time.sleep(.2); key('n'); time.sleep(.4); shot('pm-novo'); key('up', 'ret'); time.sleep(.4); key('t', 'e', 's', 't', 'e'); shot('pm-grupo'); key('ret'); time.sleep(.7)
check('File > New > grupo', 'teste' in groups(), groups().keys())
key('alt-f', 'n'); time.sleep(.4); key('ret'); time.sleep(.5); key('f', 'o', 'o', 't'); time.sleep(.2); shot('pm-adicionar'); key('ret'); time.sleep(.7)
check('adicionar programa instalado pela busca', groups()['teste']['items'] == ['foot'], groups()['teste'])
key('alt-ret'); time.sleep(.4); key('ctrl-a', 'x', 'y'); shot('pm-props'); key('ret'); time.sleep(.7)
check('propriedades renomeiam', groups()['teste']['items'][0].startswith('*xy\t'), groups()['teste'])
key('f8'); time.sleep(.4); shot('pm-copiar'); key('ret'); time.sleep(.7); check('F8 copia para outro grupo', sum(any(i.startswith('*xy') for i in v['items']) for v in groups().values()) == 2, groups())
key('delete'); time.sleep(.3); key('ret'); time.sleep(.7); check('Delete exclui o item', groups()['teste']['items'] == [], groups()['teste'])
key('shift-f4'); time.sleep(.4); shot('pm-lado'); key('ctrl-f4'); time.sleep(.6); check('Ctrl+F4 minimiza o grupo', groups()['teste']['state'] == '1', groups()['teste'])
a = groups(); sh('pkill -9 -x w31-progman; sleep 2'); wait(lambda s: s['w31-progman']); time.sleep(.5); check('reaberto com tudo no lugar', a == groups())
key('meta_l-spc'); s = wait(lambda s: s['w31-run'] and s['w31-run'].w); time.sleep(.3); key('e', 'm', 'a'); time.sleep(.2); shot('executar'); key('ret'); s = wait(lambda s: s['emacs'], 6); check('Super+Espaco: "ema" abre o Emacs', s['emacs'], s)
key('meta_l-p'); s = st(); check('Super+P traz o Program Manager', s.focus.app == 'w31-progman', s)
key('alt-f4'); time.sleep(.6); shot('pm-sair'); key('esc'); check('fechar pede confirmacao e cancela', st()['w31-progman'], st())
finish()
