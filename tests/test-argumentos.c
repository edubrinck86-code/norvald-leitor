/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later. */
#include <glib.h>

#include "nv-argumentos.h"

#define LER(...) nv_argumentos_ler ((const char * const []) { "norvald-leitor", __VA_ARGS__, NULL }, "/tmp", NULL)
#define ALVO(p, i) ((NvAlvo *) g_ptr_array_index ((p)->alvos, i))

static void
citacao (void)
{
	g_autoptr(NvPedido) p = LER ("-i", "12", "-l", "um trecho com espaços", "arquivo.pdf");

	g_assert_nonnull (p);
	g_assert_cmpuint (p->alvos->len, ==, 1);
	g_assert_cmpstr (ALVO (p, 0)->uri, ==, "file:///tmp/arquivo.pdf");
	g_assert_cmpint (ALVO (p, 0)->pagina, ==, 12);
	g_assert_cmpstr (ALVO (p, 0)->trecho, ==, "um trecho com espaços");
}

static void
esquema_norvald (void)
{
	g_autoptr(NvPedido) p = LER ("-i", "2", "norvald://obra/a/b.pdf#7:3?t=xyz");

	g_assert_nonnull (p);
	g_assert_null (ALVO (p, 0)->uri);
	g_assert_cmpstr (ALVO (p, 0)->link->trabalho, ==, "obra");
	g_assert_cmpint (ALVO (p, 0)->pagina, ==, 7);
	g_assert_cmpstr (ALVO (p, 0)->trecho, ==, "xyz");
}

static void
fragmento_e_rotulo (void)
{
	g_autoptr(NvPedido) a = LER ("a.pdf#page=iv");
	g_autoptr(NvPedido) b = LER ("a.pdf#nameddest=cap2");
	g_autoptr(NvPedido) c = LER ("-p", "xii", "a.pdf", "b.pdf");

	g_assert_cmpstr (ALVO (a, 0)->uri, ==, "file:///tmp/a.pdf");
	g_assert_cmpstr (ALVO (a, 0)->rotulo, ==, "iv");
	g_assert_cmpstr (ALVO (b, 0)->destino, ==, "cap2");
	g_assert_cmpuint (c->alvos->len, ==, 2);
	g_assert_cmpstr (ALVO (c, 1)->rotulo, ==, "xii");
}

static void
opcoes_e_erros (void)
{
	g_autoptr(NvPedido) p = LER ("-f", "-s", "-o");
	g_autoptr(GError) erro = NULL;
	const char *ruim[] = { "norvald-leitor", "norvald://obra/sem-ancora.pdf", NULL };

	g_assert_true (p->tela_cheia && p->apresentacao && p->nova_janela);
	g_assert_cmpuint (p->alvos->len, ==, 0);
	g_assert_null (nv_argumentos_ler (ruim, "/tmp", &erro));
	g_assert_nonnull (erro);
}

int
main (int argc, char **argv)
{
	g_test_init (&argc, &argv, NULL);
	g_test_add_func ("/argumentos/citacao", citacao);
	g_test_add_func ("/argumentos/esquema-norvald", esquema_norvald);
	g_test_add_func ("/argumentos/fragmento-e-rotulo", fragmento_e_rotulo);
	g_test_add_func ("/argumentos/opcoes-e-erros", opcoes_e_erros);
	return g_test_run ();
}
