/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later. */
#include <glib.h>

#include "nv-trecho.h"

static void
inteiro_primeiro (void)
{
	g_auto(GStrv) c = nv_trecho_candidatos ("  a chuva\n\tcaía   devagar ");

	g_assert_cmpstr (c[0], ==, "a chuva caía devagar");
}

static void
pedacos_do_maior_para_o_menor (void)
{
	GString *s = g_string_new (NULL);
	g_auto(GStrv) c = NULL;
	long anterior = G_MAXLONG;

	for (int i = 0; i < 40; i++)
		g_string_append_printf (s, "p%02d ", i);
	c = nv_trecho_candidatos (s->str);

	g_assert_cmpuint (g_strv_length (c), >, 5);
	g_assert_cmpuint (g_strv_length (c), <=, 80);
	g_assert_true (g_str_has_prefix (c[1], "p00 p01"));
	for (int i = 0; c[i]; i++) {
		long n = g_utf8_strlen (c[i], -1);

		g_assert_cmpint (n, <=, anterior);
		anterior = n;
	}
	g_string_free (s, TRUE);
}

static void
vazio (void)
{
	g_auto(GStrv) a = nv_trecho_candidatos ("   ");
	g_auto(GStrv) b = nv_trecho_candidatos (NULL);

	g_assert_null (a[0]);
	g_assert_null (b[0]);
}

int
main (int argc, char **argv)
{
	g_test_init (&argc, &argv, NULL);
	g_test_add_func ("/trecho/inteiro-primeiro", inteiro_primeiro);
	g_test_add_func ("/trecho/pedacos", pedacos_do_maior_para_o_menor);
	g_test_add_func ("/trecho/vazio", vazio);
	return g_test_run ();
}
