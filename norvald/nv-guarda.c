/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#include <errno.h>
#include <string.h>
#include <glib/gstdio.h>
#include <gio/gio.h>

#include "nv-guarda.h"

#define GRUPO "doc"

static char *
pasta (const char *dir)
{
	if (dir)
		return g_strdup (dir);
	return g_build_filename (g_get_user_state_dir (), "norvald-leitor", "docs", NULL);
}

char *
nv_guarda_arquivo (const char *dir, const char *uri)
{
	g_autofree char *base = pasta (dir);
	g_autofree char *soma = g_compute_checksum_for_string (G_CHECKSUM_SHA256, uri, -1);
	g_autofree char *nome = g_strconcat (soma, ".ini", NULL);

	return g_build_filename (base, nome, NULL);
}

GHashTable *
nv_guarda_ler (const char *dir, const char *uri)
{
	GHashTable *itens = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);
	g_autofree char *arquivo = nv_guarda_arquivo (dir, uri);
	g_autoptr(GKeyFile) kf = g_key_file_new ();
	g_auto(GStrv) chaves = NULL;

	if (!g_key_file_load_from_file (kf, arquivo, G_KEY_FILE_NONE, NULL))
		return itens;
	chaves = g_key_file_get_keys (kf, GRUPO, NULL, NULL);
	for (int i = 0; chaves && chaves[i]; i++) {
		char *v = g_key_file_get_string (kf, GRUPO, chaves[i], NULL);

		if (v)
			g_hash_table_insert (itens, g_strdup (chaves[i]), v);
	}
	return itens;
}

typedef struct {
	char *arquivo;
	gint64 quando;
} Antigo;

static int
mais_novo_primeiro (gconstpointer a, gconstpointer b)
{
	const Antigo *x = a, *y = b;

	return x->quando < y->quando ? 1 : x->quando > y->quando ? -1 : 0;
}

void
nv_guarda_podar (const char *dir, guint max)
{
	g_autofree char *base = pasta (dir);
	g_autoptr(GArray) todos = g_array_new (FALSE, FALSE, sizeof (Antigo));
	GDir *d = g_dir_open (base, 0, NULL);
	const char *nome;

	if (!d)
		return;
	while ((nome = g_dir_read_name (d))) {
		Antigo a;
		GStatBuf st;

		if (!g_str_has_suffix (nome, ".ini"))
			continue;
		a.arquivo = g_build_filename (base, nome, NULL);
		if (g_stat (a.arquivo, &st) != 0) {
			g_free (a.arquivo);
			continue;
		}
		a.quando = (gint64) st.st_mtim.tv_sec * 1000000 + st.st_mtim.tv_nsec / 1000;
		g_array_append_val (todos, a);
	}
	g_dir_close (d);

	g_array_sort (todos, mais_novo_primeiro);
	for (guint i = 0; i < todos->len; i++) {
		Antigo *a = &g_array_index (todos, Antigo, i);

		if (i >= max)
			g_unlink (a->arquivo);
		g_free (a->arquivo);
	}
}

gboolean
nv_guarda_gravar (const char *dir, const char *uri, GHashTable *itens, GError **erro)
{
	g_autofree char *base = pasta (dir);
	g_autofree char *arquivo = nv_guarda_arquivo (dir, uri);
	g_autoptr(GKeyFile) kf = g_key_file_new ();
	g_autofree char *dados = NULL;
	gboolean novo;
	GHashTableIter it;
	gpointer k, v;
	gsize tam = 0;

	if (g_mkdir_with_parents (base, 0700) != 0) {
		g_set_error (erro, G_FILE_ERROR, g_file_error_from_errno (errno), "Não criei %s", base);
		return FALSE;
	}

	g_hash_table_iter_init (&it, itens);
	while (g_hash_table_iter_next (&it, &k, &v)) {
		if (v && strlen (v) <= NV_GUARDA_MAX_VALOR)
			g_key_file_set_string (kf, GRUPO, k, v);
	}
	dados = g_key_file_to_data (kf, &tam, NULL);

	novo = !g_file_test (arquivo, G_FILE_TEST_EXISTS);
	if (!g_file_set_contents_full (arquivo, dados, tam, G_FILE_SET_CONTENTS_CONSISTENT, 0600, erro))
		return FALSE;
	if (novo)
		nv_guarda_podar (dir, NV_GUARDA_MAX_DOCUMENTOS);
	return TRUE;
}
