/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include <glib.h>

G_BEGIN_DECLS

/* Pedaços do trecho a procurar, do maior para o menor. A busca do Poppler só atravessa UMA quebra de linha,
 * então uma citação longa quase nunca é achada inteira. */
GStrv nv_trecho_candidatos (const char *trecho);

G_END_DECLS
