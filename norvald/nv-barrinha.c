/* Norvald Leitor, 24/12/2026. GPL-2.0-or-later (ver COPYING). */
#include <string.h>

#include "ev-document-annotations.h"
#include "nv-barrinha.h"
#include "nv-lugares.h"
#include "nv-traco.h"

struct _NvBarrinha {
	EvDocumentModel *model;
	EvView *view;
	GtkWidget *balao, *fila, *cores, *anotar, *nota_linha, *nota, *recado;
	GtkWidget *risco, *onde, *onde_rotulo, *rolagem, *lista;  /* "Em N lugares" e o que ele abre */
	char *anotacao;  /* só enquanto o grifo está nascendo */
	int cor;
	gboolean nascendo;
	double x, y;     /* onde a seleção terminou */
	guint some, espera;
	GCancellable *pergunta;
	NvLugares *lugares;
};

typedef enum { BOTOES, LUGARES, NOTA, RECADO } Parte;

/* as mesmas quatro do Grifos e da Biblioteca */
static const struct { const char *nome, *classe; double r, g, b; } cores[] = {
	{ "Grifar em cobre", "nv-cobre", 200, 131, 79 },
	{ "Grifar em musgo", "nv-musgo", 104, 146, 104 },
	{ "Grifar em âmbar", "nv-ambar", 226, 178, 64 },
	{ "Grifar em vinho", "nv-vinho", 172, 82, 92 },
};

static gboolean
pode_grifar (NvBarrinha *b)
{
	EvDocument *doc = ev_document_model_get_document (b->model);

	return EV_IS_DOCUMENT_ANNOTATIONS (doc) &&
		ev_document_annotations_can_add_annotation (EV_DOCUMENT_ANNOTATIONS (doc));
}

static void
esquecer_pergunta (NvBarrinha *b)
{
	g_clear_handle_id (&b->espera, g_source_remove);
	if (b->pergunta)
		g_cancellable_cancel (b->pergunta);
	g_clear_object (&b->pergunta);
}

void
nv_barrinha_esconder (NvBarrinha *b)
{
	g_clear_handle_id (&b->some, g_source_remove);
	esquecer_pergunta (b);
	gtk_popover_popdown (GTK_POPOVER (b->balao));
}

static void
mostrar (NvBarrinha *b, Parte parte)
{
	GdkRectangle onde = { (int) b->x, (int) b->y - 14, 1, 28 };

	g_clear_handle_id (&b->some, g_source_remove);
	/* balão que encolhe aberto deixa um pedaço aceso na tela (GTK3 no Wayland): ele muda de tamanho fechado */
	gtk_widget_hide (b->balao);
	gtk_widget_set_visible (b->fila, parte != RECADO);
	gtk_widget_set_visible (b->rolagem, parte == LUGARES);
	gtk_widget_set_visible (b->nota_linha, parte == NOTA);
	gtk_widget_set_visible (b->recado, parte == RECADO);
	gtk_popover_set_pointing_to (GTK_POPOVER (b->balao), &onde);
	gtk_popover_popup (GTK_POPOVER (b->balao));
}

/* onde o ponto da seleção cai no documento: com a rolagem contínua, a página corrente pode ser outra */
static int
pagina_da_selecao (NvBarrinha *b)
{
	EvDocument *doc = ev_document_model_get_document (b->model);
	int agora = ev_document_model_get_page (b->model), ultima = ev_document_get_n_pages (doc) - 1;
	double x = b->x + gtk_adjustment_get_value (gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (b->view)));
	double y = b->y + gtk_adjustment_get_value (gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (b->view)));

	for (int p = MAX (0, agora - 3); p <= MIN (ultima, agora + 3); p++) {
		GdkRectangle area;
		GtkBorder borda;

		if (ev_view_get_page_extents (b->view, p, &area, &borda) &&
		    x >= area.x && x < area.x + area.width && y >= area.y && y < area.y + area.height)
			return p + 1;
	}
	return agora + 1;
}

static GtkWidget *
rotulo (const char *texto, const char *classe)
{
	GtkWidget *w = gtk_label_new (texto);

	gtk_label_set_xalign (GTK_LABEL (w), 0);
	gtk_label_set_ellipsize (GTK_LABEL (w), PANGO_ELLIPSIZE_END);
	gtk_style_context_add_class (gtk_widget_get_style_context (w), classe);
	return w;
}

static void
abrir_lugar (GtkWidget *w, NvBarrinha *b)
{
	nv_lugar_abrir (g_object_get_data (G_OBJECT (w), "nv-lugar"));
	nv_barrinha_esconder (b);
}

static void
por_grupo (NvBarrinha *b, const char *dado)
{
	gtk_container_add (GTK_CONTAINER (b->lista), rotulo (dado, "nv-dado"));
}

static void
montar_lista (NvBarrinha *b)
{
	const char *grupo = NULL;

	gtk_container_foreach (GTK_CONTAINER (b->lista), (GtkCallback) gtk_widget_destroy, NULL);
	for (guint i = 0; i < b->lugares->lugares->len; i++) {
		NvLugar *l = g_ptr_array_index (b->lugares->lugares, i);
		GtkWidget *w = gtk_button_new (), *linha = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12), *nome = rotulo (l->nome, "nv-nome");

		if (!grupo || !g_str_equal (grupo, l->dado))
			por_grupo (b, l->dado);
		grupo = l->dado;
		gtk_label_set_max_width_chars (GTK_LABEL (nome), 30);
		gtk_widget_set_tooltip_text (nome, l->nome);
		gtk_box_pack_start (GTK_BOX (linha), nome, TRUE, TRUE, 0);
		gtk_box_pack_end (GTK_BOX (linha), rotulo (l->detalhe, "nv-detalhe"), FALSE, FALSE, 0);
		gtk_container_add (GTK_CONTAINER (w), linha);
		gtk_button_set_relief (GTK_BUTTON (w), GTK_RELIEF_NONE);
		gtk_widget_set_focus_on_click (w, FALSE);
		gtk_widget_set_sensitive (w, l->caminho || l->grifo);
		g_object_set_data (G_OBJECT (w), "nv-lugar", l);
		g_signal_connect (w, "clicked", G_CALLBACK (abrir_lugar), b);
		gtk_container_add (GTK_CONTAINER (b->lista), w);
	}
	for (guint i = 0; i < b->lugares->sozinhos->len; i++) {
		por_grupo (b, g_ptr_array_index (b->lugares->sozinhos, i));
		gtk_container_add (GTK_CONTAINER (b->lista), rotulo ("Só aparece aqui", "nv-detalhe"));
	}
	for (guint i = 0; i < b->lugares->fora->len; i++) {
		g_autofree char *s = g_strdup_printf ("Não deu para procurar em %s", (char *) g_ptr_array_index (b->lugares->fora, i));

		gtk_container_add (GTK_CONTAINER (b->lista), rotulo (s, "nv-detalhe"));
	}
	gtk_widget_show_all (b->lista);
}

static void
por_onde (NvBarrinha *b, const char *texto, gboolean clicavel)
{
	gtk_widget_set_visible (b->onde, texto != NULL);
	gtk_widget_set_visible (b->risco, texto != NULL);
	gtk_label_set_text (GTK_LABEL (b->onde_rotulo), texto ? texto : "");
	gtk_widget_set_sensitive (b->onde, clicavel);
}

static void
respondeu (GObject *origem, GAsyncResult *resultado, gpointer dado)
{
	g_autoptr(GError) erro = NULL;
	NvLugares *l = nv_lugares_resposta (resultado, &erro);
	NvBarrinha *b = dado;
	gboolean com_dado;

	if (g_error_matches (erro, G_IO_ERROR, G_IO_ERROR_CANCELLED))
		return;  /* a barrinha já fechou, e pode nem existir mais */
	esquecer_pergunta (b);
	g_clear_pointer (&b->lugares, nv_lugares_liberar);
	b->lugares = l;
	com_dado = l && (l->lugares->len || l->sozinhos->len);
	if (com_dado) {
		g_autofree char *s = g_strdup_printf ("Em %u lugar%s", l->lugares->len, l->lugares->len > 1 ? "es" : "");

		montar_lista (b);
		por_onde (b, l->lugares->len ? s : "Só aparece aqui", TRUE);
	} else {
		por_onde (b, NULL, FALSE);
	}
	/* quem já está escrevendo a nota não perde o lugar */
	if (!gtk_widget_get_visible (b->nota_linha) || !gtk_widget_get_visible (b->balao))
		mostrar (b, BOTOES);
}

static gboolean
demorou (gpointer dado)
{
	NvBarrinha *b = dado;

	b->espera = 0;
	mostrar (b, BOTOES);
	return G_SOURCE_REMOVE;
}

/* a barrinha sobe já com a resposta quando ela é rápida; se passar de um piscar, sobe com "Procurando…" */
static void
subir (NvBarrinha *b)
{
	g_autofree char *texto = ev_view_get_selected_text (b->view);
	EvDocument *doc = ev_document_model_get_document (b->model);
	g_autoptr(GFile) f = g_file_new_for_uri (ev_document_get_uri (doc));
	g_autofree char *aqui = g_file_get_path (f);

	esquecer_pergunta (b);
	if (!texto || !*texto) {
		por_onde (b, NULL, FALSE);
		mostrar (b, BOTOES);
	} else if (g_utf8_strlen (texto, -1) > NV_LUGARES_LIMITE) {
		por_onde (b, "Trecho longo demais", FALSE);
		mostrar (b, BOTOES);
	} else {
		por_onde (b, "Procurando…", FALSE);
		b->pergunta = g_cancellable_new ();
		b->espera = g_timeout_add (120, demorou, b);
		nv_lugares_pedir (texto, aqui, pagina_da_selecao (b), b->pergunta, respondeu, b);
	}
}

static void
ao_ver_lugares (NvBarrinha *b)
{
	mostrar (b, gtk_widget_get_visible (b->rolagem) ? BOTOES : LUGARES);
}

static gboolean
sumir_cb (gpointer dados)
{
	NvBarrinha *b = dados;

	b->some = 0;
	gtk_popover_popdown (GTK_POPOVER (b->balao));
	return G_SOURCE_REMOVE;
}

void
nv_barrinha_recado (NvBarrinha *b, const char *texto)
{
	gtk_label_set_text (GTK_LABEL (b->recado), texto);
	mostrar (b, RECADO);
	b->some = g_timeout_add (strlen (texto) > 40 ? 6000 : 2200, sumir_cb, b);
}

static void
grifar (NvBarrinha *b, const char *anotacao)
{
	b->anotacao = g_strdup (anotacao);
	b->nascendo = TRUE;
	if (ev_view_add_text_markup_annotation_for_selected_text (b->view))
		nv_barrinha_esconder (b);
	b->nascendo = FALSE;
	g_clear_pointer (&b->anotacao, g_free);
	gtk_widget_grab_focus (GTK_WIDGET (b->view));
}

void
nv_barrinha_vestir (NvBarrinha *b, EvAnnotation *annot)
{
	/* a cor a 35% já misturada ao branco: o PDF multiplica a cor pela do papel */
	const double f = 0.35 / 255;
	const GdkRGBA cor = { 0.65 + cores[b->cor].r * f, 0.65 + cores[b->cor].g * f, 0.65 + cores[b->cor].b * f, 1.0 };
	EvDocument *doc = ev_document_model_get_document (b->model);
	EvAnnotationsSaveMask muda = EV_ANNOTATIONS_SAVE_NONE;

	if (!b->nascendo || !EV_IS_DOCUMENT_ANNOTATIONS (doc))
		return;
	ev_document_doc_mutex_lock ();
	if (ev_annotation_set_rgba (annot, &cor))
		muda |= EV_ANNOTATIONS_SAVE_COLOR;
	if (b->anotacao && ev_annotation_set_contents (annot, b->anotacao))
		muda |= EV_ANNOTATIONS_SAVE_CONTENTS;
	if (muda != EV_ANNOTATIONS_SAVE_NONE)
		ev_document_annotations_save_annotation (EV_DOCUMENT_ANNOTATIONS (doc), annot, muda);
	ev_document_doc_mutex_unlock ();
	/* seleção que passa de uma página faz um grifo por página: a nota fica no primeiro */
	g_clear_pointer (&b->anotacao, g_free);
	ev_view_reload (b->view);
}

static void
ao_grifar (GtkWidget *w, NvBarrinha *b)
{
	b->cor = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (w), "nv-cor"));
	grifar (b, NULL);
}

static void
ao_anotar (NvBarrinha *b)
{
	gtk_entry_set_text (GTK_ENTRY (b->nota), "");
	mostrar (b, NOTA);
	gtk_widget_grab_focus (b->nota);
}

static void
ao_escrever (NvBarrinha *b)
{
	g_autofree char *nota = g_strstrip (g_strdup (gtk_entry_get_text (GTK_ENTRY (b->nota))));

	if (*nota) {
		b->cor = 0;
		grifar (b, nota);
	}
}

static void
copiar (NvBarrinha *b, gboolean citar)
{
	g_autofree char *texto = ev_view_get_selected_text (b->view);

	if (!texto)
		return;
	if (citar) {
		EvDocument *doc = ev_document_model_get_document (b->model);
		g_autoptr(GFile) f = g_file_new_for_uri (ev_document_get_uri (doc));
		g_autofree char *nome = g_file_get_basename (f);
		g_auto(GStrv) palavras = g_strsplit_set (texto, " \n\r\t", -1);
		g_autoptr(GString) junto = g_string_new (NULL);
		g_autofree char *citado = NULL;

		for (int i = 0; palavras[i]; i++)
			if (*palavras[i])
				g_string_append_printf (junto, "%s%s", junto->len ? " " : "", palavras[i]);
		citado = g_strdup_printf ("“%s” (%s, página %d)", junto->str, nome, pagina_da_selecao (b));
		gtk_clipboard_set_text (gtk_widget_get_clipboard (GTK_WIDGET (b->view), GDK_SELECTION_CLIPBOARD), citado, -1);
	} else {
		gtk_clipboard_set_text (gtk_widget_get_clipboard (GTK_WIDGET (b->view), GDK_SELECTION_CLIPBOARD), texto, -1);
	}
	nv_barrinha_recado (b, citar ? "Citação copiada" : "Copiado");
}

static void
ao_copiar (NvBarrinha *b)
{
	copiar (b, FALSE);
}

static void
ao_citar (NvBarrinha *b)
{
	copiar (b, TRUE);
}

/* "event-after" vem depois de a vista tratar o clique: a seleção já está pronta */
static void
depois_do_evento (GtkWidget *w, GdkEvent *ev, NvBarrinha *b)
{
	if (ev->type == GDK_BUTTON_PRESS || ev->type == GDK_SCROLL) {
		nv_barrinha_esconder (b);
	} else if (ev->type == GDK_BUTTON_RELEASE && ev->button.button == GDK_BUTTON_PRIMARY &&
		   ev->button.window == gtk_widget_get_window (w) && ev_view_get_has_selection (b->view)) {
		b->x = ev->button.x;
		b->y = ev->button.y;
		gtk_widget_set_visible (b->cores, pode_grifar (b));
		gtk_widget_set_visible (b->anotar, pode_grifar (b));
		subir (b);
	}
}

static gboolean
tecla (GtkWidget *w, GdkEventKey *ev, NvBarrinha *b)
{
	/* o "activate" da caixa não dispara dentro do balão (visto em 24/12 no Wayland): o Enter é tratado aqui */
	if (w == b->nota && (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter)) {
		ao_escrever (b);
		return GDK_EVENT_STOP;
	}
	if (ev->keyval != GDK_KEY_Escape || !gtk_widget_get_visible (b->balao))
		return GDK_EVENT_PROPAGATE;
	nv_barrinha_esconder (b);
	gtk_widget_grab_focus (GTK_WIDGET (b->view));
	return GDK_EVENT_STOP;
}

static gboolean
desenhar (GtkWidget *w, cairo_t *cr, gpointer caminho)
{
	GtkStyleContext *c = gtk_widget_get_style_context (w);
	GdkRGBA cor;

	gtk_style_context_get_color (c, gtk_style_context_get_state (c), &cor);
	gdk_cairo_set_source_rgba (cr, &cor);
	nv_traco_desenhar (cr, caminho, gtk_widget_get_allocated_width (w));
	return TRUE;
}

static GtkWidget *
icone (const char *traco)
{
	GtkWidget *w = gtk_drawing_area_new ();

	gtk_widget_set_size_request (w, 18, 18);
	gtk_widget_set_valign (w, GTK_ALIGN_CENTER);
	g_signal_connect (w, "draw", G_CALLBACK (desenhar), (gpointer) traco);
	return w;
}

static GtkWidget *
botao (GtkWidget *fila, GtkWidget *dentro, const char *nome, const char *classe)
{
	GtkWidget *w = gtk_button_new ();

	gtk_container_add (GTK_CONTAINER (w), dentro);
	gtk_button_set_relief (GTK_BUTTON (w), GTK_RELIEF_NONE);
	gtk_widget_set_focus_on_click (w, FALSE);
	gtk_style_context_add_class (gtk_widget_get_style_context (w), classe);
	if (nome) {
		gtk_widget_set_tooltip_text (w, nome);
		atk_object_set_name (gtk_widget_get_accessible (w), nome);
	}
	gtk_container_add (GTK_CONTAINER (fila), w);
	return w;
}

NvBarrinha *
nv_barrinha_nova (EvDocumentModel *model, EvView *view)
{
	NvBarrinha *b = g_new0 (NvBarrinha, 1);
	GtkWidget *tudo = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0), *dentro;

	b->model = g_object_ref (model);
	b->view = g_object_ref (view);
	b->balao = g_object_ref_sink (gtk_popover_new (GTK_WIDGET (view)));
	/* sem prender o teclado nem o mouse: a seleção continua acesa e a página rola */
	gtk_popover_set_modal (GTK_POPOVER (b->balao), FALSE);
	gtk_popover_set_position (GTK_POPOVER (b->balao), GTK_POS_BOTTOM);
	gtk_style_context_add_class (gtk_widget_get_style_context (b->balao), "nv-barrinha");

	b->fila = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
	b->cores = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
	for (guint i = 0; i < G_N_ELEMENTS (cores); i++) {
		GtkWidget *w;

		dentro = gtk_event_box_new ();
		gtk_widget_set_size_request (dentro, 20, 13);
		gtk_widget_set_halign (dentro, GTK_ALIGN_CENTER);
		gtk_widget_set_valign (dentro, GTK_ALIGN_CENTER);
		gtk_style_context_add_class (gtk_widget_get_style_context (dentro), "nv-amostra");
		gtk_style_context_add_class (gtk_widget_get_style_context (dentro), cores[i].classe);
		w = botao (b->cores, dentro, cores[i].nome, "nv-cor");
		g_object_set_data (G_OBJECT (w), "nv-cor", GINT_TO_POINTER ((int) i));
		g_signal_connect (w, "clicked", G_CALLBACK (ao_grifar), b);
	}
	gtk_container_add (GTK_CONTAINER (b->cores), gtk_separator_new (GTK_ORIENTATION_VERTICAL));
	gtk_container_add (GTK_CONTAINER (b->fila), b->cores);
	b->anotar = botao (b->fila, icone (NV_TRACO_ANOTAR), "Anotar", "nv-acao");
	g_signal_connect_swapped (b->anotar, "clicked", G_CALLBACK (ao_anotar), b);
	g_signal_connect_swapped (botao (b->fila, icone (NV_TRACO_COPIAR), "Copiar", "nv-acao"), "clicked", G_CALLBACK (ao_copiar), b);
	g_signal_connect_swapped (botao (b->fila, icone (NV_TRACO_CITAR), "Copiar citação", "nv-acao"), "clicked", G_CALLBACK (ao_citar), b);

	b->risco = gtk_separator_new (GTK_ORIENTATION_VERTICAL);
	gtk_container_add (GTK_CONTAINER (b->fila), b->risco);
	dentro = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	b->onde_rotulo = gtk_label_new (NULL);
	gtk_container_add (GTK_CONTAINER (dentro), icone (NV_TRACO_FIOS));
	gtk_container_add (GTK_CONTAINER (dentro), b->onde_rotulo);
	b->onde = botao (b->fila, dentro, NULL, "nv-onde");
	g_signal_connect_swapped (b->onde, "clicked", G_CALLBACK (ao_ver_lugares), b);
	gtk_container_add (GTK_CONTAINER (tudo), b->fila);

	b->lista = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	b->rolagem = gtk_scrolled_window_new (NULL, NULL);
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (b->rolagem), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_propagate_natural_height (GTK_SCROLLED_WINDOW (b->rolagem), TRUE);
	gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (b->rolagem), 240);
	gtk_style_context_add_class (gtk_widget_get_style_context (b->rolagem), "nv-baixo");
	gtk_container_add (GTK_CONTAINER (b->rolagem), b->lista);
	gtk_container_add (GTK_CONTAINER (tudo), b->rolagem);

	b->nota = gtk_entry_new ();
	gtk_entry_set_placeholder_text (GTK_ENTRY (b->nota), "Escreva a nota e aperte Enter");
	gtk_entry_set_width_chars (GTK_ENTRY (b->nota), 24);
	/* o GTK3 apaga o texto de ajuda assim que o cursor entra: o Enter fica dito ao lado */
	b->nota_linha = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_style_context_add_class (gtk_widget_get_style_context (b->nota_linha), "nv-baixo");
	gtk_box_pack_start (GTK_BOX (b->nota_linha), b->nota, TRUE, TRUE, 0);
	gtk_box_pack_end (GTK_BOX (b->nota_linha), rotulo ("Enter guarda a nota", "nv-detalhe"), FALSE, FALSE, 8);
	gtk_container_add (GTK_CONTAINER (tudo), b->nota_linha);

	b->recado = gtk_label_new (NULL);
	gtk_label_set_line_wrap (GTK_LABEL (b->recado), TRUE);
	gtk_label_set_max_width_chars (GTK_LABEL (b->recado), 44);
	gtk_container_add (GTK_CONTAINER (tudo), b->recado);
	gtk_container_add (GTK_CONTAINER (b->balao), tudo);
	gtk_widget_show_all (tudo);

	g_signal_connect (view, "event-after", G_CALLBACK (depois_do_evento), b);
	g_signal_connect (view, "key-press-event", G_CALLBACK (tecla), b);
	g_signal_connect (b->nota, "key-press-event", G_CALLBACK (tecla), b);
	return b;
}

void
nv_barrinha_liberar (NvBarrinha *b)
{
	g_clear_handle_id (&b->some, g_source_remove);
	esquecer_pergunta (b);
	g_clear_pointer (&b->lugares, nv_lugares_liberar);
	g_signal_handlers_disconnect_by_data (b->view, b);
	g_signal_handlers_disconnect_by_data (b->nota, b);
	gtk_widget_destroy (b->balao);
	g_object_unref (b->balao);
	g_object_unref (b->view);
	g_object_unref (b->model);
	g_free (b->anotacao);
	g_free (b);
}
