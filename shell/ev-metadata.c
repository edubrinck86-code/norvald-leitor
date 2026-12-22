/* ev-metadata.c
 *  Norvald Leitor: alterado em 21/12/2026: armazenamento próprio (nv-guarda) no lugar do gvfs-metadata.
 *  this file is part of evince, a gnome document viewer
 *
 * Copyright (C) 2009 Carlos Garcia Campos  <carlosgc@gnome.org>
 *
 * Evince is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * Evince is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#include <gio/gio.h>
#include <string.h>

#include "ev-metadata.h"
#include "ev-file-helpers.h"
#include "nv-guarda.h"

struct _EvMetadata {
	GObject base;

	char       *uri;     /* NULL = arquivo temporário: nada vai para o disco */
	GHashTable *items;
	guint       save_id; /* junta várias mudanças (rolar páginas) numa gravação só */
};

struct _EvMetadataClass {
	GObjectClass base_class;
};

G_DEFINE_TYPE (EvMetadata, ev_metadata, G_TYPE_OBJECT)

static void
ev_metadata_flush (EvMetadata *metadata)
{
	g_autoptr(GError) error = NULL;

	g_clear_handle_id (&metadata->save_id, g_source_remove);
	if (metadata->uri && !nv_guarda_gravar (NULL, metadata->uri, metadata->items, &error))
		g_warning ("%s", error->message);
}

static gboolean
ev_metadata_save_timeout (gpointer data)
{
	EvMetadata *metadata = data;

	metadata->save_id = 0;
	ev_metadata_flush (metadata);
	return G_SOURCE_REMOVE;
}

static void
ev_metadata_finalize (GObject *object)
{
	EvMetadata *metadata = EV_METADATA (object);

	if (metadata->save_id)
		ev_metadata_flush (metadata);
	g_clear_pointer (&metadata->items, g_hash_table_destroy);
	g_clear_pointer (&metadata->uri, g_free);

	G_OBJECT_CLASS (ev_metadata_parent_class)->finalize (object);
}

static void
ev_metadata_init (EvMetadata *metadata)
{
}

static void
ev_metadata_class_init (EvMetadataClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	gobject_class->finalize = ev_metadata_finalize;
}

EvMetadata *
ev_metadata_new (GFile *file)
{
	EvMetadata *metadata;

	g_return_val_if_fail (G_IS_FILE (file), NULL);

	metadata = EV_METADATA (g_object_new (EV_TYPE_METADATA, NULL));
	if (!ev_file_is_temp (file)) {
		metadata->uri = g_file_get_uri (file);
		metadata->items = nv_guarda_ler (NULL, metadata->uri);
	} else {
		metadata->items = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);
	}

	return metadata;
}

gboolean
ev_metadata_is_empty (EvMetadata *metadata)
{
	return g_hash_table_size (metadata->items) == 0;
}

gboolean
ev_metadata_get_string (EvMetadata  *metadata,
			const gchar *key,
			gchar     **value)
{
	gchar *v;

	v = g_hash_table_lookup (metadata->items, key);
	if (!v)
		return FALSE;

	*value = v;
	return TRUE;
}

gboolean
ev_metadata_set_string (EvMetadata  *metadata,
			const gchar *key,
			const gchar *value)
{
	if (g_strcmp0 (g_hash_table_lookup (metadata->items, key), value) == 0)
		return TRUE;

	if (value)
		g_hash_table_insert (metadata->items, g_strdup (key), g_strdup (value));
	else
		g_hash_table_remove (metadata->items, key);

	if (metadata->uri && !metadata->save_id)
		metadata->save_id = g_timeout_add (700, ev_metadata_save_timeout, metadata);

	return TRUE;
}

gboolean
ev_metadata_get_int (EvMetadata  *metadata,
		     const gchar *key,
		     gint        *value)
{
	gchar *string_value;
	gchar *endptr;
	gint   int_value;

	if (!ev_metadata_get_string (metadata, key, &string_value))
		return FALSE;

	int_value = g_ascii_strtoull (string_value, &endptr, 0);
	if (int_value == 0 && string_value == endptr)
		return FALSE;

	*value = int_value;
	return TRUE;
}

gboolean
ev_metadata_set_int (EvMetadata  *metadata,
		     const gchar *key,
		     gint         value)
{
	gchar string_value[32];

	g_snprintf (string_value, sizeof (string_value), "%d", value);

	return ev_metadata_set_string (metadata, key, string_value);
}

gboolean
ev_metadata_get_double (EvMetadata  *metadata,
			const gchar *key,
			gdouble     *value)
{
	gchar  *string_value;
	gchar  *endptr;
	gdouble double_value;

	if (!ev_metadata_get_string (metadata, key, &string_value))
		return FALSE;

	double_value = g_ascii_strtod (string_value, &endptr);
	if (double_value == 0. && string_value == endptr)
		return FALSE;

	*value = double_value;
	return TRUE;
}

gboolean
ev_metadata_set_double (EvMetadata  *metadata,
			const gchar *key,
			gdouble      value)
{
	gchar string_value[G_ASCII_DTOSTR_BUF_SIZE];

	g_ascii_dtostr (string_value, G_ASCII_DTOSTR_BUF_SIZE, value);

	return ev_metadata_set_string (metadata, key, string_value);
}

gboolean
ev_metadata_get_boolean (EvMetadata  *metadata,
			 const gchar *key,
			 gboolean    *value)
{
	gint int_value;

	if (!ev_metadata_get_int (metadata, key, &int_value))
		return FALSE;

	*value = int_value;
	return TRUE;
}

gboolean
ev_metadata_set_boolean (EvMetadata  *metadata,
			 const gchar *key,
			 gboolean     value)
{
	return ev_metadata_set_string (metadata, key, value ? "1" : "0");
}

gboolean
ev_metadata_has_key (EvMetadata  *metadata,
                     const gchar *key)
{
        return g_hash_table_lookup (metadata->items, key) != NULL;
}

gboolean
ev_is_metadata_supported_for_file (GFile *file)
{
	/* a memória é nossa: vale para qualquer arquivo que não seja temporário */
	return !ev_file_is_temp (file);
}
