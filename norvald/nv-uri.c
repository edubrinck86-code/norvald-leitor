/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#include <string.h>
#include <gio/gio.h>

#include "nv-uri.h"

/* qualquer programa (ou página web) pode chamar o esquema norvald://; os limites são por isso */
#define NV_URI_MAX 8192
#define NV_TRECHO_MAX 2000
#define NV_PAGINA_MAX 1000000
#define ESQUEMA "norvald://"

gboolean
nv_uri_e_norvald (const char *texto)
{
	return texto && g_str_has_prefix (texto, ESQUEMA);
}

static NvUri *
falhar (GError **erro, NvUri *uri, const char *motivo)
{
	g_set_error (erro, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Link norvald:// inválido: %s", motivo);
	nv_uri_liberar (uri);
	return NULL;
}

/* percent-encoding em UTF-8; NULL se estiver quebrado, tiver %00 ou não for UTF-8 */
static char *
decodificar (const char *texto, gsize n)
{
	GString *s = g_string_sized_new (n);

	for (gsize i = 0; i < n; i++) {
		if (texto[i] != '%') {
			g_string_append_c (s, texto[i]);
			continue;
		}
		if (i + 2 >= n || !g_ascii_isxdigit (texto[i + 1]) || !g_ascii_isxdigit (texto[i + 2]))
			goto ruim;
		{
			int c = g_ascii_xdigit_value (texto[i + 1]) * 16 + g_ascii_xdigit_value (texto[i + 2]);

			if (c == 0)
				goto ruim;
			g_string_append_c (s, (char) c);
		}
		i += 2;
	}
	if (!g_utf8_validate (s->str, s->len, NULL))
		goto ruim;
	return g_string_free (s, FALSE);
ruim:
	g_string_free (s, TRUE);
	return NULL;
}

static gboolean
numero (const char *texto, gsize n, int *saida)
{
	gint64 v = 0;

	if (n == 0 || n > 7)
		return FALSE;
	for (gsize i = 0; i < n; i++) {
		if (!g_ascii_isdigit (texto[i]))
			return FALSE;
		v = v * 10 + (texto[i] - '0');
	}
	if (v > NV_PAGINA_MAX)
		return FALSE;
	*saida = (int) v;
	return TRUE;
}

NvUri *
nv_uri_ler (const char *texto, GError **erro)
{
	NvUri *uri = g_new0 (NvUri, 1);
	const char *resto, *fim, *consulta, *cerquilha, *barra, *dois_pontos;

	if (!nv_uri_e_norvald (texto) || strlen (texto) > NV_URI_MAX)
		return falhar (erro, uri, "esquema ou tamanho");

	resto = texto + strlen (ESQUEMA);
	consulta = strchr (resto, '?');
	fim = consulta ? consulta : resto + strlen (resto);
	cerquilha = memchr (resto, '#', fim - resto);
	if (!cerquilha)
		return falhar (erro, uri, "falta #página:ordem");
	barra = memchr (resto, '/', cerquilha - resto);
	if (!barra)
		return falhar (erro, uri, "falta o arquivo");
	dois_pontos = memchr (cerquilha, ':', fim - cerquilha);
	if (!dois_pontos ||
	    !numero (cerquilha + 1, dois_pontos - cerquilha - 1, &uri->pagina) ||
	    !numero (dois_pontos + 1, fim - dois_pontos - 1, &uri->ordem))
		return falhar (erro, uri, "página ou ordem");

	uri->trabalho = decodificar (resto, barra - resto);
	uri->caminho = decodificar (barra + 1, cerquilha - barra - 1);
	if (!uri->trabalho || !uri->caminho || !*uri->trabalho || !*uri->caminho)
		return falhar (erro, uri, "trabalho ou arquivo");

	if (consulta) {
		g_auto(GStrv) pares = g_strsplit (consulta + 1, "&", 32);

		for (int i = 0; pares[i]; i++) {
			char *igual = strchr (pares[i], '=');
			g_autofree char *valor = NULL;

			if (!igual)
				continue;
			*igual = '\0';
			/* campo desconhecido é ignorado (versão futura acrescenta sem quebrar) */
			if (!g_str_equal (pares[i], "v") && !g_str_equal (pares[i], "t"))
				continue;
			valor = decodificar (igual + 1, strlen (igual + 1));
			if (!valor)
				return falhar (erro, uri, "parâmetro mal codificado");
			if (pares[i][0] == 'v' && strlen (valor) == 16 && !uri->versao)
				uri->versao = g_ascii_strdown (valor, -1);
			else if (pares[i][0] == 't' && *valor && !uri->trecho)
				uri->trecho = g_utf8_substring (valor, 0, MIN (g_utf8_strlen (valor, -1), NV_TRECHO_MAX));
		}
	}

	uri->texto = g_strdup (texto);
	return uri;
}

void
nv_uri_liberar (NvUri *uri)
{
	if (!uri)
		return;
	g_free (uri->texto);
	g_free (uri->trabalho);
	g_free (uri->caminho);
	g_free (uri->versao);
	g_free (uri->trecho);
	g_free (uri);
}
