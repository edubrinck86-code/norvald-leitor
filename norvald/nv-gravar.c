/* Norvald Leitor, 24/12/2026. GPL-2.0-or-later (ver COPYING). */
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <glib/gstdio.h>
#include <gio/gio.h>

#include "nv-gravar.h"

gboolean
nv_gravar_so_acrescentou (const char *antigo, const char *novo, gsize n, GError **erro)
{
	g_autoptr(GMappedFile) a = g_mapped_file_new (antigo, FALSE, erro);
	g_autoptr(GMappedFile) b = a ? g_mapped_file_new (novo, FALSE, erro) : NULL;

	if (!b)
		return FALSE;
	if (n > 0 && g_mapped_file_get_length (a) >= n && g_mapped_file_get_length (b) > n &&
	    memcmp (g_mapped_file_get_contents (a), g_mapped_file_get_contents (b), n) == 0)
		return TRUE;
	g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			     "Este PDF não aceita o grifo sem ser refeito por inteiro. O arquivo ficou como estava; use Salvar como.");
	return FALSE;
}

static char *
marca_de (const GStatBuf *s)
{
	return g_strdup_printf ("%" G_GINT64_FORMAT ".%09ld-%" G_GINT64_FORMAT, (gint64) s->st_mtim.tv_sec, s->st_mtim.tv_nsec, (gint64) s->st_size);
}

gboolean
nv_gravar_grifos (EvDocument *doc, const char *uri, GError **erro)
{
	g_autoptr(GFile) f = g_file_new_for_uri (uri);
	g_autofree char *pedido = g_file_get_path (f);
	/* atalho para um PDF: troca-se o PDF, não o atalho */
	g_autofree char *arquivo = pedido ? realpath (pedido, NULL) : NULL;
	g_autofree char *pasta = NULL, *modelo = NULL, *uri_novo = NULL;
	/* o documento aberto parte sempre do arquivo como estava ao abrir; a segunda gravação refaz a primeira e soma o grifo novo */
	gsize original = GPOINTER_TO_SIZE (g_object_get_data (G_OBJECT (doc), "nv-original"));
	const char *gravado = g_object_get_data (G_OBJECT (doc), "nv-gravado");
	g_autofree char *marca = NULL;
	GStatBuf antes, agora;
	gboolean certo;
	int fd;

	if (!arquivo || g_stat (arquivo, &antes) != 0 || g_access (arquivo, W_OK) != 0) {
		g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED,
				     "Este arquivo não pode ser alterado aqui. O grifo só fica com Salvar como.");
		return FALSE;
	}
	marca = marca_de (&antes);
	if (gravado && !g_str_equal (gravado, marca)) {
		g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_WRONG_ETAG, "Outro programa mudou este arquivo. O grifo não foi gravado; abra de novo.");
		return FALSE;
	}
	if (original == 0)
		original = antes.st_size;
	pasta = g_path_get_dirname (arquivo);
	modelo = g_build_filename (pasta, ".norvald-grifo-XXXXXX", NULL);
	fd = g_mkstemp (modelo);
	if (fd < 0) {
		g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED,
				     "Esta pasta não aceita gravação. O grifo só fica com Salvar como.");
		return FALSE;
	}
	close (fd);
	uri_novo = g_filename_to_uri (modelo, NULL, NULL);

	ev_document_doc_mutex_lock ();
	certo = ev_document_save (doc, uri_novo, erro);
	ev_document_doc_mutex_unlock ();

	certo = certo && nv_gravar_so_acrescentou (arquivo, modelo, original, erro);
	if (certo && (g_stat (arquivo, &agora) != 0 || agora.st_mtime != antes.st_mtime || agora.st_size != antes.st_size)) {
		g_set_error_literal (erro, G_IO_ERROR, G_IO_ERROR_WRONG_ETAG, "O arquivo mudou agora há pouco. O grifo não foi gravado.");
		certo = FALSE;
	}
	if (certo) {
		fd = g_open (modelo, O_RDWR | O_CLOEXEC, 0);
		certo = fd >= 0 && fchmod (fd, antes.st_mode & 07777) == 0 && fsync (fd) == 0;
		if (fd >= 0)
			close (fd);
		certo = certo && g_rename (modelo, arquivo) == 0;
		if (!certo)
			g_set_error (erro, G_IO_ERROR, g_io_error_from_errno (errno), "O grifo não foi gravado: %s", g_strerror (errno));
	}
	if (!certo) {
		g_unlink (modelo);
	} else if (g_stat (arquivo, &agora) == 0) {
		g_object_set_data (G_OBJECT (doc), "nv-original", GSIZE_TO_POINTER (original));
		g_object_set_data_full (G_OBJECT (doc), "nv-gravado", marca_de (&agora), g_free);
	}
	return certo;
}
