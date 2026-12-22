/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <json-glib/json-glib.h>

#include "nv-trabalho.h"

#define PORTA_PADRAO "127.0.0.1:8794"
#define RESPOSTA_MAX (512 * 1024)
#define MOTOR_DESLIGADO "O motor está desligado; sem ele o Leitor não sabe a pasta do trabalho. " \
                        "Abra o arquivo pelo caminho normal."

/* só dentro da máquina, sem proxy */
char *
nv_motor_get (const char *alvo_pedido, GError **erro)
{
	const char *endereco = g_getenv ("NORVALD_PORTA");
	g_autoptr(GSocketConnectable) alvo = NULL;
	g_autoptr(GSocketClient) cliente = g_socket_client_new ();
	g_autoptr(GSocketConnection) con = NULL;
	g_autoptr(GString) resposta = g_string_new (NULL);
	g_autoptr(GInetAddress) ip = NULL;
	g_autofree char *pedido = NULL;
	const char *corpo, *nome;
	char bloco[4096];
	gssize n;

	if (!endereco || !*endereco)
		endereco = PORTA_PADRAO;
	alvo = g_network_address_parse (endereco, 8794, NULL);
	if (alvo)
		ip = g_inet_address_new_from_string (g_network_address_get_hostname (G_NETWORK_ADDRESS (alvo)));
	if (!ip || !g_inet_address_get_is_loopback (ip)) {
		g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED, MOTOR_DESLIGADO);
		return NULL;
	}

	/* o motor só atende Host com a porta (403 sem ela): proteção contra DNS rebinding */
	nome = g_network_address_get_hostname (G_NETWORK_ADDRESS (alvo));
	pedido = g_strdup_printf ("GET %s HTTP/1.1\r\nHost: %s%s%s:%u\r\nConnection: close\r\n\r\n",
	                          alvo_pedido, strchr (nome, ':') ? "[" : "", nome, strchr (nome, ':') ? "]" : "",
	                          g_network_address_get_port (G_NETWORK_ADDRESS (alvo)));

	g_socket_client_set_enable_proxy (cliente, FALSE);
	g_socket_client_set_timeout (cliente, 3);
	con = g_socket_client_connect (cliente, alvo, NULL, NULL);
	if (!con ||
	    !g_output_stream_write_all (g_io_stream_get_output_stream (G_IO_STREAM (con)),
	                                pedido, strlen (pedido), NULL, NULL, NULL)) {
		g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED, MOTOR_DESLIGADO);
		return NULL;
	}
	while ((n = g_input_stream_read (g_io_stream_get_input_stream (G_IO_STREAM (con)),
	                                 bloco, sizeof bloco, NULL, NULL)) > 0) {
		g_string_append_len (resposta, bloco, n);
		if (resposta->len > RESPOSTA_MAX)
			break;
	}

	corpo = strstr (resposta->str, "\r\n\r\n");
	if (n < 0 || resposta->len > RESPOSTA_MAX || !corpo || resposta->len < 12 ||
	    !g_str_has_prefix (resposta->str, "HTTP/1.") || !g_str_has_prefix (resposta->str + 8, " 200")) {
		g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_FAILED, "O motor respondeu algo que o Leitor não entende.");
		return NULL;
	}
	return g_strdup (corpo + 4);
}

char *
nv_trabalho_raiz (const char *trabalho, GError **erro)
{
	g_autofree char *corpo = nv_motor_get ("/trabalhos", erro);
	g_autoptr(JsonParser) json = json_parser_new ();
	JsonNode *raiz;
	JsonArray *lista;

	if (!corpo)
		return NULL;
	if (!json_parser_load_from_data (json, corpo, -1, NULL) ||
	    !(raiz = json_parser_get_root (json)) || !JSON_NODE_HOLDS_ARRAY (raiz)) {
		g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_FAILED, "O motor respondeu algo que o Leitor não entende.");
		return NULL;
	}

	lista = json_node_get_array (raiz);
	for (guint i = 0; i < json_array_get_length (lista); i++) {
		JsonNode *item = json_array_get_element (lista, i);
		JsonObject *o;
		const char *nome, *pasta;

		if (!JSON_NODE_HOLDS_OBJECT (item))
			continue;
		o = json_node_get_object (item);
		nome = json_object_get_string_member_with_default (o, "nome", NULL);
		pasta = json_object_get_string_member_with_default (o, "raiz", NULL);
		if (nome && pasta && g_str_equal (nome, trabalho) && g_path_is_absolute (pasta))
			return g_strdup (pasta);
	}

	g_set_error (erro, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "O motor não conhece o trabalho “%s”.", trabalho);
	return NULL;
}

char *
nv_trabalho_arquivo (const char *raiz, const char *caminho, GError **erro)
{
	g_auto(GStrv) partes = g_strsplit (caminho, "/", -1);
	g_autofree char *inteiro = NULL, *base = NULL, *prefixo = NULL;
	char *real_raiz, *real, *saida = NULL;

	for (int i = 0; partes[i]; i++) {
		if (!*partes[i] || g_str_equal (partes[i], ".") || g_str_equal (partes[i], "..")) {
			g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED,
			                     "O link aponta para fora do trabalho.");
			return NULL;
		}
	}

	real_raiz = realpath (raiz, NULL);
	inteiro = g_build_filename (raiz, caminho, NULL);
	real = realpath (inteiro, NULL);
	if (!real_raiz || !real) {
		g_set_error (erro, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "O arquivo “%s” não está no trabalho.", caminho);
	} else {
		base = g_strdup (real_raiz);
		prefixo = g_str_has_suffix (base, "/") ? g_strdup (base) : g_strconcat (base, "/", NULL);
		if (!g_str_has_prefix (real, prefixo))
			g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED,
			                     "O link aponta para fora do trabalho.");
		else if (!g_file_test (real, G_FILE_TEST_IS_REGULAR))
			g_set_error (erro, G_IO_ERROR, G_IO_ERROR_NOT_REGULAR_FILE, "“%s” não é um arquivo.", caminho);
		else
			saida = g_strdup (real);
	}
	free (real_raiz);
	free (real);
	return saida;
}

gboolean
nv_trabalho_versao_confere (const char *arquivo, const char *versao)
{
	g_autoptr(GChecksum) soma = g_checksum_new (G_CHECKSUM_SHA256);
	g_autoptr(GFile) f = g_file_new_for_path (arquivo);
	g_autoptr(GFileInputStream) in = g_file_read (f, NULL, NULL);
	guchar bloco[65536];
	gssize n;

	if (!in)
		return FALSE;
	while ((n = g_input_stream_read (G_INPUT_STREAM (in), bloco, sizeof bloco, NULL, NULL)) > 0)
		g_checksum_update (soma, bloco, n);
	return n == 0 && g_ascii_strncasecmp (g_checksum_get_string (soma), versao, 16) == 0;
}
