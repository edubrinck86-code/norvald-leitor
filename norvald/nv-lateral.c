/* Norvald Leitor, 21/12/2026. A lateral no jeito da janela Arquivos (lista de seções com ícone e nome).
 * Implementa a API de shell/ev-sidebar.h; parte do código vem de shell/ev-sidebar.c do Evince
 * (Copyright (C) 2004 Red Hat, Inc., 2018 Germán Poo-Caamaño). GPL-2.0-or-later (ver COPYING). */

#include "config.h"

#include "ev-sidebar.h"
#include "ev-sidebar-page.h"

enum { PROP_0, PROP_CURRENT_PAGE };

typedef struct {
	GtkWidget *lista;
	GtkWidget *stack;

	EvDocumentModel *model;
} EvSidebarPrivate;

G_DEFINE_TYPE_WITH_PRIVATE (EvSidebar, ev_sidebar, GTK_TYPE_BOX)

#define GET_PRIVATE(o) ev_sidebar_get_instance_private (o)

/* os nomes vêm dos identificadores que a janela usa; a ordem é a da lista */
static const struct {
	const char *id;
	const char *nome;
} secoes[] = {
	{ "thumbnails",  "Páginas" },
	{ "links",       "Sumário" },
	{ "annotations", "Anotações" },
	{ "bookmarks",   "Marcadores" },
	{ "ligacoes",    "Ligações" },
	{ "attachments", "Anexos" },
	{ "layers",      "Camadas" },
};

static void
marcar_linha (EvSidebar *sidebar)
{
	EvSidebarPrivate *priv = GET_PRIVATE (sidebar);
	GtkWidget *atual = gtk_stack_get_visible_child (GTK_STACK (priv->stack));
	g_autoptr(GList) linhas = gtk_container_get_children (GTK_CONTAINER (priv->lista));

	for (GList *l = linhas; l; l = l->next) {
		if (g_object_get_data (G_OBJECT (l->data), "nv-pagina") == atual)
			gtk_list_box_select_row (GTK_LIST_BOX (priv->lista), l->data);
	}
}

static void
filho_mudou (GObject *stack, GParamSpec *pspec, EvSidebar *sidebar)
{
	if (gtk_widget_in_destruction (GTK_WIDGET (sidebar)))
		return;
	marcar_linha (sidebar);
	if (gtk_stack_get_visible_child_name (GTK_STACK (stack)))
		g_object_notify (G_OBJECT (sidebar), "current-page");
}

static void
linha_ativada (GtkListBox *lista, GtkListBoxRow *linha, EvSidebar *sidebar)
{
	ev_sidebar_set_page (sidebar, g_object_get_data (G_OBJECT (linha), "nv-pagina"));
}

GtkWidget *
ev_sidebar_get_current_page (EvSidebar *ev_sidebar)
{
	EvSidebarPrivate *priv = GET_PRIVATE (ev_sidebar);

	return gtk_stack_get_visible_child (GTK_STACK (priv->stack));
}

static void
ev_sidebar_set_property (GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
	if (prop_id == PROP_CURRENT_PAGE)
		ev_sidebar_set_page (EV_SIDEBAR (object), g_value_get_object (value));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
}

static void
ev_sidebar_get_property (GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	if (prop_id == PROP_CURRENT_PAGE)
		g_value_set_object (value, ev_sidebar_get_current_page (EV_SIDEBAR (object)));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
}

static void
ev_sidebar_class_init (EvSidebarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->get_property = ev_sidebar_get_property;
	object_class->set_property = ev_sidebar_set_property;

	g_object_class_install_property (object_class, PROP_CURRENT_PAGE,
					 g_param_spec_object ("current-page", "Current page",
							      "The currently visible page", GTK_TYPE_WIDGET,
							      G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static void
ev_sidebar_init (EvSidebar *sidebar)
{
	EvSidebarPrivate *priv = GET_PRIVATE (sidebar);
	GtkWidget *separador = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);

	gtk_orientable_set_orientation (GTK_ORIENTABLE (sidebar), GTK_ORIENTATION_VERTICAL);
	gtk_style_context_add_class (gtk_widget_get_style_context (GTK_WIDGET (sidebar)), "nv-lateral");
	gtk_widget_set_size_request (GTK_WIDGET (sidebar), 180, -1);

	priv->lista = gtk_list_box_new ();
	gtk_style_context_add_class (gtk_widget_get_style_context (priv->lista), "nv-secoes");
	g_signal_connect (priv->lista, "row-activated", G_CALLBACK (linha_ativada), sidebar);
	gtk_box_pack_start (GTK_BOX (sidebar), priv->lista, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (sidebar), separador, FALSE, FALSE, 0);

	priv->stack = gtk_stack_new ();
	g_signal_connect (priv->stack, "notify::visible-child", G_CALLBACK (filho_mudou), sidebar);
	gtk_box_pack_start (GTK_BOX (sidebar), priv->stack, TRUE, TRUE, 0);

	gtk_widget_show (priv->lista);
	gtk_widget_show (separador);
	gtk_widget_show (priv->stack);
}

static void
documento_mudou (EvDocumentModel *model, GParamSpec *pspec, EvSidebar *sidebar)
{
	EvSidebarPrivate *priv = GET_PRIVATE (sidebar);
	EvDocument *document = ev_document_model_get_document (model);
	GtkWidget *primeira = NULL;
	GtkWidget *atual;
	g_autoptr(GList) paginas = gtk_container_get_children (GTK_CONTAINER (priv->stack));

	for (GList *l = paginas; l; l = l->next) {
		gboolean serve = ev_sidebar_page_support_document (EV_SIDEBAR_PAGE (l->data), document);

		gtk_widget_set_visible (GTK_WIDGET (l->data), serve);
		if (serve && !primeira)
			primeira = l->data;
	}

	if (!primeira) {
		gtk_widget_hide (GTK_WIDGET (sidebar));
		return;
	}
	atual = ev_sidebar_get_current_page (sidebar);
	if (!atual || !ev_sidebar_page_support_document (EV_SIDEBAR_PAGE (atual), document))
		ev_sidebar_set_page (sidebar, primeira);
	marcar_linha (sidebar);
}

GtkWidget *
ev_sidebar_new (void)
{
	return GTK_WIDGET (g_object_new (EV_TYPE_SIDEBAR, NULL));
}

void
ev_sidebar_add_page (EvSidebar *ev_sidebar, GtkWidget *widget, const gchar *name,
		     const gchar *title, const gchar *icon_name)
{
	EvSidebarPrivate *priv;
	GtkWidget *linha, *caixa, *icone, *rotulo;
	const char *nome = title;
	int ordem = G_N_ELEMENTS (secoes);

	g_return_if_fail (EV_IS_SIDEBAR (ev_sidebar));
	g_return_if_fail (GTK_IS_WIDGET (widget));
	priv = GET_PRIVATE (ev_sidebar);

	for (guint i = 0; i < G_N_ELEMENTS (secoes); i++) {
		if (g_str_equal (name, secoes[i].id)) {
			nome = secoes[i].nome;
			ordem = i;
		}
	}

	ev_sidebar_page_set_model (EV_SIDEBAR_PAGE (widget), priv->model);
	gtk_stack_add_named (GTK_STACK (priv->stack), widget, name);

	linha = gtk_list_box_row_new ();
	caixa = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 10);
	icone = gtk_image_new_from_icon_name (icon_name, GTK_ICON_SIZE_MENU);
	rotulo = gtk_label_new (nome);
	gtk_label_set_xalign (GTK_LABEL (rotulo), 0.0);
	gtk_box_pack_start (GTK_BOX (caixa), icone, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (caixa), rotulo, TRUE, TRUE, 0);
	gtk_container_add (GTK_CONTAINER (linha), caixa);
	g_object_set_data (G_OBJECT (linha), "nv-pagina", widget);
	/* antes de inserir: a lista ordena na hora da inserção */
	g_object_set_data (G_OBJECT (linha), "nv-ordem", GINT_TO_POINTER (ordem));
	gtk_widget_show_all (linha);
	/* a linha some junto com a seção que o documento não tem */
	gtk_widget_set_no_show_all (linha, TRUE);
	g_object_bind_property (widget, "visible", linha, "visible", G_BINDING_SYNC_CREATE);
	gtk_list_box_insert (GTK_LIST_BOX (priv->lista), linha, -1);
}

static int
por_ordem (GtkListBoxRow *a, GtkListBoxRow *b, gpointer dado)
{
	return GPOINTER_TO_INT (g_object_get_data (G_OBJECT (a), "nv-ordem")) -
	       GPOINTER_TO_INT (g_object_get_data (G_OBJECT (b), "nv-ordem"));
}

void
ev_sidebar_set_model (EvSidebar *ev_sidebar, EvDocumentModel *model)
{
	EvSidebarPrivate *priv;

	g_return_if_fail (EV_IS_SIDEBAR (ev_sidebar));
	g_return_if_fail (EV_IS_DOCUMENT_MODEL (model));
	priv = GET_PRIVATE (ev_sidebar);

	if (model == priv->model)
		return;
	priv->model = model;
	gtk_list_box_set_sort_func (GTK_LIST_BOX (priv->lista), por_ordem, NULL, NULL);
	g_signal_connect_object (model, "notify::document", G_CALLBACK (documento_mudou), ev_sidebar, 0);
}

void
ev_sidebar_set_page (EvSidebar *ev_sidebar, GtkWidget *main_widget)
{
	EvSidebarPrivate *priv;

	g_return_if_fail (EV_IS_SIDEBAR (ev_sidebar));
	g_return_if_fail (GTK_IS_WIDGET (main_widget));
	priv = GET_PRIVATE (ev_sidebar);

	gtk_stack_set_visible_child (GTK_STACK (priv->stack), main_widget);
	g_object_notify (G_OBJECT (ev_sidebar), "current-page");
}
