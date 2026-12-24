/* Norvald Leitor, 24/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include <gtk/gtk.h>

#include "ev-document-model.h"
#include "ev-view.h"

G_BEGIN_DECLS

/* Grifar, Anotar, Copiar e Copiar citação sobre o texto selecionado: a mesma barrinha do Editor. */
typedef struct _NvBarrinha NvBarrinha;

NvBarrinha *nv_barrinha_nova     (EvDocumentModel *model, EvView *view);
void        nv_barrinha_liberar  (NvBarrinha *b);
void        nv_barrinha_esconder (NvBarrinha *b);
/* a cor do sistema e a nota escrita na barrinha entram no grifo que acabou de nascer */
void        nv_barrinha_vestir   (NvBarrinha *b, EvAnnotation *annot);
void        nv_barrinha_recado   (NvBarrinha *b, const char *texto);

G_END_DECLS
