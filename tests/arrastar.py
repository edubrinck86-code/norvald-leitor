# Norvald Leitor, 22/12/2026. Janela de origem para o teste de arrastar e soltar. GPL-2.0-or-later.
import sys
from pathlib import Path

import gi

gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
from gi.repository import Gdk, Gtk

uri = Path(sys.argv[1]).resolve().as_uri()
janela = Gtk.Window(title="origem")
janela.set_decorated(False)
botao = Gtk.Button(label="arraste")
botao.drag_source_set(Gdk.ModifierType.BUTTON1_MASK, [], Gdk.DragAction.COPY)
botao.drag_source_add_uri_targets()
botao.connect("drag-data-get", lambda w, c, dados, i, t: dados.set_uris([uri]))
janela.add(botao)
janela.resize(120, 120)
janela.move(1270, 20)
janela.show_all()
Gtk.main()
