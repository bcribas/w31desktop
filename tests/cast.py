#!/usr/bin/python3
# Cliente ScreenCast via xdg-desktop-portal (mesmo caminho de navegador/OBS). uso: cast.py <types 1=monitor 2=janela> <png> [segundos]
import sys, dbus, gi, time
gi.require_version('Gst','1.0')
from gi.repository import GLib, Gst
from dbus.mainloop.glib import DBusGMainLoop
DBusGMainLoop(set_as_default=True); Gst.init(None)
types, png, secs = int(sys.argv[1]), sys.argv[2], float(sys.argv[3]) if len(sys.argv) > 3 else 4
bus = dbus.SessionBus(); loop = GLib.MainLoop(); me = bus.get_unique_name()[1:].replace('.','_'); n = 0; st = {}
sc = dbus.Interface(bus.get_object('org.freedesktop.portal.Desktop','/org/freedesktop/portal/desktop'),'org.freedesktop.portal.ScreenCast')
p = dbus.Interface(sc.proxy_object if hasattr(sc,'proxy_object') else bus.get_object('org.freedesktop.portal.Desktop','/org/freedesktop/portal/desktop'),'org.freedesktop.DBus.Properties')
print('tipos disponiveis', int(p.Get('org.freedesktop.portal.ScreenCast','AvailableSourceTypes')), 'cursor', int(p.Get('org.freedesktop.portal.ScreenCast','AvailableCursorModes')))
def req(fn, cb, *a, **o):
    global n; n += 1; tok = f't{n}'
    bus.add_signal_receiver(lambda r, res: cb(r, res), 'Response', 'org.freedesktop.portal.Request', path=f'/org/freedesktop/portal/desktop/request/{me}/{tok}')
    fn(*a, dbus.Dictionary({'handle_token': tok, **o}, signature='sv'))
def die(m): print('FALHA', m); loop.quit()
def created(r, res):
    if r: return die(f'create {r}')
    st['s'] = res['session_handle']; req(sc.SelectSources, selected, st['s'], types=dbus.UInt32(types), multiple=False)
def selected(r, res):
    if r: return die(f'select {r}')
    req(sc.Start, started, st['s'], '')
def started(r, res):
    if r: return die(f'start {r}')
    node, props = res['streams'][0]; fd = sc.OpenPipeWireRemote(st['s'], dbus.Dictionary({}, signature='sv')).take()
    print('stream', int(node), 'tipo', int(props.get('source_type', 0)), 'tam', tuple(map(int, props.get('size', (0, 0)))))
    import os
    if os.environ.get('HOLD'): # segura todos os buffers e fecha a sessao com o stream ativo, como a previa do Chromium
        pl = st['pl'] = Gst.parse_launch(f'pipewiresrc fd={fd} path={node} always-copy=false ! appsink name=a emit-signals=false sync=false max-buffers=0'); pl.set_state(Gst.State.PLAYING)
        def bye(): dbus.Interface(bus.get_object('org.freedesktop.portal.Desktop', st['s']), 'org.freedesktop.portal.Session').Close(); print('OK hold'); GLib.timeout_add(300, loop.quit); return False
        GLib.timeout_add(int(secs * 1000), bye); return
    pl = Gst.parse_launch(f'pipewiresrc fd={fd} path={node} always-copy=true min-buffers=4 ! videoconvert ! video/x-raw,format=RGB ! appsink name=a emit-signals=true sync=false max-buffers=4 drop=true'); st['pl'] = pl; st['h'] = set(); st['n'] = 0
    def samp(a):
        s = a.emit('pull-sample'); b = s.get_buffer(); ok, m = b.map(Gst.MapFlags.READ); st['n'] += 1; st['h'].add(hash(bytes(m.data))); st['last'] = (bytes(m.data), s.get_caps().get_structure(0).get_int('width')[1], s.get_caps().get_structure(0).get_int('height')[1]); b.unmap(m); return Gst.FlowReturn.OK
    pl.get_by_name('a').connect('new-sample', samp); pl.set_state(Gst.State.PLAYING); GLib.timeout_add(int(secs * 1000), fin)
def fin():
    st['pl'].set_state(Gst.State.NULL)
    if 'last' in st:
        d, w, h = st['last']; stride = len(d) // h; open(png + '.ppm', 'wb').write(b'P6 %d %d 255\n' % (w, h) + b''.join(d[i * stride:i * stride + w * 3] for i in range(h)))
        import subprocess; subprocess.run(['magick', png + '.ppm', png])
        print(f'OK {w}x{h} frames={st["n"]} quadros_distintos={len(st["h"])}')
    else: print('FALHA nenhum frame')
    loop.quit(); return False
req(sc.CreateSession, created, session_handle_token='s1'); GLib.timeout_add_seconds(int(secs) + 12, lambda: die('timeout')); loop.run()
