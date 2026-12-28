# DENTRO da VM: serve share.html, a pagina que pede a tela e devolve quadros do que recebeu
import http.server, os
D, UP = os.path.dirname(os.path.abspath(__file__)), os.path.expanduser("~") # as imagens recebidas vao para a pasta pessoal
class H(http.server.SimpleHTTPRequestHandler):
    def __init__(s, *a): super().__init__(*a, directory=D)
    def end_headers(s): s.send_header('Cache-Control', 'no-store'); super().end_headers()
    def do_POST(s):
        n = ''.join(c for c in s.path.split('?')[1] if c.isalnum())[:12]; open(f'{UP}/up_{n}.png', 'wb').write(s.rfile.read(int(s.headers['Content-Length']))); s.send_response(204); s.end_headers()
http.server.ThreadingHTTPServer(('127.0.0.1', 8000), H).serve_forever()
