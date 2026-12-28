// "Mostrar na pasta" de outros programas (Firefox, Telegram...): org.freedesktop.FileManager1 abre o nosso gerenciador.
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bar.h"

#define F_NAME "org.freedesktop.FileManager1"
static int m_show(sd_bus_message *m, void *d, sd_bus_error *e) {
	const char *how = !strcmp(sd_bus_message_get_member(m), "ShowFolders") ? "" : !strcmp(sd_bus_message_get_member(m), "ShowItems") ? "--select " : "--props ", *u;
	GString *s = g_string_new("exec w31-fileman ");
	int n = 0, r = sd_bus_message_enter_container(m, 'a', "s");
	g_string_append(s, how);
	while (r >= 0 && n < 20 && (r = sd_bus_message_read(m, "s", &u)) > 0) if (strstr(u, ":/")) { char *q = g_shell_quote(u); g_string_append_printf(s, "%s ", q); g_free(q); n++; } // vem de fora: sempre entre aspas
	if (n) spawn(s->str);
	g_string_free(s, TRUE);
	return r < 0 ? r : sd_bus_reply_method_return(m, "");
}
static const sd_bus_vtable vt[] = {
	SD_BUS_VTABLE_START(0),
	SD_BUS_METHOD("ShowFolders", "ass", "", m_show, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("ShowItems", "ass", "", m_show, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("ShowItemProperties", "ass", "", m_show, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_VTABLE_END
};
void files_init(void) {
	sd_bus_add_object_vtable(bus, NULL, "/org/freedesktop/FileManager1", F_NAME, vt, NULL);
	int r = sd_bus_request_name(bus, F_NAME, SD_BUS_NAME_REPLACE_EXISTING | SD_BUS_NAME_QUEUE);
	if (r < 0) fprintf(stderr, "w31-bar: FileManager1: %s\n", strerror(-r));
}
