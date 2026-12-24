/* Norvald Leitor, 24/12/2026. GPL-2.0-or-later (ver COPYING). O grifo só entra se o original continuar inteiro na frente. */
#include <glib/gstdio.h>

#include "nv-gravar.h"

static void
prova (const char *antigo, const char *novo, gsize n, gboolean espera)
{
	g_autofree char *d = g_dir_make_tmp ("nv-gravar-XXXXXX", NULL);
	g_autofree char *a = g_build_filename (d, "a", NULL), *b = g_build_filename (d, "b", NULL);
	g_autoptr(GError) erro = NULL;

	g_assert_true (g_file_set_contents (a, antigo, -1, NULL) && g_file_set_contents (b, novo, -1, NULL));
	g_assert_true (nv_gravar_so_acrescentou (a, b, n, &erro) == espera);
	g_assert_true ((erro == NULL) == espera);
	g_unlink (a); g_unlink (b); g_rmdir (d);
}

static void
acrescimo (void)
{
	prova ("%PDF abc", "%PDF abc+grifo", 8, TRUE);
	prova ("%PDF abc+grifo1", "%PDF abc+grifo1 e 2", 8, TRUE);  /* a segunda gravação parte do original */
	prova ("%PDF abc", "%PDF abX+grifo", 8, FALSE);
	prova ("%PDF abc", "%PDF abc", 8, FALSE);
	prova ("%PDF abc", "", 8, FALSE);
	prova ("%PDF", "%PDF abc+grifo", 8, FALSE);
}

int
main (int argc, char **argv)
{
	g_test_init (&argc, &argv, NULL);
	g_test_add_func ("/gravar/so-acrescenta", acrescimo);
	return g_test_run ();
}
