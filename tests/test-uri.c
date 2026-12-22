/* Norvald Leitor, 21/12/2026. Formato do contrato v1 do motor. GPL-2.0-or-later. */
#include <glib.h>

#include "nv-uri.h"

static void
completo (void)
{
	g_autoptr(NvUri) u = nv_uri_ler ("norvald://Obra%20do%20sul/pasta/um%20%23%3F%20doc.pdf#12:8"
					 "?v=0123456789ABCDEF&t=a%20%C3%A7%C3%A3o%20%26%20b&futuro=1", NULL);

	g_assert_nonnull (u);
	g_assert_cmpstr (u->trabalho, ==, "Obra do sul");
	g_assert_cmpstr (u->caminho, ==, "pasta/um #? doc.pdf");
	g_assert_cmpint (u->pagina, ==, 12);
	g_assert_cmpint (u->ordem, ==, 8);
	g_assert_cmpstr (u->versao, ==, "0123456789abcdef");
	g_assert_cmpstr (u->trecho, ==, "a ção & b");
}

static void
sem_versao_nem_trecho_e_sem_pagina (void)
{
	g_autoptr(NvUri) u = nv_uri_ler ("norvald://obra/nota.pdf#0:4", NULL);

	g_assert_nonnull (u);
	g_assert_cmpint (u->pagina, ==, 0);
	g_assert_null (u->versao);
	g_assert_null (u->trecho);
}

static void
recusados (void)
{
	static const char *ruins[] = {
		"file:///tmp/a.pdf",
		"norvald://obra/a.pdf",
		"norvald://obra/a.pdf?v=1#2:3",
		"norvald://obra#1:2",
		"norvald:///a.pdf#1:2",
		"norvald://obra/#1:2",
		"norvald://obra/a.pdf#1",
		"norvald://obra/a.pdf#x:2",
		"norvald://obra/a.pdf#-1:2",
		"norvald://obra/a.pdf#99999999:2",
		"norvald://obra/a%00.pdf#1:2",
		"norvald://obra/a%2.pdf#1:2",
		"norvald://obra/a%FF.pdf#1:2",
		"norvald://obra/a.pdf#1:2?t=%zz",
	};

	for (guint i = 0; i < G_N_ELEMENTS (ruins); i++) {
		g_autoptr(GError) erro = NULL;
		g_autoptr(NvUri) u = nv_uri_ler (ruins[i], &erro);

		g_test_message ("%s", ruins[i]);
		g_assert_null (u);
		g_assert_nonnull (erro);
	}
}

int
main (int argc, char **argv)
{
	g_test_init (&argc, &argv, NULL);
	g_test_add_func ("/uri/completo", completo);
	g_test_add_func ("/uri/sem-versao-nem-trecho", sem_versao_nem_trecho_e_sem_pagina);
	g_test_add_func ("/uri/recusados", recusados);
	return g_test_run ();
}
