/* Norvald Leitor, 21/12/2026. Motor de mentira numa porta local. GPL-2.0-or-later. */
#include <string.h>
#include <unistd.h>
#include <glib/gstdio.h>

#include "nv-trabalho.h"

static const char *resposta_json = "[{\"nome\":\"obra\",\"raiz\":\"/srv/obra\"}]";

static gboolean
atender (GThreadedSocketService *s, GSocketConnection *con, GObject *origem, gpointer dado)
{
	char pedido[1024];
	g_autofree char *r = g_strdup_printf ("HTTP/1.0 200 OK\r\nConnection: close\r\n\r\n%s", resposta_json);

	g_input_stream_read (g_io_stream_get_input_stream (G_IO_STREAM (con)), pedido, sizeof pedido, NULL, NULL);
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
raiz_pelo_motor (void)
{
	g_autoptr(GMainContext) contexto = g_main_context_new ();
	g_autoptr(GMainLoop) loop = g_main_loop_new (contexto, FALSE);
	g_autoptr(GSocketService) servico = NULL;
	g_autofree char *endereco = NULL, *raiz = NULL, *nada = NULL;
	g_autoptr(GError) erro = NULL;
	GThread *fio;
	guint16 porta;

	g_main_context_push_thread_default (contexto);
	servico = g_threaded_socket_service_new (2);
	porta = g_socket_listener_add_any_inet_port (G_SOCKET_LISTENER (servico), NULL, NULL);
	g_assert_cmpuint (porta, >, 0);
	g_signal_connect (servico, "run", G_CALLBACK (atender), NULL);
	g_socket_service_start (servico);
	g_main_context_pop_thread_default (contexto);
	fio = g_thread_new ("motor", laco, loop);

	endereco = g_strdup_printf ("127.0.0.1:%u", porta);
	g_setenv ("NORVALD_PORTA", endereco, TRUE);
	raiz = nv_trabalho_raiz ("obra", &erro);
	g_assert_no_error (erro);
	g_assert_cmpstr (raiz, ==, "/srv/obra");
	nada = nv_trabalho_raiz ("outra", &erro);
	g_assert_null (nada);
	g_assert_error (erro, G_IO_ERROR, G_IO_ERROR_NOT_FOUND);

	g_socket_service_stop (servico);
	g_main_loop_quit (loop);
	g_thread_join (fio);
}

static void
motor_desligado_e_endereco_de_fora (void)
{
	const char *ruins[] = { "127.0.0.1:1", "192.0.2.1:8794", "nao" };

	for (guint i = 0; i < G_N_ELEMENTS (ruins); i++) {
		g_autoptr(GError) erro = NULL;
		g_autofree char *raiz = NULL;

		g_setenv ("NORVALD_PORTA", ruins[i], TRUE);
		raiz = nv_trabalho_raiz ("obra", &erro);
		g_assert_null (raiz);
		g_assert_nonnull (strstr (erro->message, "motor está desligado"));
	}
}

static void
nao_sai_da_raiz (void)
{
	g_autofree char *base = g_dir_make_tmp ("nv-XXXXXX", NULL);
	g_autofree char *raiz = g_build_filename (base, "obra", NULL);
	g_autofree char *vizinha = g_build_filename (base, "obra2", NULL);
	g_autofree char *dentro = g_build_filename (raiz, "a.pdf", NULL);
	g_autofree char *fora = g_build_filename (vizinha, "segredo.pdf", NULL);
	g_autofree char *para_fora = g_build_filename (raiz, "fora.pdf", NULL);
	g_autofree char *para_dentro = g_build_filename (raiz, "atalho.pdf", NULL);
	g_autofree char *ok = NULL, *ok2 = NULL;
	static const char *ruins[] = { "../obra2/segredo.pdf", "/etc/passwd", "fora.pdf", "x/../a.pdf", "não-há.pdf", "" };

	g_mkdir (raiz, 0700);
	g_mkdir (vizinha, 0700);
	g_assert_true (g_file_set_contents (dentro, "abc", -1, NULL));
	g_assert_true (g_file_set_contents (fora, "xyz", -1, NULL));
	g_assert_cmpint (symlink (fora, para_fora), ==, 0);
	g_assert_cmpint (symlink (dentro, para_dentro), ==, 0);

	ok = nv_trabalho_arquivo (raiz, "a.pdf", NULL);
	g_assert_true (ok && g_str_has_suffix (ok, "/obra/a.pdf"));
	ok2 = nv_trabalho_arquivo (raiz, "atalho.pdf", NULL);
	g_assert_cmpstr (ok2, ==, ok);
	for (guint i = 0; i < G_N_ELEMENTS (ruins); i++) {
		g_autoptr(GError) erro = NULL;
		g_autofree char *r = nv_trabalho_arquivo (raiz, ruins[i], &erro);

		g_test_message ("%s", ruins[i]);
		g_assert_null (r);
		g_assert_nonnull (erro);
	}

	/* sha256("abc") começa em ba7816bf8f01cfea */
	g_assert_true (nv_trabalho_versao_confere (dentro, "ba7816bf8f01cfea"));
	g_assert_false (nv_trabalho_versao_confere (fora, "ba7816bf8f01cfea"));
}

int
main (int argc, char **argv)
{
	g_test_init (&argc, &argv, NULL);
	g_test_add_func ("/trabalho/raiz-pelo-motor", raiz_pelo_motor);
	g_test_add_func ("/trabalho/motor-desligado", motor_desligado_e_endereco_de_fora);
	g_test_add_func ("/trabalho/nao-sai-da-raiz", nao_sai_da_raiz);
	return g_test_run ();
}
