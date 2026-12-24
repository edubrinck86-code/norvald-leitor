/* Norvald Leitor, 24/12/2026. GPL-2.0-or-later (ver COPYING). */
#include "nv-lugares.h"
#include "nv-traco.h"

#define CORPO "{\"ok\":true,\"resultado\":{\"por_voce\":[],\"pelo_dado\":[" \
	"{\"dado\":\"empenho 1389\",\"itens\":[" \
	"{\"app\":\"grifos\",\"id\":\"3\",\"titulo\":\"Pago o empenho 1389…\"},{\"app\":\"grifos\",\"id\":\"4\",\"titulo\":\"Outro trecho\"}]," \
	"\"documentos\":[{\"nome\":\"a.pdf\",\"caminho\":\"/t/a.pdf\",\"paginas\":[2,5,9]},{\"nome\":\"b.pdf\",\"caminho\":\"/t/b.pdf\",\"paginas\":[1]}," \
	"{\"nome\":\"c.md\",\"caminho\":\"/t/c.md\",\"paginas\":[0]}]}," \
	"{\"dado\":\"NF 7\",\"itens\":[],\"documentos\":[{\"nome\":\"a.pdf\",\"caminho\":\"/t/a.pdf\",\"paginas\":[2]}]}]," \
	"\"curtos\":[],\"nao_procurados\":[{\"trabalho\":\"Obra\"}]}}"

static void
o_que_esta_aberto_nao_conta (void)
{
	g_autoptr(NvLugares) l = nv_lugares_ler (CORPO, "Pago o\nempenho 1389 da NF 7", "/t/a.pdf", 2);
	NvLugar *x;

	g_assert_nonnull (l);
	g_assert_cmpuint (l->lugares->len, ==, 4);
	x = g_ptr_array_index (l->lugares, 0);
	g_assert_cmpstr (x->grifo, ==, "4");
	x = g_ptr_array_index (l->lugares, 1);
	g_assert_cmpstr (x->nome, ==, "Neste mesmo arquivo");
	g_assert_cmpint (x->pagina, ==, 5);
	g_assert_cmpstr (x->detalhe, ==, "Página 5 e mais 1");
	x = g_ptr_array_index (l->lugares, 3);
	g_assert_cmpstr (x->detalhe, ==, "Documento");
	g_assert_cmpuint (l->sozinhos->len, ==, 1);
	g_assert_cmpstr (g_ptr_array_index (l->sozinhos, 0), ==, "NF 7");
	g_assert_cmpstr (g_ptr_array_index (l->fora, 0), ==, "Obra");
}

static void
resposta_estranha_nao_derruba (void)
{
	const char *ruins[] = { NULL, "", "nada", "[]", "{\"ok\":false,\"erro\":\"x\"}", "{\"ok\":true}", "{\"ok\":true,\"resultado\":3}" };
	g_autoptr(NvLugares) vazio = nv_lugares_ler ("{\"ok\":true,\"resultado\":{\"pelo_dado\":[1,{\"dado\":\"d\",\"itens\":[2],\"documentos\":4}]}}", "x", NULL, 0);

	for (guint i = 0; i < G_N_ELEMENTS (ruins); i++)
		g_assert_null (nv_lugares_ler (ruins[i], "x", NULL, 0));
	g_assert_cmpuint (vazio->lugares->len, ==, 0);
}

static void
tracos_desenham_ate_o_fim (void)
{
	const char *todos[] = { NV_TRACO_ANOTAR, NV_TRACO_COPIAR, NV_TRACO_CITAR, NV_TRACO_TIRAR, NV_TRACO_FIOS };
	cairo_surface_t *s = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 24, 24);
	cairo_t *cr = cairo_create (s);

	for (guint i = 0; i < G_N_ELEMENTS (todos); i++) {
		int tinta = 0;

		cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
		cairo_paint (cr);
		cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
		nv_traco_desenhar (cr, todos[i], 24);
		cairo_surface_flush (s);
		for (int k = 3; k < cairo_image_surface_get_stride (s) * 24; k += 4)
			tinta += cairo_image_surface_get_data (s)[k] > 60;
		g_assert_cmpint (tinta, >, 30);
		g_assert_cmpint (cairo_status (cr), ==, CAIRO_STATUS_SUCCESS);
	}
	cairo_destroy (cr);
	cairo_surface_destroy (s);
}

int
main (int argc, char **argv)
{
	g_test_init (&argc, &argv, NULL);
	g_test_add_func ("/lugares/aberto", o_que_esta_aberto_nao_conta);
	g_test_add_func ("/lugares/estranha", resposta_estranha_nao_derruba);
	g_test_add_func ("/tracos/desenham", tracos_desenham_ate_o_fim);
	return g_test_run ();
}
