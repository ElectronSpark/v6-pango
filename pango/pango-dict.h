/* Pango
 * pango-dict.h:
 *
 * Copyright (C) 2026 LIU Xinyu <contact@lxy.cc>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.	 See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301 USA
 */

#ifndef PANGO_DICT_H
#define PANGO_DICT_H

#include <glib-object.h>

G_DECLARE_FINAL_TYPE (PangoMappedDict, pango_mapped_dict, PANGO, MAPPED_DICT, GObject);

G_DECLARE_FINAL_TYPE (PangoTrieVisitor, pango_trie_visitor, PANGO, TRIE_VISITOR, GObject);

/**
 * Loads a dictionary from given path.
 */
PangoMappedDict *pango_mapped_dict_new (const gchar *filename);
PangoMappedDict *pango_mapped_dict_ref (PangoMappedDict *dict);
void pango_mapped_dict_unref (PangoMappedDict *dict);
/**
 * Gets the root trie node of a dict.
 *
 * Note that this function may fail. If it does, it returns NULL.
 */
PangoTrieVisitor *pango_mapped_dict_get_visitor (PangoMappedDict *dict);

gsize pango_trie_visitor_advance (PangoTrieVisitor *visitor, const gchar *str, gsize len);
/**
 * Gets the frequency value of the current node.
 *
 * If it is not a leaf node, 0 is returned.
 */
guint8 pango_trie_visitor_get_frequency (PangoTrieVisitor *visitor);
void pango_trie_visitor_reset (PangoTrieVisitor *visitor);

#endif
