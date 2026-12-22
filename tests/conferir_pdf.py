# Norvald Leitor, 22/12/2026. Perguntas de sim ou não sobre os PDFs que o teste de uso salva. GPL-2.0-or-later.
import sys

modo, arquivo, *resto = sys.argv[1:]

if modo == "campo":  # acha na foto o azul claro do primeiro campo de formulário
    from PIL import Image

    img = Image.open(arquivo).convert("RGB")
    # a partir de x=280: a miniatura na lateral também tem o campo
    azuis = [(x, y) for y in range(img.height) for x in range(280, img.width)
             if (lambda r, g, b: b > 235 and 190 < r < 225 and 195 < g < 230)(*img.getpixel((x, y)))]
    if not azuis:
        sys.exit(1)
    y0 = azuis[0][1]
    x0 = min(x for x, y in azuis if y == y0)
    print(x0 + 60, y0 + 10)
    sys.exit(0)

from pypdf import PdfReader

leitor = PdfReader(arquivo)
if modo == "destaque":
    tipos = [a.get_object().get("/Subtype") for p in leitor.pages for a in (p.get("/Annots") or [])]
    sys.exit(0 if "/Highlight" in tipos else 1)
if modo == "campo-valor":
    nome, valor = resto
    salvo = (leitor.get_fields() or {}).get(nome, {}).get("/V")
    print(f"campo {nome}: {salvo!r}")
    sys.exit(0 if salvo == valor else 1)
if modo == "paginas":
    sys.exit(0 if len(leitor.pages) == int(resto[0]) else 1)
sys.exit(2)
