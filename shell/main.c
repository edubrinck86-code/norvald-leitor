/*
 *  Copyright (C) 2004 Marco Pesenti Gritti
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

/* Alterado para o Norvald Leitor em 21/12/2026: os argumentos são lidos em norvald/nv-argumentos.c e a
 * abertura acontece na instância única (ev-application.c). */

#include "config.h"

#include <glib/gstdio.h>
#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include "ev-application.h"
#include "ev-init.h"
#include "ev-job-scheduler.h"
#include "ev-stock-icons.h"
#include "nv-argumentos.h"

/* a impressão do GTK chama o pré-visualizador; continua sendo o do pacote evince */
static int
launch_previewer (const NvPedido *request)
{
	g_autoptr(GPtrArray) argv = g_ptr_array_new ();
	g_autofree char *path = NULL;
	g_autoptr(GError) error = NULL;

	g_ptr_array_add (argv, "evince-previewer");
	if (request->config_impressao) {
		g_ptr_array_add (argv, "--print-settings");
		g_ptr_array_add (argv, request->config_impressao);
	}
	if (request->apagar_temp)
		g_ptr_array_add (argv, "--unlink-tempfile");
	if (request->alvos->len && ((NvAlvo *) g_ptr_array_index (request->alvos, 0))->uri) {
		NvAlvo *target = g_ptr_array_index (request->alvos, 0);
		g_autoptr(GFile) file = g_file_new_for_uri (target->uri);

		path = g_file_get_path (file);
		g_ptr_array_add (argv, path ? path : target->uri);
	}
	g_ptr_array_add (argv, NULL);

	if (!g_spawn_async (NULL, (char **) argv->pdata, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, &error)) {
		g_printerr ("Não abri a pré-visualização: %s\n", error->message);
		return 1;
	}
	return 0;
}

int
main (int argc, char *argv[])
{
	g_autoptr(GError) error = NULL;
	g_autoptr(NvPedido) request = NULL;
	g_autofree char *cwd = g_get_current_dir ();
	EvApplication *application;
	int status;

#ifdef ENABLE_NLS
	/* domínio do Evince: os textos que não mudaram continuam traduzidos pelo pacote evince-common */
	bindtextdomain (GETTEXT_PACKAGE, ev_get_locale_dir ());
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
	textdomain (GETTEXT_PACKAGE);
#endif

	/* --help, --version e erros saem aqui, antes de falar com a instância que já roda */
	request = nv_argumentos_ler ((const char * const *) argv, cwd, &error);
	if (!request) {
		g_printerr ("%s\n", error->message);
		return 1;
	}
	if (request->versao) {
		g_print ("Leitor %s\n", VERSION);
		return 0;
	}
	if (request->previa)
		return launch_previewer (request);

	/* o app_id do Wayland vem daqui e precisa casar com norvald-leitor.desktop */
	g_set_prgname ("norvald-leitor");
	g_set_application_name ("Leitor");

	/* os ícones da janela precisam da tela: sem isto o GTK reclama em cada chamada */
	if (!gtk_init_check (&argc, &argv)) {
		g_printerr ("Leitor: não há tela gráfica\n");
		return 1;
	}
	if (!ev_init ())
		return 1;

	ev_stock_icons_init ();
	gtk_window_set_default_icon_name (PACKAGE_ICON_NAME);

	application = ev_application_new ();
	status = g_application_run (G_APPLICATION (application), argc, argv);

	ev_job_scheduler_wait ();
	ev_shutdown ();
	ev_stock_icons_shutdown ();

	g_object_unref (application);
	return status;
}
