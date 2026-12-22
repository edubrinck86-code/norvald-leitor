# Norvald Leitor, 22/12/2026. Motor de mentira para o CI: as rotas do contrato que o Leitor usa. GPL-2.0-or-later.
# uso: python3 motor_de_mentira.py <porta> <pasta das amostras>
import json
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import parse_qs, urlsplit

PORTA, PASTA = int(sys.argv[1]), sys.argv[2]


def doc(nome, **mais):
    return {"nome": nome, "caminho": f"{PASTA}/{nome}", "link": f"norvald://obra/{nome}#1:1", **mais}


def ligacoes(caminho):
    if caminho != f"{PASTA}/texto.pdf":
        return {"trabalho": None}
    return {
        "trabalho": "obra", "documento": doc("texto.pdf"),
        "cita": [doc("formulario.pdf", link_evidencia="norvald://obra/texto.pdf#3:1", paginas=[1])],
        "citado_por": [doc("escaneado.pdf", link_evidencia="norvald://obra/escaneado.pdf#2:1")],
        "ligados": [doc("formulario.pdf", item="pedido", valor="12/2020", link_la="norvald://obra/formulario.pdf#1:1")],
    }


class Motor(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        url = urlsplit(self.path)
        q = parse_qs(url.query)
        if self.headers.get("Host") != f"127.0.0.1:{PORTA}":
            return self.responder(403, {"erro": "Host"})
        if url.path == "/trabalhos":
            return self.responder(200, [{"nome": "obra", "raiz": PASTA}])
        if url.path == "/ligacoes":
            return self.responder(200, ligacoes(q.get("caminho", [""])[0]))
        if url.path == "/abrir" and "/mudou.pdf#" in q.get("link", [""])[0]:
            return self.responder(200, {"situacao": "aberto", "arquivo": f"{PASTA}/formulario.pdf", "pagina": 1})
        return self.responder(404, {"erro": "caminho desconhecido"})

    def responder(self, codigo, corpo):
        dados = json.dumps(corpo).encode()
        self.send_response(codigo)
        self.send_header("Content-Length", str(len(dados)))
        self.end_headers()
        self.wfile.write(dados)


HTTPServer(("127.0.0.1", PORTA), Motor).serve_forever()
