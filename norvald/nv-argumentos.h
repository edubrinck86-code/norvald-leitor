/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include <gio/gio.h>

#include "nv-uri.h"

G_BEGIN_DECLS

typedef struct {
	char *uri;          /* URI do arquivo; NULL quando veio um link norvald:// */
	NvUri *link;        /* o link, a resolver pelo motor (nv-trabalho) */
	int   pagina;       /* física, base 1; 0 = não informada */
	char *rotulo;       /* rótulo impresso (-p, #page=) */
	char *destino;      /* destino nomeado (-n, #nameddest=) */
	char *trecho;       /* trecho (-l, ?t=) */
} NvAlvo;

typedef struct {
	GPtrArray *alvos;   /* de NvAlvo */
	gboolean nova_janela;
	gboolean tela_cheia;
	gboolean apresentacao;
	gboolean previa;          /* -w: repassado ao evince-previewer */
	gboolean apagar_temp;
	char    *config_impressao;
	gboolean versao;
} NvPedido;

/* argv inclui o nome do programa. Caminhos relativos valem a partir de cwd. */
NvPedido *nv_argumentos_ler     (const char * const *argv, const char *cwd, GError **erro);
void      nv_pedido_liberar     (NvPedido *pedido);

G_DEFINE_AUTOPTR_CLEANUP_FUNC (NvPedido, nv_pedido_liberar)

G_END_DECLS
