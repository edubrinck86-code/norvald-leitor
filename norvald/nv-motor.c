/* Norvald Leitor, 22/12/2026. GPL-2.0-or-later (ver COPYING). */
#include "config.h"

#include "nv-motor.h"
#include "nv-ligacoes.h"

#include "ev-application.h"
#include "ev-sidebar-page.h"

#define NV_TYPE_LIGACOES (nv_ligacoes_get_type ())
G_DECLARE_FINAL_TYPE (NvLigacoes, nv_ligacoes, NV, LIGACOES, GtkScrolledWindow)

struct _NvLigacoes {
	GtkScrolledWindow parent;
	GtkWidget *lista;
	guint      vez;  /* resposta de um documento que já saiu é descartada */
	gboolean   tem;
};

static void pagina_iface_init (EvSidebarPageInterface *iface);

G_DEFINE_TYPE_WITH_CODE (NvLigacoes, nv_ligacoes, GTK_TYPE_SCROLLED_WINDOW,
			 G_IMPLEMENT_INTERFACE (EV_TYPE_SIDEBAR_PAGE, pagina_iface_init))

typedef struct {
	char *caminho;
	guint vez;
} Pedido;

static void
pedido_liberar (gpointer dado)
{
	Pedido *p = dado;

	g_free (p->caminho);
	g_free (p);
}

static GtkWidget *
rotulo (const char *texto, const char *classe)
{
	GtkWidget *r = gtk_label_new (texto);

	gtk_label_set_xalign (GTK_LABEL (r), 0.0);
	gtk_label_set_line_wrap (GTK_LABEL (r), TRUE);
	gtk_label_set_line_wrap_mode (GTK_LABEL (r), PANGO_WRAP_WORD_CHAR);
	gtk_label_set_max_width_chars (GTK_LABEL (r), 18);
	gtk_style_context_add_class (gtk_widget_get_style_context (r), classe);
	return r;
}

static void
preencher (NvLigacoes *self, GPtrArray *itens)
{
	static const char *titulos[NV_GRUPOS] = { "Cita", "Citado em", "Mesmos dados" };
	int grupo = -1;

	for (guint i = 0; i < itens->len; i++) {
		NvLigacao *l = g_ptr_array_index (itens, i);
		GtkWidget *linha = gtk_list_box_row_new ();
		GtkWidget *caixa = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);

		if ((int) l->grupo != grupo) {
			GtkWidget *titulo = gtk_list_box_row_new ();

			grupo = l->grupo;
			gtk_list_box_row_set_activatable (GTK_LIST_BOX_ROW (titulo), FALSE);
			gtk_list_box_row_set_selectable (GTK_LIST_BOX_ROW (titulo), FALSE);
			gtk_container_add (GTK_CONTAINER (titulo), rotulo (titulos[grupo], "nv-grupo"));
			gtk_widget_show_all (titulo);
			gtk_container_add (GTK_CONTAINER (self->lista), titulo);
		}
		gtk_container_add (GTK_CONTAINER (caixa), rotulo (l->nome, "nv-nome"));
		if (*l->detalhe)
			gtk_container_add (GTK_CONTAINER (caixa), rotulo (l->detalhe, "nv-detalhe"));
		gtk_container_add (GTK_CONTAINER (linha), caixa);
		g_object_set_data_full (G_OBJECT (linha), "nv-link", g_strdup (l->link), g_free);
		gtk_list_box_row_set_activatable (GTK_LIST_BOX_ROW (linha), l->link != NULL);
		gtk_widget_show_all (linha);
		gtk_container_add (GTK_CONTAINER (self->lista), linha);
	}
}

static void
consultar (GTask *tarefa, gpointer origem, gpointer dado, GCancellable *cancelar)
{
	Pedido *p = dado;
	GPtrArray *itens = nv_ligacoes_consultar (p->caminho);

	g_task_return_pointer (tarefa, itens, (GDestroyNotify) g_ptr_array_unref);
}

static void
respondeu (GObject *origem, GAsyncResult *resultado, gpointer dado)
{
	NvLigacoes *self = NV_LIGACOES (origem);
	Pedido *p = g_task_get_task_data (G_TASK (resultado));
	g_autoptr(GPtrArray) itens = g_task_propagate_pointer (G_TASK (resultado), NULL);

	if (p->vez != self->vez || !itens || !itens->len || gtk_widget_in_destruction (GTK_WIDGET (self)))
		return;
	g_printerr ("ligacoes: %u\n", itens->len);
	preencher (self, itens);
	self->tem = TRUE;
	gtk_widget_show (GTK_WIDGET (self));
}

static void
documento_mudou (EvDocumentModel *model, GParamSpec *pspec, NvLigacoes *self)
{
	EvDocument *doc = ev_document_model_get_document (model);
	g_autofree char *caminho = doc ? g_filename_from_uri (ev_document_get_uri (doc), NULL, NULL) : NULL;
	g_autoptr(GList) linhas = gtk_container_get_children (GTK_CONTAINER (self->lista));
	g_autoptr(GTask) tarefa = NULL;
	Pedido *p;

	self->vez++;
	self->tem = FALSE;
	gtk_widget_hide (GTK_WIDGET (self));
	for (GList *l = linhas; l; l = l->next)
		gtk_widget_destroy (l->data);
	if (!caminho)
		return;

	p = g_new0 (Pedido, 1);
	p->caminho = g_steal_pointer (&caminho);
	p->vez = self->vez;
	tarefa = g_task_new (self, NULL, respondeu, NULL);
	g_task_set_task_data (tarefa, p, pedido_liberar);
	g_task_run_in_thread (tarefa, consultar);
}

static void
linha_ativada (GtkListBox *lista, GtkListBoxRow *linha, NvLigacoes *self)
{
	const char *link = g_object_get_data (G_OBJECT (linha), "nv-link");

	if (link)
		ev_application_open_link (EV_APP, link, gtk_widget_get_screen (GTK_WIDGET (self)),
					  gtk_get_current_event_time ());
}

static gboolean
serve_para (EvSidebarPage *pagina, EvDocument *document)
{
	return NV_LIGACOES (pagina)->tem;
}

static void
por_modelo (EvSidebarPage *pagina, EvDocumentModel *model)
{
	g_signal_connect_object (model, "notify::document", G_CALLBACK (documento_mudou), pagina, 0);
}

static const gchar *
nome_da_pagina (EvSidebarPage *pagina)
{
	return "Ligações";
}

static void
pagina_iface_init (EvSidebarPageInterface *iface)
{
	iface->support_document = serve_para;
	iface->set_model = por_modelo;
	iface->get_label = nome_da_pagina;
}

/* a interface da lateral exige "main-widget" (é quem recebe o foco) */
static void
ler_propriedade (GObject *objeto, guint id, GValue *valor, GParamSpec *spec)
{
	if (id == 1)
		g_value_set_object (valor, NV_LIGACOES (objeto)->lista);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID (objeto, id, spec);
}

static void
nv_ligacoes_class_init (NvLigacoesClass *klass)
{
	G_OBJECT_CLASS (klass)->get_property = ler_propriedade;
	g_object_class_override_property (G_OBJECT_CLASS (klass), 1, "main-widget");
}

static void
nv_ligacoes_init (NvLigacoes *self)
{
	self->lista = gtk_list_box_new ();
	gtk_list_box_set_selection_mode (GTK_LIST_BOX (self->lista), GTK_SELECTION_NONE);
	gtk_style_context_add_class (gtk_widget_get_style_context (self->lista), "nv-ligacoes");
	g_signal_connect (self->lista, "row-activated", G_CALLBACK (linha_ativada), self);
}

GtkWidget *
nv_motor_painel_novo (void)
{
	NvLigacoes *self = g_object_new (NV_TYPE_LIGACOES, "hscrollbar-policy", GTK_POLICY_NEVER, NULL);

	gtk_container_add (GTK_CONTAINER (self), self->lista);
	gtk_widget_show (self->lista);
	/* só aparece quando o motor disser que há ligação */
	gtk_widget_set_no_show_all (GTK_WIDGET (self), TRUE);
	return GTK_WIDGET (self);
}
