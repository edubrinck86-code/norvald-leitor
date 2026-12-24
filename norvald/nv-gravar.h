/* Norvald Leitor, 24/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include "ev-document.h"

G_BEGIN_DECLS

/* TRUE se novo começa com os n primeiros bytes de antigo e tem algo a mais (o PDF guarda o grifo no fim do arquivo) */
gboolean nv_gravar_so_acrescentou (const char *antigo, const char *novo, gsize n, GError **erro);
/* Grava os grifos no próprio PDF. Escreve ao lado, confere que o original está inteiro dentro do novo e troca de uma vez;
 * em qualquer dúvida o arquivo da pessoa fica como estava. */
gboolean nv_gravar_grifos (EvDocument *doc, const char *uri, GError **erro);

G_END_DECLS
