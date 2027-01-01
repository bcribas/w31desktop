project('w31', 'c', version: '0.1.0', license: 'GPL-3.0-or-later',
  default_options: ['c_std=gnu11', 'warning_level=2', 'buildtype=debugoptimized'])

cc = meson.get_compiler('c')
add_project_arguments('-D_GNU_SOURCE', '-Wno-unused-parameter', '-Wno-missing-field-initializers',
  '-DW31_VERSION="@0@"'.format(meson.project_version()),
  '-DW31_DATADIR="@0@"'.format(get_option('prefix') / get_option('datadir') / 'w31'), language: 'c')

wl_client = dependency('wayland-client')
deps = [wl_client, dependency('cairo'), dependency('pangocairo'), dependency('librsvg-2.0'),
  dependency('xkbcommon'), dependency('gio-2.0'), dependency('threads'), cc.find_library('m')]

wl_mod = import('wayland')
wp = dependency('wayland-protocols').get_variable('pkgdatadir')
protos = wl_mod.scan_xml(
  'protocol/river-window-management-v1.xml',
  'protocol/river-xkb-bindings-v1.xml',
  'protocol/river-layer-shell-v1.xml',
  'protocol/river-input-management-v1.xml',
  'protocol/river-libinput-config-v1.xml',
  'protocol/river-xkb-config-v1.xml',
  'protocol/wlr-layer-shell-unstable-v1.xml',
  'protocol/wlr-gamma-control-unstable-v1.xml',
  wp / 'stable/xdg-shell/xdg-shell.xml',
  wp / 'staging/ext-image-copy-capture/ext-image-copy-capture-v1.xml',
  wp / 'staging/ext-image-capture-source/ext-image-capture-source-v1.xml',
  wp / 'staging/ext-foreign-toplevel-list/ext-foreign-toplevel-list-v1.xml',
  wp / 'staging/cursor-shape/cursor-shape-v1.xml',
  wp / 'staging/fractional-scale/fractional-scale-v1.xml',
  wp / 'stable/viewporter/viewporter.xml',
  wp / 'staging/ext-session-lock/ext-session-lock-v1.xml',
  wp / 'staging/ext-idle-notify/ext-idle-notify-v1.xml',
  wp / 'unstable/idle-inhibit/idle-inhibit-unstable-v1.xml',
  wp / 'stable/tablet/tablet-v2.xml')

common = static_library('w31common', 'src/common/draw.c', 'src/common/icons.c', 'src/common/util.c', 'src/common/keys.c', 'src/common/battery.c', 'src/common/winres.c',
  dependencies: deps)

ui = static_library('w31ui', 'src/common/ui.c', 'src/common/dialog.c', 'src/common/mdi.c', 'src/common/cmd.c',
  'src/common/filedlg.c', 'src/common/iconpick.c', 'src/common/scale.c', protos, include_directories: 'src/common',
  dependencies: deps)

executable('w31-wm', 'src/wm/main.c', 'src/wm/window.c', 'src/wm/input.c', 'src/wm/popups.c',
  'src/wm/overview.c', 'src/wm/ipc.c', 'src/wm/devices.c', 'src/wm/keymap.c', 'src/wm/anim.c', 'src/wm/gest.c', 'src/common/scale.c', protos,
  include_directories: 'src/common', link_with: common, dependencies: deps + [dependency('libinput'), dependency('libudev')], install: true)
executable('w31-progman', 'src/progman/progman.c', 'src/progman/about.c', protos, include_directories: 'src/common',
  link_with: [ui, common], dependencies: deps, install: true)
executable('w31-bar', 'src/bar/bar.c', 'src/bar/tray.c', 'src/bar/notify.c', 'src/bar/night.c', 'src/bar/files.c', 'src/bar/lid.c', 'src/bar/power.c', 'src/bar/battery.c', 'src/bar/idle.c', 'src/bar/osd.c', protos, include_directories: 'src/common',
  link_with: [ui, common], dependencies: deps + [dependency('libsystemd')], install: true)
executable('w31-share', 'src/share/share.c', protos, include_directories: 'src/common',
  link_with: [ui, common], dependencies: deps, install: true)
control = executable('w31-control', 'src/control/main.c', 'src/control/color.c', 'src/control/fonts.c', 'src/control/desktop.c', 'src/control/mouse.c',
  'src/control/keyboard.c', 'src/control/shortcuts.c', 'src/control/printers.c', 'src/control/network.c', 'src/control/bluetooth.c',
  'src/control/sound.c', 'src/control/display.c', 'src/control/power.c', 'src/control/datetime.c', 'src/control/intl.c', 'src/control/defapps.c',
  'src/control/notify.c', 'src/control/system.c', 'src/control/gnome.c', 'src/control/sounds.c', 'src/control/icons.c', 'src/control/import.c',
  'src/control/saver.c', 'src/saver/anim.c', protos, include_directories: 'src/common',
  link_with: [ui, common], dependencies: deps + [dependency('json-glib-1.0'), dependency('gdk-pixbuf-2.0'), dependency('gio-unix-2.0')], install: true)
executable('w31-fileman', 'src/fileman/main.c', 'src/fileman/model.c', 'src/fileman/view.c', 'src/fileman/ops.c', 'src/fileman/thumbs.c', 'src/fileman/png.c',
  'src/fileman/dialogs.c', protos, include_directories: 'src/common',
  link_with: [ui, common], dependencies: deps + [dependency('gdk-pixbuf-2.0'), dependency('gio-unix-2.0')], install: true)
executable('w31-saver', 'src/saver/saver.c', 'src/saver/anim.c', protos, include_directories: 'src/common',
  link_with: common, dependencies: deps, install: true)
executable('w31-mines', 'src/mines/mines.c', protos, include_directories: 'src/common',
  link_with: [ui, common], dependencies: deps, install: true)
executable('w31ctl', 'src/wm/ctl.c', install: true)

install_data('data/icons/w31-progman.svg', 'data/icons/w31/w31-control.svg', 'data/icons/w31/w31-fileman.svg', 'data/icons/w31/w31-mines.svg', install_dir: get_option('datadir') / 'icons/hicolor/scalable/apps')
install_data('data/w31-progman.desktop', 'data/w31-control.desktop', 'data/w31-fileman.desktop', 'data/w31-mines.desktop', 'data/w31-mimeapps.list', install_dir: get_option('datadir') / 'applications')
install_subdir('data/icons/w31', install_dir: get_option('datadir') / 'w31/icons', strip_directory: true)
install_subdir('data/sounds', install_dir: get_option('datadir') / 'w31/sounds', strip_directory: true)
install_data('data/icons/w31-progman.svg', install_dir: get_option('datadir') / 'w31/icons')
install_data('data/wm.ini', 'data/sounds.ini', install_dir: get_option('datadir') / 'w31')
install_data('session/w31-session', 'session/w31-lock', 'session/w31-idle', 'session/w31-theme', 'session/w31-sound', 'session/w31-shot', install_dir: get_option('bindir'), install_mode: 'rwxr-xr-x')
foreach d : ['gtk3', 'gtk4', 'adw'] # ver session/w31-session: G_RESOURCE_OVERLAYS
  install_data('data/theme/' + d + '/gtk.css', 'data/theme/classic.css', install_dir: get_option('datadir') / 'w31/theme' / d)
endforeach
install_data('data/theme/gtk4/gtk.css', rename: 'gtk-light.css', install_dir: get_option('datadir') / 'w31/theme/gtk4')
install_data('session/w31.desktop', install_dir: get_option('datadir') / 'wayland-sessions')
install_data('session/70-w31-touchpad.rules', install_dir: 'lib/udev/rules.d') # antes de 73-seat-late, que da o acesso
install_data('session/w31-session.target', 'session/w31-gpg.socket', 'session/w31-gpg.service', install_dir: 'lib/systemd/user')
install_data('session/w31-share.conf', rename: 'w31', install_dir: '/etc/xdg/xdg-desktop-portal-wlr')
install_data('session/w31-portals.conf', install_dir: get_option('datadir') / 'xdg-desktop-portal')

# ---- manuais: man/ em ingles, man/pt em portugues ("pt", e nao "pt_BR": assim valem para os dois, como os textos dos programas)
mans = ['w31.7', 'w31.ini.5', 'w31-wm.ini.5', 'w31ctl.1', 'w31-bar.1', 'w31-control.1', 'w31-fileman.1', 'w31-idle.1', 'w31-lock.1', 'w31-mines.1',
  'w31-progman.1', 'w31-saver.1', 'w31-session.1', 'w31-share.1', 'w31-shot.1', 'w31-sound.1', 'w31-theme.1', 'w31-wm.1']
foreach m : mans
  install_man('man' / m)
  install_man('man/pt' / m, locale: 'pt')
endforeach

# ---- testes que nao precisam de tela: "meson test -C build"; rodam tambem ao gerar o RPM. Os de tela estao em tests/*.py
python = find_program('python3')
tenv = ['W31_DATA=' + meson.project_source_root() / 'data', 'TMPDIR=' + meson.current_build_dir()]
unit = include_directories('src/common')
t_winres = executable('t-winres', 'tests/unit/winres.c', protos, include_directories: unit, link_with: common, dependencies: deps)
# o que as bibliotecas de fontes guardam ate o fim nao e' vazamento; no leitor de arquivos de fora ('windows 3.1') a checagem fica ligada
noleak = tenv + ['ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1']
test('base', executable('t-base', 'tests/unit/base.c', 'src/saver/anim.c', protos, include_directories: unit, link_with: common, dependencies: deps), env: noleak)
test('miniaturas', executable('t-png', 'tests/unit/png.c', 'src/fileman/png.c', include_directories: unit, dependencies: deps), env: noleak)
test('protetores', executable('t-anim', 'tests/unit/anim.c', 'src/saver/anim.c', protos, include_directories: unit, link_with: common, dependencies: deps), env: noleak, timeout: 120)
test('tamanho', executable('t-zoom', 'tests/unit/zoom.c', protos, include_directories: unit, link_with: common, dependencies: deps), env: noleak)
test('campo minado', executable('t-mines', 'tests/unit/mines.c', protos, include_directories: unit, link_with: [ui, common], dependencies: deps), env: noleak)
test('windows 3.1', python, args: [files('tests/unit/import.py'), t_winres, control], env: tenv, timeout: 120)
test('monitores', python, args: [files('tests/unit/displays.py'), control], env: noleak)
test('sessao', python, args: files('tests/unit/session.py'), env: tenv)
test('conjunto', python, args: files('tests/unit/consist.py'), env: tenv)
test('manuais', python, args: files('tests/unit/manual.py'), env: tenv)
