/* Norvald Leitor, 22/12/2026. Motor de mentira numa porta local. GPL-2.0-or-later. */
#include <string.h>
#include <glib/gstdio.h>

#include "nv-ligacoes.h"
#include "nv-trabalho.h"

static const char *ligacoes =
	"{\"trabalho\":\"obra\",\"documento\":{\"nome\":\"a.pdf\"},"
	"\"cita\":[{\"nome\":\"b.pdf\",\"link\":\"norvald://obra/b.pdf#1:1\",\"link_evidencia\":\"norvald://obra/a.pdf#2:3\",\"paginas\":[4,5]}],"
	"\"citado_por\":[{\"nome\":\"c.pdf\",\"link\":\"http://fora/\",\"link_evidencia\":null},{\"sem\":\"nome\"},7],"
	"\"ligados\":[{\"nome\":\"d.pdf\",\"item\":\"nota\",\"valor\":\"123\",\"link\":null,\"link_la\":\"norvald://obra/d.pdf#1:2\"},"
	"{\"nome\":\"d.pdf\",\"item\":\"pedido\",\"valor\":\"9/2020\"}]}";

static void
tres_grupos (void)
{
	g_autoptr(GPtrArray) r = nv_ligacoes_ler (ligacoes);
	NvLigacao *a, *b, *c;

	g_assert_nonnull (r);
	g_assert_cmpuint (r->len, ==, 3);
	a = g_ptr_array_index (r, 0);
	b = g_ptr_array_index (r, 1);
	c = g_ptr_array_index (r, 2);
	g_assert_cmpint (a->grupo, ==, NV_CITA);
	g_assert_cmpstr (a->link, ==, "norvald://obra/a.pdf#2:3");
	g_assert_cmpstr (a->detalhe, ==, "p. 4, 5");
	g_assert_cmpint (b->grupo, ==, NV_CITADO_EM);
	g_assert_null (b->link);  /* só norvald:// é clicável */
	g_assert_cmpint (c->grupo, ==, NV_MESMOS_DADOS);
	g_assert_cmpstr (c->detalhe, ==, "nota 123 · pedido 9/2020");
	g_assert_cmpstr (c->link, ==, "norvald://obra/d.pdf#1:2");
}

static void
sem_trabalho_ou_lixo (void)
{
	g_assert_null (nv_ligacoes_ler ("{\"trabalho\":null}"));
	g_assert_null (nv_ligacoes_ler ("{\"erro\":\"caminho desconhecido\"}"));
	g_assert_null (nv_ligacoes_ler ("isto não é JSON"));
	g_assert_null (nv_ligacoes_ler (NULL));
}

static char *resposta_abrir;

static gboolean
atender (GThreadedSocketService *s, GSocketConnection *con, GObject *origem, gpointer dado)
{
	char pedido[2048] = { 0 };
	g_autofree char *r = NULL;
	gboolean certo;

	g_input_stream_read (g_io_stream_get_input_stream (G_IO_STREAM (con)), pedido, sizeof pedido - 1, NULL, NULL);
	/* como o motor: Host sem a porta é recusado */
	certo = strstr (pedido, "\r\nHost: 127.0.0.1:") != NULL;
	r = g_strdup_printf ("HTTP/1.1 %s\r\nConnection: close\r\n\r\n%s", certo ? "200 OK" : "403 Forbidden",
			     strstr (pedido, "GET /abrir?link=norvald%3A") ? resposta_abrir : ligacoes);
	g_output_stream_write_all (g_io_stream_get_output_stream (G_IO_STREAM (con)), r, strlen (r), NULL, NULL, NULL);
	g_io_stream_close (G_IO_STREAM (con), NULL, NULL);
	return TRUE;
}

static gpointer
laco (gpointer dado)
{
	g_main_loop_run (dado);
	return NULL;
}

static void
pelo_motor (void)
{
	g_autoptr(GMainContext) contexto = g_main_context_new ();
	g_autoptr(GMainLoop) loop = g_main_loop_new (contexto, FALSE);
	g_autoptr(GSocketService) servico = NULL;
	g_autofree char *raiz = g_dir_make_tmp ("nv-XXXXXX", NULL);
	g_autofree char *novo = g_build_filename (raiz, "novo.pdf", NULL);
	g_autofree char *endereco = NULL, *achado = NULL, *fora = NULL, *nada = NULL;
	g_autoptr(GPtrArray) r = NULL;
	int pagina = 0;
	GThread *fio;
	guint16 porta;

	g_assert_true (g_file_set_contents (novo, "abc", -1, NULL));
	g_main_context_push_thread_default (contexto);
	servico = g_threaded_socket_service_new (2);
	porta = g_socket_listener_add_any_inet_port (G_SOCKET_LISTENER (servico), NULL, NULL);
	g_signal_connect (servico, "run", G_CALLBACK (atender), NULL);
	g_socket_service_start (servico);
	g_main_context_pop_thread_default (contexto);
	fio = g_thread_new ("motor", laco, loop);
	endereco = g_strdup_printf ("127.0.0.1:%u", porta);
	g_setenv ("NORVALD_PORTA", endereco, TRUE);

	r = nv_ligacoes_consultar (novo);
	g_assert_nonnull (r);
	g_assert_cmpuint (r->len, ==, 3);

	resposta_abrir = g_strdup_printf ("{\"situacao\":\"aberto\",\"arquivo\":\"%s\",\"pagina\":3}", novo);
	achado = nv_motor_procurar ("norvald://obra/velho.pdf#1:1", raiz, &pagina);
	g_assert_nonnull (achado);
	g_assert_true (g_str_has_suffix (achado, "/novo.pdf"));
	g_assert_cmpint (pagina, ==, 3);

	g_free (resposta_abrir);
	resposta_abrir = g_strdup ("{\"arquivo\":\"/etc/passwd\",\"pagina\":1}");
	fora = nv_motor_procurar ("norvald://obra/velho.pdf#1:1", raiz, &pagina);
	g_assert_null (fora);
	g_free (resposta_abrir);
	resposta_abrir = g_strdup ("{\"situacao\":\"documento_saiu\"}");
	nada = nv_motor_procurar ("norvald://obra/velho.pdf#1:1", raiz, &pagina);
	g_assert_null (nada);

	g_socket_service_stop (servico);
	g_main_loop_quit (loop);
	g_thread_join (fio);
}

int
main (int argc, char **argv)
{
	g_test_init (&argc, &argv, NULL);
	g_test_add_func ("/ligacoes/tres-grupos", tres_grupos);
	g_test_add_func ("/ligacoes/sem-trabalho", sem_trabalho_ou_lixo);
	g_test_add_func ("/ligacoes/pelo-motor", pelo_motor);
	return g_test_run ();
}
