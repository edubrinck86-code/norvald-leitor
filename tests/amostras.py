# Norvald Leitor, 21/12/2026. GPL-2.0-or-later. Gera os PDFs de teste (texto inventado, nada de ninguém).
# uso: python3 amostras.py <pasta>
import sys
from pathlib import Path

from PIL import Image, ImageDraw
from reportlab.lib.pagesizes import A4
from reportlab.pdfgen import canvas

PASTA = Path(sys.argv[1])
PASTA.mkdir(parents=True, exist_ok=True)
L, A = A4
FRASE = "A lareira do observatório guardava o calor enquanto a chuva riscava as janelas altas."
CAPITULOS = ["A chegada", "O mapa de cobre", "A estante", "A torre", "O retorno"]


def cabecalho(c, titulo, pagina):
    c.setFont("Times-Bold", 20)
    c.drawString(72, A - 90, titulo)
    c.setFont("Times-Roman", 9)
    c.drawRightString(L - 72, 48, str(pagina))


def paragrafos(c, pagina):
    c.setFont("Times-Roman", 12)
    y = A - 130
    for i in range(30):
        linha = f"Linha {i + 1} da folha {pagina}: o relojoeiro anotava cada engrenagem no caderno verde."
        if pagina == 3 and i == 8:
            linha = FRASE
        if pagina == 3 and i == 14:
            linha = "No fundo da gaveta, o astrolábio de latão esperava por alguém que soubesse"
        if pagina == 3 and i == 15:
            linha = "ler as estrelas sem pressa e sem instrumento novo nenhum."
        c.drawString(72, y, linha)
        y -= 19


def texto():
    c = canvas.Canvas(str(PASTA / "texto.pdf"), pagesize=A4)
    c.setTitle("Caderno do observatorio")
    for p in range(1, 6):
        c.bookmarkPage(f"cap{p}")
        c.addOutlineEntry(f"{p}. {CAPITULOS[p - 1]}", f"cap{p}", 0)
        cabecalho(c, f"{p}. {CAPITULOS[p - 1]}", p)
        paragrafos(c, p)
        c.showPage()
    c.showOutline()
    c.save()


def formulario():
    c = canvas.Canvas(str(PASTA / "formulario.pdf"), pagesize=A4)
    c.setTitle("Ficha de emprestimo")
    cabecalho(c, "Ficha de empréstimo", 1)
    f = c.acroForm
    c.setFont("Times-Roman", 12)
    c.drawString(72, A - 140, "Título do volume:")
    f.textfield(name="volume", x=200, y=A - 146, width=240, height=20, value="Atlas das nuvens")
    c.drawString(72, A - 180, "Devolver na chuva")
    f.checkbox(name="chuva", x=200, y=A - 184, checked=True)
    c.drawString(72, A - 220, "Estante:")
    f.choice(name="estante", x=200, y=A - 226, width=120, height=20, options=["Norte", "Sul"], value="Norte")
    c.save()


def senha():
    c = canvas.Canvas(str(PASTA / "senha.pdf"), pagesize=A4, encrypt="amostra")
    c.setTitle("Carta fechada")
    cabecalho(c, "Documento protegido", 1)
    c.save()


def escaneado():
    img = Image.new("L", (1000, 1414), 235)
    d = ImageDraw.Draw(img)
    for i in range(40):
        d.rectangle([110, 160 + i * 28, 110 + 720 - (i % 5) * 60, 170 + i * 28], fill=70)
    img.save(PASTA / "pagina.png")
    c = canvas.Canvas(str(PASTA / "escaneado.pdf"), pagesize=A4)
    c.setTitle("Folhas digitalizadas")
    for _ in range(2):
        c.drawImage(str(PASTA / "pagina.png"), 0, 0, L, A)
        c.showPage()
    c.save()
    (PASTA / "pagina.png").unlink()


texto()
formulario()
senha()
escaneado()
