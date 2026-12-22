/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include <glib.h>

G_BEGIN_DECLS

/* O link de citação do contrato v1 do motor (norvald-distro, motor/docs/CONTRATO-v1.md):
 *   norvald://<trabalho>/<caminho no trabalho>#<página>:<ordem>?v=<versão>&t=<trecho>
 * ?v e t vêm DEPOIS do #: um parser genérico de URI poria tudo no fragmento, por isso este é feito à mão. */
typedef struct {
	char *texto;     /* o link como veio (vai para o motor procurar arquivo movido) */
	char *trabalho;  /* nome, não pasta */
	char *caminho;   /* relativo ao trabalho */
	int   pagina;    /* física, base 1; 0 = documento sem página */
	int   ordem;     /* bloco na página; o Leitor não usa */
	char *versao;    /* 16 hex do sha256 do arquivo; NULL = não veio */
	char *trecho;    /* NULL = não veio */
} NvUri;

gboolean nv_uri_e_norvald (const char *texto);
NvUri   *nv_uri_ler       (const char *texto, GError **erro);
void     nv_uri_liberar   (NvUri *uri);

G_DEFINE_AUTOPTR_CLEANUP_FUNC (NvUri, nv_uri_liberar)

G_END_DECLS
