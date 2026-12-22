/* Norvald Leitor, 21/12/2026. A regra do fragmento (#page=, #nameddest=) vem do shell/main.c do Evince 48.1
 * (Copyright (C) 2004 Marco Pesenti Gritti). GPL-2.0-or-later (ver COPYING). */
#include <string.h>

#include "nv-argumentos.h"
#include "nv-uri.h"

static void
alvo_liberar (gpointer dado)
{
	NvAlvo *a = dado;

	g_free (a->uri);
	nv_uri_liberar (a->link);
	g_free (a->rotulo);
	g_free (a->destino);
	g_free (a->trecho);
	g_free (a);
}

void
nv_pedido_liberar (NvPedido *p)
{
	if (!p)
		return;
	g_clear_pointer (&p->alvos, g_ptr_array_unref);
	g_free (p->config_impressao);
	g_free (p);
}

static gboolean
so_digitos (const char *s)
{
	if (!*s)
		return FALSE;
	for (; *s; s++)
		if (!g_ascii_isdigit (*s))
			return FALSE;
	return TRUE;
}

static void
aplicar_fragmento (NvAlvo *alvo, const char *fragmento)
{
	g_autoptr(GHashTable) par = NULL;
	const char *v;

	if (so_digitos (fragmento)) {
		alvo->rotulo = g_strdup (fragmento);
		return;
	}
	par = g_uri_parse_params (fragmento, -1, "&", G_URI_PARAMS_CASE_INSENSITIVE, NULL);
	if (!par)
		return;
	if ((v = g_hash_table_lookup (par, "nameddest")))
		alvo->destino = g_strdup (v);
	else if ((v = g_hash_table_lookup (par, "page")))
		alvo->rotulo = g_strdup (v);
}

static NvAlvo *
ler_alvo (const char *texto, const char *cwd, GError **erro)
{
	NvAlvo *alvo = g_new0 (NvAlvo, 1);
	g_autofree char *nome = g_strdup (texto);
	g_autoptr(GFile) arquivo = NULL;
	char *cerquilha;

	if (nv_uri_e_norvald (texto)) {
		/* aqui só o formato; a pasta do trabalho é perguntada ao motor na hora de abrir */
		alvo->link = nv_uri_ler (texto, erro);
		if (!alvo->link) {
			alvo_liberar (alvo);
			return NULL;
		}
		alvo->pagina = alvo->link->pagina;
		alvo->trecho = g_strdup (alvo->link->trecho);
		return alvo;
	}

	/* "#" pode ser parte do nome do arquivo; só vale como fragmento se o caminho inteiro não existe */
	cerquilha = strrchr (nome, '#');
	if (cerquilha) {
		g_autoptr(GFile) inteiro = g_file_new_for_commandline_arg_and_cwd (nome, cwd);

		if (!g_file_query_exists (inteiro, NULL)) {
			*cerquilha = '\0';
			aplicar_fragmento (alvo, cerquilha + 1);
		}
	}

	arquivo = g_file_new_for_commandline_arg_and_cwd (nome, cwd);
	alvo->uri = g_file_get_uri (arquivo);
	return alvo;
}

NvPedido *
nv_argumentos_ler (const char * const *argv, const char *cwd, GError **erro)
{
	g_autoptr(GOptionContext) contexto = g_option_context_new ("[ARQUIVO…]");
	g_autoptr(NvPedido) pedido = g_new0 (NvPedido, 1);
	g_autofree char *rotulo = NULL, *destino = NULL, *trecho = NULL;
	g_auto(GStrv) arquivos = NULL;
	g_auto(GStrv) copia = g_strdupv ((char **) argv);
	int pagina = 0;
	GOptionEntry opcoes[] = {
		{ "new-window", 'o', 0, G_OPTION_ARG_NONE, &pedido->nova_janela, "Abre uma janela nova", NULL },
		{ "page-label", 'p', 0, G_OPTION_ARG_FILENAME, &rotulo, "Rótulo impresso da página (iv, 12)", "RÓTULO" },
		{ "page-index", 'i', 0, G_OPTION_ARG_INT, &pagina, "Página física, a partir de 1", "N" },
		{ "named-dest", 'n', 0, G_OPTION_ARG_FILENAME, &destino, "Destino nomeado", "DESTINO" },
		{ "fullscreen", 'f', 0, G_OPTION_ARG_NONE, &pedido->tela_cheia, "Tela cheia", NULL },
		{ "presentation", 's', 0, G_OPTION_ARG_NONE, &pedido->apresentacao, "Apresentação", NULL },
		{ "preview", 'w', 0, G_OPTION_ARG_NONE, &pedido->previa, "Pré-visualização de impressão", NULL },
		{ "find", 'l', 0, G_OPTION_ARG_FILENAME, &trecho, "Trecho a destacar", "TRECHO" },
		{ "unlink-tempfile", 'u', G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_NONE, &pedido->apagar_temp, NULL, NULL },
		{ "print-settings", 't', G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &pedido->config_impressao, NULL, NULL },
		{ "version", 0, 0, G_OPTION_ARG_NONE, &pedido->versao, "Mostra a versão", NULL },
		{ G_OPTION_REMAINING, 0, 0, G_OPTION_ARG_FILENAME_ARRAY, &arquivos, NULL, NULL },
		{ NULL }
	};

	g_option_context_add_main_entries (contexto, opcoes, NULL);
	if (!g_option_context_parse_strv (contexto, &copia, erro))
		return NULL;

	/* lidos como bytes crus: a conversão de locale do GOption recusa acentos quando o locale é "C" */
	if ((rotulo && !g_utf8_validate (rotulo, -1, NULL)) || (destino && !g_utf8_validate (destino, -1, NULL)) ||
	    (trecho && !g_utf8_validate (trecho, -1, NULL))) {
		g_set_error_literal (erro, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE, "Argumento fora de UTF-8");
		return NULL;
	}

	pedido->alvos = g_ptr_array_new_with_free_func (alvo_liberar);
	for (int i = 0; arquivos && arquivos[i]; i++) {
		NvAlvo *a = ler_alvo (arquivos[i], cwd, erro);

		if (!a)
			return NULL;
		/* o que veio no próprio endereço vale mais que as opções */
		if (!a->link && !a->pagina && !a->rotulo && !a->destino) {
			if (rotulo)
				a->rotulo = g_strdup (rotulo);
			else if (pagina > 0)
				a->pagina = pagina;
			else if (destino)
				a->destino = g_strdup (destino);
		}
		if (!a->link && !a->trecho && trecho && *trecho)
			a->trecho = g_strdup (trecho);
		g_ptr_array_add (pedido->alvos, a);
	}

	return g_steal_pointer (&pedido);
}
