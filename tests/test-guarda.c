/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later. */
#include <glib.h>
#include <glib/gstdio.h>

#include "nv-guarda.h"

static GHashTable *
tabela (const char *chave, const char *valor)
{
	GHashTable *t = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);

	g_hash_table_insert (t, g_strdup (chave), g_strdup (valor));
	return t;
}

static guint
contar (const char *dir)
{
	GDir *d = g_dir_open (dir, 0, NULL);
	guint n = 0;

	while (g_dir_read_name (d))
		n++;
	g_dir_close (d);
	return n;
}

static void
ida_e_volta (void)
{
	g_autofree char *dir = g_dir_make_tmp ("nv-XXXXXX", NULL);
	g_autoptr(GHashTable) itens = tabela ("page", "11");
	g_autoptr(GHashTable) lido = NULL;
	g_autofree char *arquivo = NULL, *dados = NULL;
	GStatBuf st;

	g_hash_table_insert (itens, g_strdup ("bookmarks"), g_strdup ("[(uint32 3, 'Página 4')]"));
	g_assert_true (nv_guarda_gravar (dir, "file:///tmp/segredo.pdf", itens, NULL));
	lido = nv_guarda_ler (dir, "file:///tmp/segredo.pdf");
	g_assert_cmpstr (g_hash_table_lookup (lido, "page"), ==, "11");
	g_assert_cmpstr (g_hash_table_lookup (lido, "bookmarks"), ==, "[(uint32 3, 'Página 4')]");

	arquivo = nv_guarda_arquivo (dir, "file:///tmp/segredo.pdf");
	g_assert_cmpint (g_stat (arquivo, &st), ==, 0);
	g_assert_cmpint (st.st_mode & 0777, ==, 0600);
	/* nem o caminho nem o nome do documento vão para o disco */
	g_assert_null (g_strstr_len (arquivo, -1, "segredo"));
	g_assert_true (g_file_get_contents (arquivo, &dados, NULL, NULL));
	g_assert_null (g_strstr_len (dados, -1, "segredo"));
}

static void
desconhecido_e_estragado (void)
{
	g_autofree char *dir = g_dir_make_tmp ("nv-XXXXXX", NULL);
	g_autofree char *arquivo = nv_guarda_arquivo (dir, "file:///x.pdf");
	g_autoptr(GHashTable) a = nv_guarda_ler (dir, "file:///x.pdf");
	g_autoptr(GHashTable) b = NULL;

	g_assert_cmpuint (g_hash_table_size (a), ==, 0);
	g_assert_true (g_file_set_contents (arquivo, "isto não é um ini [", -1, NULL));
	b = nv_guarda_ler (dir, "file:///x.pdf");
	g_assert_cmpuint (g_hash_table_size (b), ==, 0);
}

static void
limites (void)
{
	g_autofree char *dir = g_dir_make_tmp ("nv-XXXXXX", NULL);
	g_autofree char *grande = g_strnfill (NV_GUARDA_MAX_VALOR + 1, 'a');
	g_autoptr(GHashTable) itens = tabela ("bookmarks", grande);
	g_autoptr(GHashTable) lido = NULL;

	g_assert_true (nv_guarda_gravar (dir, "file:///0.pdf", itens, NULL));
	lido = nv_guarda_ler (dir, "file:///0.pdf");
	g_assert_null (g_hash_table_lookup (lido, "bookmarks"));

	for (int i = 1; i <= 5; i++) {
		g_autofree char *uri = g_strdup_printf ("file:///%d.pdf", i);

		g_usleep (20000);
		g_assert_true (nv_guarda_gravar (dir, uri, itens, NULL));
	}
	nv_guarda_podar (dir, 3);
	g_assert_cmpuint (contar (dir), ==, 3);
	{
		g_autofree char *velho = nv_guarda_arquivo (dir, "file:///0.pdf");
		g_autofree char *novo = nv_guarda_arquivo (dir, "file:///5.pdf");

		g_assert_false (g_file_test (velho, G_FILE_TEST_EXISTS));
		g_assert_true (g_file_test (novo, G_FILE_TEST_EXISTS));
	}
}

int
main (int argc, char **argv)
{
	g_test_init (&argc, &argv, NULL);
	g_test_add_func ("/guarda/ida-e-volta", ida_e_volta);
	g_test_add_func ("/guarda/desconhecido-e-estragado", desconhecido_e_estragado);
	g_test_add_func ("/guarda/limites", limites);
	return g_test_run ();
}
