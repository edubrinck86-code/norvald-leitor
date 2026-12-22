/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include <gtk/gtk.h>

#include "ev-document-model.h"
#include "ev-view.h"

G_BEGIN_DECLS

/* Abrir numa página física com um trecho destacado, sem abrir a barra de busca. */
typedef struct _NvCitacao NvCitacao;

NvCitacao *nv_citacao_nova    (EvDocumentModel *model, EvView *view, GtkOverlay *overlay);
void       nv_citacao_liberar (NvCitacao *c);
/* vale para o documento atual ou, se ainda estiver carregando, para o próximo. Página 0 = sem página (só o aviso).
 * mudou = o arquivo não é mais a versão citada no link */
void       nv_citacao_pedir   (NvCitacao *c, int pagina_fisica, const char *trecho, gboolean mudou);
void       nv_citacao_limpar  (NvCitacao *c);

G_END_DECLS
