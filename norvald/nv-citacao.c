/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#include "nv-citacao.h"
#include "nv-trecho.h"

#include "ev-document.h"
#include "ev-document-find.h"
#include "ev-job-scheduler.h"
#include "ev-jobs.h"

struct _NvCitacao {
	EvDocumentModel *model;
	EvView          *view;
	GtkWidget       *aviso;    /* GtkRevealer no canto de baixo */
	GtkWidget       *texto;
	gboolean         pendente;
	int              pagina;
	gboolean         mudou;
	char            *trecho;
	EvJob           *busca;
	guint            espera;
	guint            some;
};

static gboolean
esconder_aviso (gpointer dado)
{
	NvCitacao *c = dado;

	c->some = 0;
	gtk_revealer_set_reveal_child (GTK_REVEALER (c->aviso), FALSE);
	return G_SOURCE_REMOVE;
}

static void
avisar (NvCitacao *c, const char *texto)
{
	gtk_label_set_text (GTK_LABEL (c->texto), texto);
	gtk_revealer_set_reveal_child (GTK_REVEALER (c->aviso), TRUE);
	g_clear_handle_id (&c->some, g_source_remove);
	c->some = g_timeout_add_seconds (8, esconder_aviso, c);
}

/* só a página pedida, na hora: é rápido e diz qual pedaço do trecho existe ali */
static char *
achar_na_pagina (EvDocument *doc, int indice, const char *trecho)
{
	g_auto(GStrv) candidatos = nv_trecho_candidatos (trecho);
	char *achado = NULL;
	EvPage *pagina;

	if (!EV_IS_DOCUMENT_FIND (doc))
		return NULL;

	ev_document_doc_mutex_lock ();
	pagina = ev_document_get_page (doc, indice);
	for (int i = 0; candidatos[i] && !achado; i++) {
		GList *ret = ev_document_find_find_text_extended (EV_DOCUMENT_FIND (doc), pagina, candidatos[i], 0);

		if (ret)
			achado = g_strdup (candidatos[i]);
		g_list_free_full (ret, (GDestroyNotify) ev_find_rectangle_free);
	}
	g_object_unref (pagina);
	ev_document_doc_mutex_unlock ();

	return achado;
}

static void
cancelar_busca (NvCitacao *c)
{
	if (!c->busca)
		return;
	ev_job_cancel (c->busca);
	g_clear_object (&c->busca);
}

static gboolean
aplicar (gpointer dado)
{
	NvCitacao *c = dado;
	EvDocument *doc = ev_document_model_get_document (c->model);
	g_autoptr(GString) aviso = g_string_new (c->mudou ? "O arquivo mudou desde a citação." : NULL);
	g_autofree char *achado = NULL;
	int n, indice;

	c->espera = 0;
	if (!doc || !c->pendente)
		return G_SOURCE_REMOVE;

	n = ev_document_get_n_pages (doc);
	if (n < 1)
		return G_SOURCE_REMOVE;

	if (c->pagina > 0) {
		indice = CLAMP (c->pagina - 1, 0, n - 1);
		ev_document_model_set_page (c->model, indice);

		if (c->trecho) {
			achado = achar_na_pagina (doc, indice, c->trecho);
			g_printerr ("citacao: pagina=%d achou=%s\n", indice + 1, achado ? "sim" : "nao");
			if (achado) {
				cancelar_busca (c);
				c->busca = ev_job_find_new (doc, indice, n, achado, FALSE);
				ev_view_find_search_changed (c->view);
				ev_view_find_started (c->view, EV_JOB_FIND (c->busca));
				ev_view_find_set_highlight_search (c->view, TRUE);
				ev_job_scheduler_push_job (c->busca, EV_JOB_PRIORITY_NONE);
			} else {
				g_string_append_printf (aviso,
					"%sTrecho não encontrado na página %d (o PDF pode ser digitalizado).",
					aviso->len ? " " : "", indice + 1);
			}
		} else {
			g_printerr ("citacao: pagina=%d\n", indice + 1);
		}
	}

	if (aviso->len)
		avisar (c, aviso->str);
	c->pendente = FALSE;
	g_clear_pointer (&c->trecho, g_free);
	return G_SOURCE_REMOVE;
}

static void
agendar (NvCitacao *c)
{
	g_clear_handle_id (&c->espera, g_source_remove);
	/* a janela ainda restaura zoom e modo depois de carregar; esperar evita perder a rolagem */
	c->espera = g_timeout_add (250, aplicar, c);
}

static void
documento_mudou (NvCitacao *c)
{
	cancelar_busca (c);
	if (c->pendente && ev_document_model_get_document (c->model))
		agendar (c);
}

NvCitacao *
nv_citacao_nova (EvDocumentModel *model, EvView *view, GtkOverlay *overlay)
{
	NvCitacao *c = g_new0 (NvCitacao, 1);

	c->model = model;
	c->view = view;
	c->aviso = gtk_revealer_new ();
	c->texto = gtk_label_new (NULL);
	gtk_style_context_add_class (gtk_widget_get_style_context (c->texto), "nv-aviso");
	gtk_label_set_line_wrap (GTK_LABEL (c->texto), TRUE);
	gtk_revealer_set_transition_type (GTK_REVEALER (c->aviso), GTK_REVEALER_TRANSITION_TYPE_CROSSFADE);
	gtk_container_add (GTK_CONTAINER (c->aviso), c->texto);
	gtk_widget_set_halign (c->aviso, GTK_ALIGN_CENTER);
	gtk_widget_set_valign (c->aviso, GTK_ALIGN_END);
	gtk_widget_show_all (c->aviso);
	gtk_overlay_add_overlay (overlay, c->aviso);
	gtk_overlay_set_overlay_pass_through (overlay, c->aviso, TRUE);

	g_signal_connect_swapped (model, "notify::document", G_CALLBACK (documento_mudou), c);
	return c;
}

void
nv_citacao_pedir (NvCitacao *c, int pagina_fisica, const char *trecho, gboolean mudou)
{
	c->pendente = TRUE;
	c->pagina = pagina_fisica;
	c->mudou = mudou;
	g_free (c->trecho);
	c->trecho = g_strdup (trecho);
	if (ev_document_model_get_document (c->model))
		agendar (c);
}

void
nv_citacao_limpar (NvCitacao *c)
{
	if (c->busca) {
		cancelar_busca (c);
		ev_view_find_search_changed (c->view);
		ev_view_find_set_highlight_search (c->view, FALSE);
	}
	g_clear_handle_id (&c->some, g_source_remove);
	gtk_revealer_set_reveal_child (GTK_REVEALER (c->aviso), FALSE);
}

void
nv_citacao_liberar (NvCitacao *c)
{
	if (!c)
		return;
	g_signal_handlers_disconnect_by_data (c->model, c);
	g_clear_handle_id (&c->espera, g_source_remove);
	g_clear_handle_id (&c->some, g_source_remove);
	cancelar_busca (c);
	g_free (c->trecho);
	g_free (c);
}
