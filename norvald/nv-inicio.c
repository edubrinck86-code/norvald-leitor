/* Norvald Leitor, 21/12/2026. Tela inicial com os recentes em cartões. Implementa a API de
 * shell/ev-recent-view.h no lugar de ev-recent-view.c (Copyright (C) 2013 Aakash Goenka), sem libgnome-desktop.
 * As miniaturas são desenhadas na hora e não vão para o disco (são conteúdo do documento).
 * GPL-2.0-or-later (ver COPYING). */

#include "config.h"

#include "ev-recent-view.h"
#include "ev-document.h"
#include "ev-document-misc.h"
#include "ev-jobs.h"
#include "ev-job-scheduler.h"
#include "nv-guarda.h"

#define NV_MAX_CARTOES 12
#define NV_LADO_MINIATURA 168

typedef struct {
	GtkWidget *grade;
	GtkWidget *vazio;
	GPtrArray *trabalhos;       /* de EvJob em andamento */
	gulong     mudou_id;
} EvRecentViewPrivate;

enum { ITEM_ACTIVATED, N_SINAIS };

static guint sinais[N_SINAIS];

G_DEFINE_TYPE_WITH_PRIVATE (EvRecentView, ev_recent_view, GTK_TYPE_SCROLLED_WINDOW)

#define GET_PRIVATE(o) ev_recent_view_get_instance_private (o)

static void
largar_trabalho (gpointer dado)
{
	EvJob *job = dado;

	g_signal_handlers_disconnect_matched (job, G_SIGNAL_MATCH_ID,
					      g_signal_lookup ("finished", EV_TYPE_JOB), 0, NULL, NULL, NULL);
	ev_job_cancel (job);
	g_object_unref (job);
}

static void
miniatura_pronta (EvJobThumbnail *job, GtkImage *imagem)
{
	if (!ev_job_is_failed (EV_JOB (job)) && job->thumbnail_surface)
		gtk_image_set_from_surface (imagem, job->thumbnail_surface);
}

static void
documento_carregado (EvJobLoad *job, GtkImage *imagem)
{
	EvDocument *doc = EV_JOB (job)->document;
	EvRecentView *tela = g_object_get_data (G_OBJECT (imagem), "nv-tela");
	EvRecentViewPrivate *priv = GET_PRIVATE (tela);
	double l, a;
	EvJob *mini;

	if (ev_job_is_failed (EV_JOB (job))) {
		/* com senha, fica o cadeado no lugar da página */
		if (g_error_matches (EV_JOB (job)->error, EV_DOCUMENT_ERROR, EV_DOCUMENT_ERROR_ENCRYPTED))
			gtk_image_set_from_icon_name (imagem, "changes-prevent-symbolic", GTK_ICON_SIZE_DIALOG);
		return;
	}
	if (ev_document_get_n_pages (doc) < 1)
		return;

	ev_document_get_page_size (doc, 0, &l, &a);
	mini = ev_job_thumbnail_new_with_target_size (doc, 0, 0,
						      l > a ? NV_LADO_MINIATURA : (int) (NV_LADO_MINIATURA * l / a + 0.5),
						      l > a ? (int) (NV_LADO_MINIATURA * a / l + 0.5) : NV_LADO_MINIATURA);
	ev_job_thumbnail_set_has_frame (EV_JOB_THUMBNAIL (mini), FALSE);
	ev_job_thumbnail_set_output_format (EV_JOB_THUMBNAIL (mini), EV_JOB_THUMBNAIL_SURFACE);
	g_signal_connect_object (mini, "finished", G_CALLBACK (miniatura_pronta), imagem, 0);
	g_ptr_array_add (priv->trabalhos, mini);
	ev_job_scheduler_push_job (mini, EV_JOB_PRIORITY_LOW);
}

static char *
ha_quanto_tempo (time_t quando)
{
	gint64 dias = (g_get_real_time () / G_USEC_PER_SEC - quando) / 86400;

	if (dias <= 0)
		return g_strdup ("hoje");
	if (dias == 1)
		return g_strdup ("ontem");
	return g_strdup_printf ("há %" G_GINT64_FORMAT " dias", dias);
}

static void
cartao_clicado (GtkButton *botao, EvRecentView *tela)
{
	g_signal_emit (tela, sinais[ITEM_ACTIVATED], 0, g_object_get_data (G_OBJECT (botao), "nv-uri"));
}

static GtkWidget *
novo_cartao (EvRecentView *tela, GtkRecentInfo *info)
{
	EvRecentViewPrivate *priv = GET_PRIVATE (tela);
	const char *uri = gtk_recent_info_get_uri (info);
	g_autoptr(GHashTable) memoria = nv_guarda_ler (NULL, uri);
	g_autofree char *quando = ha_quanto_tempo (gtk_recent_info_get_modified (info));
	g_autofree char *detalhe = NULL;
	const char *pagina = g_hash_table_lookup (memoria, "page");
	GtkWidget *botao = gtk_button_new ();
	GtkWidget *caixa = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
	GtkWidget *quadro = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *imagem = gtk_image_new_from_icon_name ("x-office-document-symbolic", GTK_ICON_SIZE_DIALOG);
	GtkWidget *nome = gtk_label_new (gtk_recent_info_get_display_name (info));
	GtkWidget *sub;
	EvJob *job;

	if (pagina)
		detalhe = g_strdup_printf ("pág. %" G_GINT64_FORMAT " · %s",
					   g_ascii_strtoll (pagina, NULL, 10) + 1, quando);
	sub = gtk_label_new (detalhe ? detalhe : quando);

	gtk_style_context_add_class (gtk_widget_get_style_context (botao), "nv-cartao");
	gtk_style_context_add_class (gtk_widget_get_style_context (quadro), "nv-miniatura");
	gtk_style_context_add_class (gtk_widget_get_style_context (sub), "dim-label");
	gtk_widget_set_size_request (quadro, NV_LADO_MINIATURA, NV_LADO_MINIATURA);
	gtk_widget_set_halign (quadro, GTK_ALIGN_CENTER);
	gtk_widget_set_valign (imagem, GTK_ALIGN_CENTER);
	gtk_box_pack_start (GTK_BOX (quadro), imagem, TRUE, TRUE, 0);
	gtk_label_set_ellipsize (GTK_LABEL (nome), PANGO_ELLIPSIZE_MIDDLE);
	gtk_label_set_max_width_chars (GTK_LABEL (nome), 22);
	gtk_box_pack_start (GTK_BOX (caixa), quadro, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (caixa), nome, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (caixa), sub, FALSE, FALSE, 0);
	gtk_container_add (GTK_CONTAINER (botao), caixa);
	gtk_widget_set_tooltip_text (botao, gtk_recent_info_get_display_name (info));
	atk_object_set_name (gtk_widget_get_accessible (botao), gtk_recent_info_get_display_name (info));
	g_object_set_data_full (G_OBJECT (botao), "nv-uri", g_strdup (uri), g_free);
	g_signal_connect (botao, "clicked", G_CALLBACK (cartao_clicado), tela);

	g_object_set_data (G_OBJECT (imagem), "nv-tela", tela);
	job = ev_job_load_new (uri);
	g_signal_connect_object (job, "finished", G_CALLBACK (documento_carregado), imagem, 0);
	g_ptr_array_add (priv->trabalhos, job);
	ev_job_scheduler_push_job (job, EV_JOB_PRIORITY_LOW);

	gtk_widget_show_all (botao);
	return botao;
}

static gboolean
e_nosso (GtkRecentInfo *info)
{
	/* o que este leitor abriu e, para a tela não nascer vazia, o que o Evince abriu */
	static const char *programas[] = { "Leitor", "Document Viewer", "Visualizador de documentos", "evince" };

	for (guint i = 0; i < G_N_ELEMENTS (programas); i++) {
		if (gtk_recent_info_has_application (info, programas[i]))
			return TRUE;
	}
	return FALSE;
}

static int
mais_recente (gconstpointer a, gconstpointer b)
{
	time_t x = gtk_recent_info_get_modified ((GtkRecentInfo *) a);
	time_t y = gtk_recent_info_get_modified ((GtkRecentInfo *) b);

	return x < y ? 1 : x > y ? -1 : 0;
}

static void
recarregar (EvRecentView *tela)
{
	EvRecentViewPrivate *priv = GET_PRIVATE (tela);
	GList *itens = gtk_recent_manager_get_items (gtk_recent_manager_get_default ());
	g_autoptr(GList) antigos = gtk_container_get_children (GTK_CONTAINER (priv->grade));
	int n = 0;

	g_ptr_array_set_size (priv->trabalhos, 0);
	for (GList *l = antigos; l; l = l->next)
		gtk_widget_destroy (l->data);

	itens = g_list_sort (itens, mais_recente);
	for (GList *l = itens; l && n < NV_MAX_CARTOES; l = l->next) {
		GtkRecentInfo *info = l->data;

		if (!e_nosso (info) || !gtk_recent_info_is_local (info) || !gtk_recent_info_exists (info))
			continue;
		gtk_container_add (GTK_CONTAINER (priv->grade), novo_cartao (tela, info));
		n++;
	}
	g_list_free_full (itens, (GDestroyNotify) gtk_recent_info_unref);
	gtk_widget_set_visible (priv->vazio, n == 0);
}

static void
ev_recent_view_dispose (GObject *object)
{
	EvRecentViewPrivate *priv = GET_PRIVATE (EV_RECENT_VIEW (object));

	g_clear_signal_handler (&priv->mudou_id, gtk_recent_manager_get_default ());
	g_clear_pointer (&priv->trabalhos, g_ptr_array_unref);

	G_OBJECT_CLASS (ev_recent_view_parent_class)->dispose (object);
}

static void
ev_recent_view_init (EvRecentView *tela)
{
	EvRecentViewPrivate *priv = GET_PRIVATE (tela);
	GtkWidget *coluna = gtk_box_new (GTK_ORIENTATION_VERTICAL, 16);
	GtkWidget *titulo = gtk_label_new ("Recentes");

	priv->trabalhos = g_ptr_array_new_with_free_func (largar_trabalho);

	gtk_style_context_add_class (gtk_widget_get_style_context (GTK_WIDGET (tela)), "nv-inicio");
	gtk_widget_set_vexpand (GTK_WIDGET (tela), TRUE);
	gtk_container_set_border_width (GTK_CONTAINER (coluna), 32);

	gtk_style_context_add_class (gtk_widget_get_style_context (titulo), "title-1");
	gtk_label_set_xalign (GTK_LABEL (titulo), 0.0);
	gtk_box_pack_start (GTK_BOX (coluna), titulo, FALSE, FALSE, 0);

	priv->vazio = gtk_label_new ("Nenhum documento recente. Use Abrir… ou arraste um arquivo para cá.");
	gtk_style_context_add_class (gtk_widget_get_style_context (priv->vazio), "dim-label");
	gtk_label_set_xalign (GTK_LABEL (priv->vazio), 0.0);
	gtk_label_set_line_wrap (GTK_LABEL (priv->vazio), TRUE);
	gtk_box_pack_start (GTK_BOX (coluna), priv->vazio, FALSE, FALSE, 0);

	priv->grade = gtk_flow_box_new ();
	gtk_flow_box_set_selection_mode (GTK_FLOW_BOX (priv->grade), GTK_SELECTION_NONE);
	gtk_flow_box_set_max_children_per_line (GTK_FLOW_BOX (priv->grade), 8);
	gtk_flow_box_set_column_spacing (GTK_FLOW_BOX (priv->grade), 16);
	gtk_flow_box_set_row_spacing (GTK_FLOW_BOX (priv->grade), 16);
	gtk_widget_set_valign (priv->grade, GTK_ALIGN_START);
	gtk_widget_set_halign (priv->grade, GTK_ALIGN_START);
	gtk_flow_box_set_homogeneous (GTK_FLOW_BOX (priv->grade), TRUE);
	gtk_box_pack_start (GTK_BOX (coluna), priv->grade, FALSE, FALSE, 0);
	gtk_widget_set_halign (priv->grade, GTK_ALIGN_FILL);

	gtk_container_add (GTK_CONTAINER (tela), coluna);
	gtk_widget_show (titulo);
	gtk_widget_show (priv->grade);
	gtk_widget_show (coluna);

	priv->mudou_id = g_signal_connect_swapped (gtk_recent_manager_get_default (), "changed",
						   G_CALLBACK (recarregar), tela);
	recarregar (tela);
}

static void
ev_recent_view_class_init (EvRecentViewClass *klass)
{
	G_OBJECT_CLASS (klass)->dispose = ev_recent_view_dispose;

	sinais[ITEM_ACTIVATED] = g_signal_new ("item-activated", EV_TYPE_RECENT_VIEW, G_SIGNAL_RUN_LAST,
					       0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_STRING);
}

GtkWidget *
ev_recent_view_new (void)
{
	return GTK_WIDGET (g_object_new (EV_TYPE_RECENT_VIEW, NULL));
}
