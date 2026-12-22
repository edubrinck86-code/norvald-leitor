/* this file is part of evince, a gnome document viewer
 *
 *  Copyright (C) 2004 Martin Kretzschmar
 *  Copyright © 2010, 2012 Christian Persch
 *
 *  Author:
 *    Martin Kretzschmar <martink@gnome.org>
 *
 * Evince is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * Evince is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */


/* Alterado para o Norvald Leitor em 21/12/2026: instância única (GApplication com HANDLES_COMMAND_LINE),
 * várias janelas num processo só; sem evinced, sem D-Bus org.gnome e sem teclas de mídia. */

#include <config.h>
#include <string.h>

#include <glib.h>
#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <handy.h>

#include "ev-application.h"
#include "ev-stock-icons.h"
#include "nv-argumentos.h"
#include "nv-trabalho.h"
#include "nv-ligacoes.h"

struct _EvApplication {
	GtkApplication base_instance;

	gchar *dot_dir;
};

struct _EvApplicationClass {
	GtkApplicationClass base_class;
};

G_DEFINE_TYPE (EvApplication, ev_application, GTK_TYPE_APPLICATION)

/**
 * ev_application_new:
 *
 * Returns: (transfer full): a newly created #EvApplication
 */
EvApplication *
ev_application_new (void)
{
	return g_object_new (EV_TYPE_APPLICATION,
			     "application-id", APPLICATION_ID,
			     "flags", G_APPLICATION_HANDLES_COMMAND_LINE,
			     NULL);
}

static GList *
ev_application_windows (EvApplication *application)
{
	return gtk_application_get_windows (GTK_APPLICATION (application));
}

static gboolean
same_file (GFile *a, GFile *b)
{
	g_autoptr(GFileInfo) x = g_file_query_info (a, G_FILE_ATTRIBUTE_ID_FILE, G_FILE_QUERY_INFO_NONE, NULL, NULL);
	g_autoptr(GFileInfo) y = g_file_query_info (b, G_FILE_ATTRIBUTE_ID_FILE, G_FILE_QUERY_INFO_NONE, NULL, NULL);
	const char *i = x ? g_file_info_get_attribute_string (x, G_FILE_ATTRIBUTE_ID_FILE) : NULL;
	const char *j = y ? g_file_info_get_attribute_string (y, G_FILE_ATTRIBUTE_ID_FILE) : NULL;

	return i && j && g_str_equal (i, j);
}

static EvWindow *
ev_application_window_for_uri (EvApplication *application,
			       const gchar   *uri)
{
	g_autoptr(GFile) wanted = g_file_new_for_uri (uri);

	for (GList *l = ev_application_windows (application); l; l = l->next) {
		const char *open_uri;
		g_autoptr(GFile) file = NULL;

		if (!EV_IS_WINDOW (l->data))
			continue;
		open_uri = ev_window_get_uri (EV_WINDOW (l->data));
		if (!open_uri)
			continue;
		file = g_file_new_for_uri (open_uri);
		if (g_file_equal (file, wanted) || same_file (file, wanted))
			return EV_WINDOW (l->data);
	}

	return NULL;
}

static EvWindow *
ev_application_get_empty_window (EvApplication *application,
				 GdkScreen     *screen)
{
	for (GList *l = ev_application_windows (application); l; l = l->next) {
		if (!EV_IS_WINDOW (l->data))
			continue;
		if (ev_window_is_empty (EV_WINDOW (l->data)) &&
		    gtk_window_get_screen (GTK_WINDOW (l->data)) == screen)
			return EV_WINDOW (l->data);
	}

	return NULL;
}

static void
ev_application_present (EvWindow *window,
			guint32   timestamp)
{
	gtk_window_present_with_time (GTK_WINDOW (window), timestamp);
}

/* Documento já aberto: a janela existente navega (sem recarregar). Senão abre na janela vazia ou numa nova. */
static void
ev_application_open (EvApplication  *application,
		     const char     *uri,
		     GdkScreen      *screen,
		     EvLinkDest     *dest,
		     EvWindowRunMode mode,
		     const gchar    *search_string,
		     int             cited_page,
		     const gchar    *cited_text,
		     gboolean        changed,
		     guint32         timestamp)
{
	EvWindow *window = ev_application_window_for_uri (application, uri);
	gboolean already_open = window != NULL;

	if (!screen)
		screen = gdk_screen_get_default ();

	if (!window) {
		window = ev_application_get_empty_window (application, screen);
		if (!window)
			window = EV_WINDOW (ev_window_new ());
		ev_stock_icons_set_screen (screen);
		gtk_window_set_screen (GTK_WINDOW (window), screen);
		/* carregar antes de mostrar, para restaurar o tamanho sem piscar */
		ev_window_open_uri (window, uri, dest, mode, search_string);
	} else {
		ev_window_go_to (window, dest, mode, search_string);
	}

	if (cited_page > 0 || changed)
		ev_window_cite (window, cited_page, cited_text, changed);

	if (!gtk_widget_get_realized (GTK_WIDGET (window)))
		gtk_widget_realize (GTK_WIDGET (window));
	g_printerr ("abrir: janela=%s\n", already_open ? "existente" : "carregada");
	ev_application_present (window, timestamp);
}

/**
 * ev_application_open_uri_at_dest:
 */
void
ev_application_open_uri_at_dest (EvApplication  *application,
				 const char     *uri,
				 GdkScreen      *screen,
				 EvLinkDest     *dest,
				 EvWindowRunMode mode,
				 const gchar    *search_string,
				 guint           timestamp)
{
	g_return_if_fail (uri != NULL);

	ev_application_open (application, uri, screen, dest, mode, search_string, 0, NULL, FALSE, timestamp);
}

void
ev_application_new_window (EvApplication *application,
			   GdkScreen     *screen,
			   guint32        timestamp)
{
	ev_application_open_recent_view (application, screen, timestamp);
}

/**
 * ev_application_open_recent_view:
 */
void
ev_application_open_recent_view (EvApplication *application,
				 GdkScreen     *screen,
				 guint32        timestamp)
{
	GtkWidget *window = ev_window_new ();

	ev_window_open_recent_view (EV_WINDOW (window));

	if (screen) {
		ev_stock_icons_set_screen (screen);
		gtk_window_set_screen (GTK_WINDOW (window), screen);
	}

	if (!gtk_widget_get_realized (window))
		gtk_widget_realize (window);
	ev_application_present (EV_WINDOW (window), timestamp);
}

void
ev_application_open_uri_list (EvApplication *application,
			      GSList        *uri_list,
			      GdkScreen     *screen,
			      guint          timestamp)
{
	for (GSList *l = uri_list; l != NULL; l = l->next)
		ev_application_open_uri_at_dest (application, (char *)l->data,
						 screen, NULL, 0, NULL,
						 timestamp);
}

/* Erro de link: aparece numa janela (a que já existe ou uma na tela inicial), não só no terminal. */
static void
ev_application_show_error (EvApplication *application,
			   const char    *message)
{
	GList *windows = ev_application_windows (application);

	if (!windows) {
		ev_application_open_recent_view (application, gdk_screen_get_default (), GDK_CURRENT_TIME);
		windows = ev_application_windows (application);
	}
	g_printerr ("link: %s\n", message);
	ev_window_report_error (EV_WINDOW (windows->data), "Não foi possível abrir o link", message);
	ev_application_present (EV_WINDOW (windows->data), GDK_CURRENT_TIME);
}

/* norvald:// -> arquivo: a pasta vem do motor e o caminho não pode sair dela. Se o arquivo não está mais lá, o
 * motor é perguntado onde ele está; "page" vem preenchido só nesse caso. */
static char *
ev_application_resolve_link (const NvUri *link,
			     int         *page,
			     gboolean    *changed,
			     GError     **error)
{
	g_autofree char *root = nv_trabalho_raiz (link->trabalho, error);
	g_autofree char *path = NULL;
	g_autoptr(GError) missing = NULL;

	*page = 0;
	if (!root)
		return NULL;
	path = nv_trabalho_arquivo (root, link->caminho, &missing);
	if (!path && g_error_matches (missing, G_IO_ERROR, G_IO_ERROR_NOT_FOUND))
		path = nv_motor_procurar (link->texto, root, page);
	if (!path) {
		g_propagate_error (error, g_steal_pointer (&missing));
		return NULL;
	}
	*changed = link->versao && !nv_trabalho_versao_confere (path, link->versao);
	return g_filename_to_uri (path, NULL, error);
}

/* clique no painel Ligações */
void
ev_application_open_link (EvApplication *application,
			  const char    *text,
			  GdkScreen     *screen,
			  guint32        timestamp)
{
	g_autoptr(GError) error = NULL;
	g_autoptr(NvUri) link = nv_uri_ler (text, &error);
	g_autofree char *uri = NULL;
	EvLinkDest *dest = NULL;
	gboolean changed = FALSE;
	int moved = 0, page;

	if (link)
		uri = ev_application_resolve_link (link, &moved, &changed, &error);
	if (!uri) {
		ev_application_show_error (application, error->message);
		return;
	}
	page = moved > 0 ? moved : link->pagina;
	if (page > 0)
		dest = ev_link_dest_new_page (page - 1);
	ev_application_open (application, uri, screen, dest, 0, page > 0 ? NULL : link->trecho,
			     page, link->trecho, changed, timestamp);
	g_clear_object (&dest);
}

static int
ev_application_command_line (GApplication            *gapplication,
			     GApplicationCommandLine *command_line)
{
	EvApplication *application = EV_APPLICATION (gapplication);
	g_auto(GStrv) argv = NULL;
	g_autoptr(GError) error = NULL;
	g_autoptr(NvPedido) request = NULL;
	EvWindowRunMode mode = EV_WINDOW_MODE_NORMAL;
	GdkScreen *screen = gdk_screen_get_default ();
	int argc = 0;

	argv = g_application_command_line_get_arguments (command_line, &argc);
	request = nv_argumentos_ler ((const char * const *) argv,
				     g_application_command_line_get_cwd (command_line),
				     &error);
	if (!request) {
		g_application_command_line_printerr (command_line, "%s\n", error->message);
		return 1;
	}

	if (request->tela_cheia)
		mode = EV_WINDOW_MODE_FULLSCREEN;
	else if (request->apresentacao)
		mode = EV_WINDOW_MODE_PRESENTATION;

	if (request->nova_janela) {
		ev_application_open_recent_view (application, screen, GDK_CURRENT_TIME);
		return 0;
	}

	if (request->alvos->len == 0) {
		GList *windows = ev_application_windows (application);

		if (windows)
			gtk_window_present (GTK_WINDOW (windows->data));
		else
			ev_application_open_recent_view (application, screen, GDK_CURRENT_TIME);
		return 0;
	}

	for (guint i = 0; i < request->alvos->len; i++) {
		NvAlvo *target = g_ptr_array_index (request->alvos, i);
		EvLinkDest *dest = NULL;
		int cited_page = 0;
		const char *search = NULL;
		g_autofree char *resolved = NULL;
		const char *uri = target->uri;
		gboolean changed = FALSE;

		if (target->link) {
			g_autoptr(GError) link_error = NULL;

			int moved = 0;

			resolved = ev_application_resolve_link (target->link, &moved, &changed, &link_error);
			if (!resolved) {
				ev_application_show_error (application, link_error->message);
				continue;
			}
			uri = resolved;
			if (moved > 0)
				target->pagina = moved;
		}

		if (target->rotulo)
			dest = ev_link_dest_new_page_label (target->rotulo);
		else if (target->destino)
			dest = ev_link_dest_new_named (target->destino);
		else if (target->pagina > 0)
			dest = ev_link_dest_new_page (target->pagina - 1);

		/* citação = página física (com ou sem trecho); trecho sem página = busca comum */
		if (target->pagina > 0)
			cited_page = target->pagina;
		else
			search = target->trecho;

		ev_application_open (application, uri, screen, dest, mode, search,
				     cited_page, target->trecho, changed, GDK_CURRENT_TIME);
		g_clear_object (&dest);
	}

	return 0;
}

static void
ev_application_startup (GApplication *gapplication)
{
        const gchar *action_accels[] = {
          "win.open",                   "<Ctrl>O", NULL,
          "win.open-copy",              "<Ctrl>N", NULL,
          "win.save-as",                "<Ctrl>S", NULL,
          "win.print",                  "<Ctrl>P", NULL,
          "win.show-properties",        "<alt>Return", NULL,
          "win.copy",                   "<Ctrl>C", "<Ctrl>Insert", NULL,
          "win.select-all",             "<Ctrl>A", NULL,
          "win.add-bookmark",           "<Ctrl>D", NULL,
          "win.delete-bookmark",        "<Ctrl><Shift>D", NULL,
          "win.close",                  "<Ctrl>W", NULL,
          "win.escape",                 "Escape", NULL,
          "win.find",                   "<Ctrl>F", "slash", "KP_Divide", NULL,
          "win.find-next",              "<Ctrl>G", "F3", NULL,
          "win.find-previous",          "<Ctrl><Shift>G", "<Shift>F3", NULL,
          "win.select-page",            "<Ctrl>L", NULL,
          "win.go-backwards",           "<Shift>Page_Up", NULL,
          "win.go-forward",             "<Shift>Page_Down", NULL,
          "win.go-next-page",           "n", "<Ctrl>Page_Down", NULL,
          "win.go-previous-page",       "p", "<Ctrl>Page_Up", NULL,
          "win.go-back-history",        "<alt>P", "Back", NULL,
          "win.go-forward-history",     "<alt>N", "Forward", NULL,
          "win.sizing-mode::fit-page",  "f", NULL,
          "win.sizing-mode::fit-width", "w", NULL,
          "win.sizing-mode::automatic", "a", NULL,
          "win.default-zoom",           "<Ctrl>0", "<Ctrl>KP_0", NULL,
          "win.toggle-menu",            "F10", NULL,
          "win.caret-navigation",       "F7", NULL,
          "win.zoom-in",                "plus", "<Ctrl>plus", "KP_Add", "<Ctrl>KP_Add", "equal", "<Ctrl>equal", NULL,
          "win.zoom-out",               "minus", "<Ctrl>minus", "KP_Subtract", "<Ctrl>KP_Subtract", NULL,
          "win.show-side-pane",         "F9", NULL,
          "win.fullscreen",             "F11", NULL,
          "win.presentation",           "F5", "<Shift>F5", NULL,
          "win.continuous",             "c", NULL,
          "win.dual-page",              "d", NULL,
          "win.dual-odd-left",          "o", NULL,
          "win.rotate-left",            "<Ctrl>Left", NULL,
          "win.rotate-right",           "<Ctrl>Right", NULL,
          "win.inverted-colors",        "<Ctrl>I", NULL,
          "win.reload",                 "<Ctrl>R", NULL,
          "win.add-annotation",         "s", NULL,
          "win.highlight-annotation",   "<Ctrl>H", NULL,
          "win.about",                  NULL, NULL,
          NULL
        };

        EvApplication *application = EV_APPLICATION (gapplication);
        const gchar **it;

	g_application_set_resource_base_path (gapplication, "/org/gnome/evince");

        G_APPLICATION_CLASS (ev_application_parent_class)->startup (gapplication);

        hdy_init ();

        for (it = action_accels; it[0]; it += g_strv_length ((gchar **)it) + 1)
                gtk_application_set_accels_for_action (GTK_APPLICATION (application), it[0], &it[1]);
}

static void
ev_application_shutdown (GApplication *gapplication)
{
	EvApplication *application = EV_APPLICATION (gapplication);

	g_clear_pointer (&application->dot_dir, g_free);

	G_APPLICATION_CLASS (ev_application_parent_class)->shutdown (gapplication);
}

static void
ev_application_class_init (EvApplicationClass *ev_application_class)
{
	GApplicationClass *g_application_class = G_APPLICATION_CLASS (ev_application_class);

	g_application_class->startup = ev_application_startup;
	g_application_class->command_line = ev_application_command_line;
	g_application_class->shutdown = ev_application_shutdown;
}

static void
ev_application_init (EvApplication *ev_application)
{
	ev_application->dot_dir = g_build_filename (g_get_user_config_dir (),
						    "norvald-leitor", NULL);
}

gboolean
ev_application_has_window (EvApplication *application)
{
	for (GList *l = ev_application_windows (application); l != NULL; l = l->next) {
		if (EV_IS_WINDOW (l->data))
			return TRUE;
	}

	return FALSE;
}

guint
ev_application_get_n_windows (EvApplication *application)
{
	guint retval = 0;

	for (GList *l = ev_application_windows (application); l != NULL; l = l->next) {
		if (EV_IS_WINDOW (l->data))
			retval++;
	}

	return retval;
}

const gchar *
ev_application_get_dot_dir (EvApplication *application,
			    gboolean       create)
{
	if (create)
		g_mkdir_with_parents (application->dot_dir, 0700);

	return application->dot_dir;
}
