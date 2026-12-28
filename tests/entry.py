# Uma caixa de texto GTK, para tests/csd1.py: entry.py 3|4
import gi, sys
gi.require_version('Gtk', sys.argv[1] + '.0')
from gi.repository import Gtk
app = Gtk.Application(application_id='org.w31.entry' + sys.argv[1])
def go(a):
    w = Gtk.ApplicationWindow(application=a, title='texto', default_width=400, default_height=80); e = Gtk.Entry()
    w.set_child(e) if sys.argv[1] == '4' else w.add(e)
    w.present() if sys.argv[1] == '4' else w.show_all()
    e.grab_focus()
app.connect('activate', go); app.run()
