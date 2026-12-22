/* Norvald Leitor, 21/12/2026. GPL-2.0-or-later (ver COPYING). */
#include "nv-motor.h"

GtkWidget *
nv_motor_painel_novo (void)
{
	GtkWidget *caixa = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
	GtkWidget *titulo = gtk_label_new ("Motor");

	gtk_style_context_add_class (gtk_widget_get_style_context (caixa), "nv-motor");
	gtk_widget_set_size_request (caixa, 280, -1);
	gtk_widget_set_halign (caixa, GTK_ALIGN_END);
	gtk_label_set_xalign (GTK_LABEL (titulo), 0.0);
	gtk_box_pack_start (GTK_BOX (caixa), titulo, FALSE, FALSE, 0);
	gtk_widget_show (titulo);
	/* escondido por padrão: só aparece quando houver motor ligado */
	gtk_widget_set_no_show_all (caixa, TRUE);

	return caixa;
}

void
nv_motor_consultar (GtkWidget *painel, const char *uri, int pagina_fisica)
{
	/* de propósito sem implementação: o Leitor ainda não fala com o motor */
	(void) painel;
	(void) uri;
	(void) pagina_fisica;
}
