/* Norvald Leitor, 22/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include <gio/gio.h>

G_BEGIN_DECLS

/* As respostas do motor (contrato v1, porta de serviço), sem janela. */

typedef enum { NV_CITA, NV_CITADO_EM, NV_MESMOS_DADOS, NV_GRUPOS } NvGrupo;

typedef struct {
	NvGrupo grupo;
	char   *nome;     /* nome do outro documento */
	char   *detalhe;  /* o dado que liga ("pedido 12/2020") ou as páginas citadas; pode ser "" */
	char   *link;     /* norvald:// do lugar da evidência; NULL = sem lugar para abrir */
} NvLigacao;

/* corpo do GET /ligacoes, em ordem de grupo; NULL = fora de trabalho ou resposta que não se entende */
GPtrArray *nv_ligacoes_ler       (const char *json);
/* GET /ligacoes?caminho=; NULL = motor desligado, antigo (404) ou arquivo fora de trabalho */
GPtrArray *nv_ligacoes_consultar (const char *caminho);
/* GET /abrir?link=: onde o arquivo movido está agora, só se for dentro da raiz. NULL = não achou */
char      *nv_motor_procurar     (const char *link, const char *raiz, int *pagina);

G_END_DECLS
