/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#include <string.h>

#include "nv-trecho.h"

#define NV_MAX_CANDIDATOS 80

static void
juntar (GPtrArray *lista, GHashTable *vistos, char *novo)
{
	if (lista->len >= NV_MAX_CANDIDATOS || g_utf8_strlen (novo, -1) < 3 || g_hash_table_contains (vistos, novo)) {
		g_free (novo);
		return;
	}
	g_hash_table_add (vistos, novo);
	g_ptr_array_add (lista, novo);
}

GStrv
nv_trecho_candidatos (const char *trecho)
{
	static const guint janelas[] = { 14, 10, 7, 5, 3 };
	g_autoptr(GPtrArray) palavras = g_ptr_array_new_with_free_func (g_free);
	g_autoptr(GHashTable) vistos = g_hash_table_new (g_str_hash, g_str_equal);
	GPtrArray *lista = g_ptr_array_new ();

	if (trecho && g_utf8_validate (trecho, -1, NULL)) {
		GString *palavra = g_string_new (NULL);

		for (const char *p = trecho; ; p = g_utf8_next_char (p)) {
			gunichar c = g_utf8_get_char (p);

			if (c == 0 || g_unichar_isspace (c)) {
				if (palavra->len)
					g_ptr_array_add (palavras, g_strdup (palavra->str));
				g_string_truncate (palavra, 0);
				if (c == 0)
					break;
			} else {
				g_string_append_unichar (palavra, c);
			}
		}
		g_string_free (palavra, TRUE);
	}

	if (palavras->len) {
		g_ptr_array_add (palavras, NULL);
		juntar (lista, vistos, g_strjoinv (" ", (char **) palavras->pdata));
		g_ptr_array_remove_index (palavras, palavras->len - 1);
	}

	for (guint j = 0; j < G_N_ELEMENTS (janelas); j++) {
		guint n = janelas[j];

		if (palavras->len <= n)
			continue;
		for (guint i = 0; ; i += MAX (1, n / 2)) {
			guint ini = MIN (i, palavras->len - n);
			GString *s = g_string_new (g_ptr_array_index (palavras, ini));

			for (guint k = 1; k < n; k++)
				g_string_append_printf (s, " %s", (char *) g_ptr_array_index (palavras, ini + k));
			juntar (lista, vistos, g_string_free (s, FALSE));
			if (ini == palavras->len - n)
				break;
		}
	}

	g_ptr_array_add (lista, NULL);
	return (GStrv) g_ptr_array_free (lista, FALSE);
}
