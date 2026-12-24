/* Norvald Leitor, 24/12/2026. GPL-2.0-or-later (ver COPYING). */
#include <string.h>

#include "ev-document-annotations.h"
#include "nv-barrinha.h"

struct _NvBarrinha {
	EvDocumentModel *model;
	EvView *view;
	GtkWidget *balao, *partes, *grifar, *nota, *recado;
	char *anotacao;  /* só enquanto o grifo está nascendo */
	gboolean nascendo;
	double x, y;     /* onde a seleção terminou */
	guint some;
};

static gboolean
pode_grifar (NvBarrinha *b)
{
	EvDocument *doc = ev_document_model_get_document (b->model);

	return EV_IS_DOCUMENT_ANNOTATIONS (doc) &&
		ev_document_annotations_can_add_annotation (EV_DOCUMENT_ANNOTATIONS (doc));
}

void
nv_barrinha_esconder (NvBarrinha *b)
{
	g_clear_handle_id (&b->some, g_source_remove);
	gtk_popover_popdown (GTK_POPOVER (b->balao));
}

static void
mostrar (NvBarrinha *b, const char *parte)
{
	GdkRectangle onde = { (int) b->x, (int) b->y - 14, 1, 28 };

	g_clear_handle_id (&b->some, g_source_remove);
	gtk_stack_set_visible_child_name (GTK_STACK (b->partes), parte);
	gtk_popover_set_pointing_to (GTK_POPOVER (b->balao), &onde);
	gtk_popover_popup (GTK_POPOVER (b->balao));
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
	mostrar (b, "recado");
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
	/* o cobre dos grifos do OS (#c8834f a 35%) já misturado ao branco: o PDF multiplica a cor pela do papel */
	static const GdkRGBA cobre = { 0.925, 0.831, 0.758, 1.0 };
	EvDocument *doc = ev_document_model_get_document (b->model);
	EvAnnotationsSaveMask muda = EV_ANNOTATIONS_SAVE_NONE;

	if (!b->nascendo || !EV_IS_DOCUMENT_ANNOTATIONS (doc))
		return;
	ev_document_doc_mutex_lock ();
	if (ev_annotation_set_rgba (annot, &cobre))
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
ao_grifar (NvBarrinha *b)
{
	grifar (b, NULL);
}

static void
ao_anotar (NvBarrinha *b)
{
	gtk_entry_set_text (GTK_ENTRY (b->nota), "");
	mostrar (b, "nota");
	gtk_widget_grab_focus (b->nota);
}

static void
ao_escrever (NvBarrinha *b)
{
	g_autofree char *nota = g_strstrip (g_strdup (gtk_entry_get_text (GTK_ENTRY (b->nota))));

	if (*nota)
		grifar (b, nota);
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
		citado = g_strdup_printf ("“%s” (%s, página %d)", junto->str, nome, ev_document_model_get_page (b->model) + 1);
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
		gtk_widget_set_visible (b->grifar, pode_grifar (b));
		gtk_widget_set_visible (g_object_get_data (G_OBJECT (b->balao), "anotar"), pode_grifar (b));
		mostrar (b, "botoes");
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

static GtkWidget *
botao (NvBarrinha *b, GtkWidget *fila, const char *rotulo, GCallback faz)
{
	GtkWidget *w = gtk_button_new_with_label (rotulo);

	gtk_button_set_relief (GTK_BUTTON (w), GTK_RELIEF_NONE);
	gtk_widget_set_focus_on_click (w, FALSE);
	g_signal_connect_swapped (w, "clicked", faz, b);
	gtk_container_add (GTK_CONTAINER (fila), w);
	return w;
}

NvBarrinha *
nv_barrinha_nova (EvDocumentModel *model, EvView *view)
{
	NvBarrinha *b = g_new0 (NvBarrinha, 1);
	GtkWidget *fila = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);

	b->model = g_object_ref (model);
	b->view = g_object_ref (view);
	b->balao = g_object_ref_sink (gtk_popover_new (GTK_WIDGET (view)));
	/* sem prender o teclado nem o mouse: a seleção continua acesa e a página rola */
	gtk_popover_set_modal (GTK_POPOVER (b->balao), FALSE);
	gtk_popover_set_position (GTK_POPOVER (b->balao), GTK_POS_TOP);
	gtk_style_context_add_class (gtk_widget_get_style_context (b->balao), "nv-barrinha");

	b->partes = gtk_stack_new ();
	/* mesma largura nas três partes: balão que encolhe deixa um pedaço aceso na tela (GTK3 no Wayland) */
	b->grifar = botao (b, fila, "Grifar", G_CALLBACK (ao_grifar));
	g_object_set_data (G_OBJECT (b->balao), "anotar", botao (b, fila, "Anotar", G_CALLBACK (ao_anotar)));
	botao (b, fila, "Copiar", G_CALLBACK (ao_copiar));
	botao (b, fila, "Copiar citação", G_CALLBACK (ao_citar));
	gtk_stack_add_named (GTK_STACK (b->partes), fila, "botoes");

	b->nota = gtk_entry_new ();
	gtk_entry_set_placeholder_text (GTK_ENTRY (b->nota), "Escreva a nota e aperte Enter");
	gtk_entry_set_width_chars (GTK_ENTRY (b->nota), 36);
	gtk_stack_add_named (GTK_STACK (b->partes), b->nota, "nota");

	b->recado = gtk_label_new (NULL);
	gtk_label_set_line_wrap (GTK_LABEL (b->recado), TRUE);
	gtk_label_set_max_width_chars (GTK_LABEL (b->recado), 44);
	gtk_stack_add_named (GTK_STACK (b->partes), b->recado, "recado");
	gtk_container_add (GTK_CONTAINER (b->balao), b->partes);
	gtk_widget_show_all (b->partes);

	g_signal_connect (view, "event-after", G_CALLBACK (depois_do_evento), b);
	g_signal_connect (view, "key-press-event", G_CALLBACK (tecla), b);
	g_signal_connect (b->nota, "key-press-event", G_CALLBACK (tecla), b);
	return b;
}

void
nv_barrinha_liberar (NvBarrinha *b)
{
	g_clear_handle_id (&b->some, g_source_remove);
	g_signal_handlers_disconnect_by_data (b->view, b);
	g_signal_handlers_disconnect_by_data (b->nota, b);
	gtk_widget_destroy (b->balao);
	g_object_unref (b->balao);
	g_object_unref (b->view);
	g_object_unref (b->model);
	g_free (b->anotacao);
	g_free (b);
}
