/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include <gio/gio.h>

G_BEGIN_DECLS

/* Quem sabe que pasta é cada trabalho é o motor. O Leitor pergunta pela porta de serviço e não lê o banco. */

/* GET no motor local; o corpo de uma resposta 200 */
char *nv_motor_get        (const char *alvo, GError **erro);
/* nome do trabalho -> pasta raiz (GET /trabalhos em 127.0.0.1:8794; NORVALD_PORTA muda) */
char *nv_trabalho_raiz    (const char *trabalho, GError **erro);
/* caminho real do arquivo, recusando o que sair da raiz (.., absoluto, link simbólico para fora) */
char *nv_trabalho_arquivo (const char *raiz, const char *caminho, GError **erro);
/* os 16 primeiros hex do sha256 do arquivo conferem com a versão citada? */
gboolean nv_trabalho_versao_confere (const char *arquivo, const char *versao);

G_END_DECLS
