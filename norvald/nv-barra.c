/* Norvald Leitor, 21/12/2026. A barra única de 44 px. Implementa a API de shell/ev-toolbar.h do Evince
 * (Copyright (C) 2012-2014 Carlos Garcia Campos, 2014-2018 Germán Poo-Caamaño), no lugar de ev-toolbar.c,
 * para a janela não precisar mudar. GPL-2.0-or-later (ver COPYING). */

#include "config.h"

#include <glib/gi18n.h>

#include "ev-toolbar.h"
#include "ev-stock-icons.h"
#include "ev-zoom-action.h"
#include "ev-page-action-widget.h"

typedef struct {
	EvWindow *window;

	HdyHeaderBar *header_bar;

	GtkWidget *open_button;
	GtkWidget *sidebar_button;
	GtkWidget *page_selector;
	GtkWidget *annots_button;
	GtkWidget *zoom_box;
	GtkWidget *zoom_action;
	GtkWidget *find_button;
	GtkWidget *action_menu_button;

	EvToolbarMode toolbar_mode;
} EvToolbarPrivate;

enum { PROP_0, PROP_WINDOW };

G_DEFINE_TYPE_WITH_PRIVATE (EvToolbar, ev_toolbar, GTK_TYPE_BIN)

#define GET_PRIVATE(o) ev_toolbar_get_instance_private (o)

static GtkWidget *
botao (GtkWidget *w, const char *icone, const char *acao, const char *dica)
{
	gtk_button_set_image (GTK_BUTTON (w), gtk_image_new_from_icon_name (icone, GTK_ICON_SIZE_MENU));
	gtk_actionable_set_action_name (GTK_ACTIONABLE (w), acao);
	gtk_widget_set_tooltip_text (w, dica);
	atk_object_set_name (gtk_widget_get_accessible (w), dica);
	gtk_widget_set_valign (w, GTK_ALIGN_CENTER);
	gtk_style_context_add_class (gtk_widget_get_style_context (w), "flat");
	gtk_widget_show (w);
	return w;
}

/* documento sem camada de texto: a busca fica apagada e o ícone diz por quê */
static void
busca_sensivel_mudou (GtkWidget *w)
{
	gboolean sim = gtk_widget_is_sensitive (w);
	const char *dica = sim ? "Buscar (Ctrl+F)" : "Busca indisponível neste documento";

	gtk_button_set_image (GTK_BUTTON (w),
			      gtk_image_new_from_icon_name (sim ? "edit-find-symbolic" : EV_STOCK_FIND_UNSUPPORTED,
							    GTK_ICON_SIZE_MENU));
	gtk_widget_set_tooltip_text (w, dica);
}

static void
ev_toolbar_set_property (GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
	EvToolbarPrivate *priv = GET_PRIVATE (EV_TOOLBAR (object));

	if (prop_id == PROP_WINDOW)
		priv->window = g_value_get_object (value);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
}

static void
ev_toolbar_constructed (GObject *object)
{
	EvToolbarPrivate *priv = GET_PRIVATE (EV_TOOLBAR (object));
	EvDocumentModel *model;
	g_autoptr(GtkBuilder) builder = NULL;
	GtkWidget *menos, *mais;

	G_OBJECT_CLASS (ev_toolbar_parent_class)->constructed (object);

	model = ev_window_get_document_model (priv->window);
	ev_page_action_widget_set_model (EV_PAGE_ACTION_WIDGET (priv->page_selector), model);
	ev_zoom_action_set_model (EV_ZOOM_ACTION (priv->zoom_action), model);
	g_signal_connect_object (priv->zoom_action, "activated",
				 G_CALLBACK (ev_window_focus_view), priv->window, G_CONNECT_SWAPPED);

	builder = gtk_builder_new_from_resource ("/org/gnome/evince/ui/nv-menu.ui");
	gtk_menu_button_set_menu_model (GTK_MENU_BUTTON (priv->action_menu_button),
					G_MENU_MODEL (gtk_builder_get_object (builder, "action-menu")));

	menos = botao (gtk_button_new (), "zoom-out-symbolic", "win.zoom-out", "Diminuir (Ctrl+-)");
	mais = botao (gtk_button_new (), "zoom-in-symbolic", "win.zoom-in", "Aumentar (Ctrl++)");
	gtk_box_pack_start (GTK_BOX (priv->zoom_box), menos, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (priv->zoom_box), priv->zoom_action, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (priv->zoom_box), mais, FALSE, FALSE, 0);
}

static void
ev_toolbar_init (EvToolbar *ev_toolbar)
{
	EvToolbarPrivate *priv = GET_PRIVATE (ev_toolbar);
	GtkWidget *barra;

	priv->toolbar_mode = EV_TOOLBAR_MODE_NORMAL;

	barra = hdy_header_bar_new ();
	priv->header_bar = HDY_HEADER_BAR (barra);
	/* fechar, minimizar e maximizar à esquerda, como no resto do Norvald */
	hdy_header_bar_set_decoration_layout (priv->header_bar, "close,minimize,maximize:");
	gtk_style_context_add_class (gtk_widget_get_style_context (barra), "nv-barra");
	gtk_container_add (GTK_CONTAINER (ev_toolbar), barra);
	gtk_widget_show (barra);

	/* esquerda */
	priv->sidebar_button = botao (gtk_toggle_button_new (), "view-sidebar-symbolic",
				      "win.show-side-pane", "Painel lateral (F9)");
	hdy_header_bar_pack_start (priv->header_bar, priv->sidebar_button);

	priv->open_button = gtk_button_new_with_label ("Abrir…");
	gtk_actionable_set_action_name (GTK_ACTIONABLE (priv->open_button), "win.open");
	gtk_widget_set_tooltip_text (priv->open_button, "Abrir um documento (Ctrl+O)");
	gtk_widget_set_valign (priv->open_button, GTK_ALIGN_CENTER);
	hdy_header_bar_pack_start (priv->header_bar, priv->open_button);

	/* direita (pack_end preenche de fora para dentro) */
	priv->action_menu_button = gtk_menu_button_new ();
	gtk_button_set_image (GTK_BUTTON (priv->action_menu_button),
			      gtk_image_new_from_icon_name ("open-menu-symbolic", GTK_ICON_SIZE_MENU));
	gtk_widget_set_tooltip_text (priv->action_menu_button, "Menu (F10)");
	atk_object_set_name (gtk_widget_get_accessible (priv->action_menu_button), "Menu");
	gtk_widget_set_valign (priv->action_menu_button, GTK_ALIGN_CENTER);
	gtk_style_context_add_class (gtk_widget_get_style_context (priv->action_menu_button), "flat");
	hdy_header_bar_pack_end (priv->header_bar, priv->action_menu_button);
	gtk_widget_show (priv->action_menu_button);

	priv->annots_button = botao (gtk_toggle_button_new (), "document-edit-symbolic",
				     "win.toggle-edit-annots", "Anotar o documento");
	hdy_header_bar_pack_end (priv->header_bar, priv->annots_button);

	priv->find_button = botao (gtk_toggle_button_new (), "edit-find-symbolic",
				   "win.toggle-find", "Buscar (Ctrl+F)");
	g_signal_connect (priv->find_button, "notify::sensitive", G_CALLBACK (busca_sensivel_mudou), NULL);
	hdy_header_bar_pack_end (priv->header_bar, priv->find_button);

	priv->zoom_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_style_context_add_class (gtk_widget_get_style_context (priv->zoom_box), "nv-zoom");
	gtk_widget_set_valign (priv->zoom_box, GTK_ALIGN_CENTER);
	priv->zoom_action = g_object_new (EV_TYPE_ZOOM_ACTION, NULL);
	gtk_widget_set_valign (priv->zoom_action, GTK_ALIGN_CENTER);
	gtk_widget_show (priv->zoom_action);
	hdy_header_bar_pack_end (priv->header_bar, priv->zoom_box);
	gtk_widget_show (priv->zoom_box);

	priv->page_selector = g_object_new (EV_TYPE_PAGE_ACTION_WIDGET, NULL);
	gtk_widget_set_tooltip_text (priv->page_selector, "Ir para a página (Ctrl+L)");
	gtk_style_context_add_class (gtk_widget_get_style_context (priv->page_selector), "nv-pagina");
	gtk_widget_set_valign (priv->page_selector, GTK_ALIGN_CENTER);
	hdy_header_bar_pack_end (priv->header_bar, priv->page_selector);
	gtk_widget_show (priv->page_selector);
}

static void
ev_toolbar_class_init (EvToolbarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->set_property = ev_toolbar_set_property;
	object_class->constructed = ev_toolbar_constructed;

	g_object_class_install_property (object_class, PROP_WINDOW,
					 g_param_spec_object ("window", "Window", "The window", EV_TYPE_WINDOW,
							      G_PARAM_WRITABLE | G_PARAM_CONSTRUCT_ONLY |
							      G_PARAM_STATIC_STRINGS));
}

GtkWidget *
ev_toolbar_new (EvWindow *window)
{
	g_return_val_if_fail (EV_IS_WINDOW (window), NULL);

	return GTK_WIDGET (g_object_new (EV_TYPE_TOOLBAR, "window", window, NULL));
}

void
ev_toolbar_action_menu_toggle (EvToolbar *ev_toolbar)
{
	EvToolbarPrivate *priv = GET_PRIVATE (ev_toolbar);
	GtkToggleButton *b = GTK_TOGGLE_BUTTON (priv->action_menu_button);

	gtk_toggle_button_set_active (b, !gtk_toggle_button_get_active (b));
}

GtkWidget *
ev_toolbar_get_page_selector (EvToolbar *ev_toolbar)
{
	EvToolbarPrivate *priv = GET_PRIVATE (ev_toolbar);

	return priv->page_selector;
}

HdyHeaderBar *
ev_toolbar_get_header_bar (EvToolbar *ev_toolbar)
{
	EvToolbarPrivate *priv = GET_PRIVATE (ev_toolbar);

	return priv->header_bar;
}

void
ev_toolbar_set_mode (EvToolbar *ev_toolbar, EvToolbarMode mode)
{
	EvToolbarPrivate *priv = GET_PRIVATE (ev_toolbar);
	gboolean documento = mode != EV_TOOLBAR_MODE_RECENT_VIEW;

	priv->toolbar_mode = mode;
	gtk_widget_set_visible (priv->sidebar_button, documento);
	gtk_widget_set_visible (priv->action_menu_button, documento);
	gtk_widget_set_visible (priv->zoom_box, documento);
	gtk_widget_set_visible (priv->page_selector, documento);
	gtk_widget_set_visible (priv->find_button, documento);
	gtk_widget_set_visible (priv->annots_button, documento);
	gtk_widget_set_visible (priv->open_button, !documento);
}

EvToolbarMode
ev_toolbar_get_mode (EvToolbar *ev_toolbar)
{
	EvToolbarPrivate *priv = GET_PRIVATE (ev_toolbar);

	return priv->toolbar_mode;
}
