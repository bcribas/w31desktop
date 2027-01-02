# DENTRO da VM: um programa qualquer que poe uma janela de camada (layer-shell) sem dizer em que monitor, falando o protocolo Wayland na mao.
# Escreve o que o river respondeu: "configure" (tem lugar), "closed" (nao ha monitor) ou "caiu"
import os, socket, struct, sys
k = socket.socket(socket.AF_UNIX); k.settimeout(4); k.connect(os.environ['XDG_RUNTIME_DIR'] + '/' + os.environ['WAYLAND_DISPLAY'])
def s(t): b = t.encode() + b'\0'; return struct.pack('<I', len(b)) + b + b'\0' * (-len(b) % 4)
def u(*v): return struct.pack(f'<{len(v)}I', *v)
def manda(obj, op, corpo=b''): k.sendall(u(obj, (8 + len(corpo)) << 16 | op) + corpo)
def eventos():
    b = b''
    while True:
        p = k.recv(65536)
        if not p: raise ConnectionError
        b += p
        while len(b) >= 8 and len(b) >= (n := struct.unpack('<I', b[4:8])[0] >> 16): yield struct.unpack('<I', b[:4])[0], struct.unpack('<I', b[4:8])[0] & 0xffff, b[8:n]; b = b[n:]
REG, FIM, COMP, SHELL, SUP, CAM = 2, 3, 4, 5, 6, 7
try:
    manda(1, 1, u(REG)); manda(1, 0, u(FIM)); ev = eventos(); g = {}
    for o, op, c in ev: # wl_registry.global: nome, interface, versao
        if (o, op) == (FIM, 0): break
        if (o, op) == (REG, 0): n, t = struct.unpack('<II', c[:8]); g[c[8:8 + t - 1].decode()] = n
    for i, v, quem in (('wl_compositor', 4, COMP), ('zwlr_layer_shell_v1', 1, SHELL)): manda(REG, 0, u(g[i]) + s(i) + u(v, quem))
    manda(COMP, 0, u(SUP)); manda(SHELL, 0, u(CAM, SUP, 0, 2) + s('teste')); manda(CAM, 0, u(50, 50)); manda(SUP, 6) # get_layer_surface com monitor 0 (nenhum), set_size, commit
    for o, op, c in ev:
        if o == CAM: print(('configure', 'closed')[op]); break
        if (o, op) == (1, 0): print('erro', c[12:]); break
except (ConnectionError, TimeoutError, KeyError) as e: print('caiu' if isinstance(e, ConnectionError) else repr(e))
