# Para tests/win1.py: uma janela GTK 3 que so avisa que tem tamanho fixo 1,5 s depois de abrir, como a de senha num computador ocupado
import gi
gi.require_version('Gtk', '3.0')
from gi.repository import Gtk, GLib
w = Gtk.Window(title='tarde'); w.set_default_size(300, 200); w.set_size_request(300, 200); w.connect('destroy', Gtk.main_quit); w.show_all()
GLib.timeout_add(1500, lambda: w.set_resizable(False)); Gtk.main()
