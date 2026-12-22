/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#pragma once
#include <gtk/gtk.h>

G_BEGIN_DECLS

/* Lugar reservado do painel do motor. Toda conversa com o motor passa por aqui; hoje nada é chamado. */
GtkWidget *nv_motor_painel_novo (void);
void       nv_motor_consultar   (GtkWidget *painel, const char *uri, int pagina_fisica);

G_END_DECLS
