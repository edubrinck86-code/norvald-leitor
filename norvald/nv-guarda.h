/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include <glib.h>

G_BEGIN_DECLS

/* Memória por documento (página, zoom, marcadores) no lugar do gvfs: um arquivo pequeno por documento,
 * com o nome tirado do SHA-256 da URI. Não guarda URI, título, autor nem texto do documento. */

#define NV_GUARDA_MAX_DOCUMENTOS 500
#define NV_GUARDA_MAX_VALOR 65536

/* dir NULL = $XDG_STATE_HOME/norvald-leitor/docs */
char       *nv_guarda_arquivo (const char *dir, const char *uri);
GHashTable *nv_guarda_ler     (const char *dir, const char *uri);
gboolean    nv_guarda_gravar  (const char *dir, const char *uri, GHashTable *itens, GError **erro);
/* apaga os mais antigos além de max */
void        nv_guarda_podar   (const char *dir, guint max);

G_END_DECLS
