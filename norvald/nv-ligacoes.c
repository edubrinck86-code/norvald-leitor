/* Norvald Leitor, 22/12/2026. GPL-2.0-or-later (ver COPYING). */
#include <string.h>
#include <json-glib/json-glib.h>

#include "nv-ligacoes.h"
#include "nv-trabalho.h"

#define MAXIMO_POR_GRUPO 60

static void
ligacao_liberar (gpointer dado)
{
	NvLigacao *l = dado;

	g_free (l->nome);
	g_free (l->detalhe);
	g_free (l->link);
	g_free (l);
}

static const char *
texto (JsonObject *o, const char *chave)
{
	JsonNode *n = json_object_get_member (o, chave);

	return n && JSON_NODE_HOLDS_VALUE (n) && json_node_get_value_type (n) == G_TYPE_STRING
	       ? json_node_get_string (n) : NULL;
}

static JsonObject *
objeto (JsonParser *json, const char *corpo)
{
	JsonNode *raiz;

	if (!corpo || !json_parser_load_from_data (json, corpo, -1, NULL))
		return NULL;
	raiz = json_parser_get_root (json);
	return raiz && JSON_NODE_HOLDS_OBJECT (raiz) ? json_node_get_object (raiz) : NULL;
}

static char *
paginas_citadas (JsonObject *o)
{
	JsonNode *n = json_object_get_member (o, "paginas");
	g_autoptr(GString) s = g_string_new (NULL);
	JsonArray *a;

	if (!n || !JSON_NODE_HOLDS_ARRAY (n))
		return g_strdup ("");
	a = json_node_get_array (n);
	for (guint i = 0; i < json_array_get_length (a) && i < 6; i++) {
		JsonNode *p = json_array_get_element (a, i);

		if (JSON_NODE_HOLDS_VALUE (p) && json_node_get_value_type (p) == G_TYPE_INT64)
			g_string_append_printf (s, "%s%" G_GINT64_FORMAT, s->len ? ", " : "p. ", json_node_get_int (p));
	}
	return g_string_free (g_steal_pointer (&s), FALSE);
}

GPtrArray *
nv_ligacoes_ler (const char *corpo)
{
	static const struct { const char *chave, *lugar; } grupos[NV_GRUPOS] = {
		{ "cita", "link_evidencia" }, { "citado_por", "link_evidencia" }, { "ligados", "link_la" },
	};
	g_autoptr(JsonParser) json = json_parser_new ();
	JsonObject *tudo = objeto (json, corpo);
	GPtrArray *saida;

	if (!tudo || !texto (tudo, "trabalho"))
		return NULL;

	saida = g_ptr_array_new_with_free_func (ligacao_liberar);
	for (int g = 0; g < NV_GRUPOS; g++) {
		JsonNode *n = json_object_get_member (tudo, grupos[g].chave);
		guint primeiro = saida->len;
		JsonArray *a;

		if (!n || !JSON_NODE_HOLDS_ARRAY (n))
			continue;
		a = json_node_get_array (n);
		for (guint i = 0; i < json_array_get_length (a) && saida->len - primeiro < MAXIMO_POR_GRUPO; i++) {
			JsonNode *item = json_array_get_element (a, i);
			const char *nome, *link;
			g_autofree char *detalhe = NULL;
			NvLigacao *l = NULL;
			JsonObject *o;

			if (!JSON_NODE_HOLDS_OBJECT (item))
				continue;
			o = json_node_get_object (item);
			nome = texto (o, "nome");
			if (!nome)
				continue;
			link = texto (o, grupos[g].lugar);
			if (!link)
				link = texto (o, "link");
			if (link && !g_str_has_prefix (link, "norvald://"))
				link = NULL;

			if (g == NV_MESMOS_DADOS) {
				const char *qual = texto (o, "item"), *valor = texto (o, "valor");

				detalhe = g_strstrip (g_strdup_printf ("%s %s", qual ? qual : "", valor ? valor : ""));
				/* o mesmo documento por vários dados vira uma linha só */
				for (guint k = primeiro; k < saida->len && !l; k++) {
					NvLigacao *outra = g_ptr_array_index (saida, k);

					if (g_str_equal (outra->nome, nome))
						l = outra;
				}
				if (l) {
					char *junto = g_strdup_printf ("%s · %s", l->detalhe, detalhe);

					g_free (l->detalhe);
					l->detalhe = junto;
					continue;
				}
			} else {
				detalhe = paginas_citadas (o);
			}

			l = g_new0 (NvLigacao, 1);
			l->grupo = g;
			l->nome = g_strdup (nome);
			l->detalhe = g_steal_pointer (&detalhe);
			l->link = g_strdup (link);
			g_ptr_array_add (saida, l);
		}
	}
	return saida;
}

GPtrArray *
nv_ligacoes_consultar (const char *caminho)
{
	g_autofree char *codificado = g_uri_escape_string (caminho, NULL, FALSE);
	g_autofree char *alvo = g_strconcat ("/ligacoes?caminho=", codificado, NULL);
	g_autofree char *corpo = nv_motor_get (alvo, NULL);

	return nv_ligacoes_ler (corpo);
}

char *
nv_motor_procurar (const char *link, const char *raiz, int *pagina)
{
	g_autofree char *codificado = g_uri_escape_string (link, NULL, FALSE);
	g_autofree char *alvo = g_strconcat ("/abrir?link=", codificado, NULL);
	g_autofree char *corpo = nv_motor_get (alvo, NULL);
	g_autoptr(JsonParser) json = json_parser_new ();
	g_autofree char *prefixo = g_str_has_suffix (raiz, "/") ? g_strdup (raiz) : g_strconcat (raiz, "/", NULL);
	JsonObject *o = objeto (json, corpo);
	const char *arquivo = o ? texto (o, "arquivo") : NULL;
	char *achado;

	/* o caminho vem de fora: passa pela mesma conferência do link (nada fora da raiz) */
	if (!arquivo || !g_str_has_prefix (arquivo, prefixo))
		return NULL;
	achado = nv_trabalho_arquivo (raiz, arquivo + strlen (prefixo), NULL);
	if (achado) {
		JsonNode *p = json_object_get_member (o, "pagina");
		gint64 n = p && JSON_NODE_HOLDS_VALUE (p) ? json_node_get_int (p) : 0;

		*pagina = n > 0 && n <= 1000000 ? (int) n : 0;
	}
	return achado;
}
