/* Pango
 * pango-dict.c:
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

#include "pango-dict.h"
#include <string.h>

#define PANGO_DICT_FILE_HEADER_LEN 16u
#define PANGO_TRIE_NODE_HEADER_LEN 3u
#define PANGO_TRIE_CHILD_LEN 4u

typedef struct _PangoDictFileHeader
{
  guint8 magic[9];
  guint8 version[3];
  guint32 payload_length;
} PangoDictFileHeader;

struct _PangoMappedDict
{
  GObject parent_instance;
  GMappedFile *dict_file;
  PangoDictFileHeader header;
  const guint8 *payload;
};
G_DEFINE_TYPE (PangoMappedDict, pango_mapped_dict, G_TYPE_OBJECT);

typedef struct _TrieChildrenView
{
  gsize length;
  const guint8 *data;
} TrieChildrenView;

typedef struct _PangoTrieNode
{
  guint8 key_len;
  guint8 frequency;
  gchar *key;
  TrieChildrenView children;
} PangoTrieNode;

struct _PangoTrieVisitor
{
  GObject parent_instance;
  PangoMappedDict *dict;
  PangoTrieNode node;
};
G_DEFINE_TYPE (PangoTrieVisitor, pango_trie_visitor, G_TYPE_OBJECT);

static gboolean
pango_dict_file_header_is_valid (const PangoDictFileHeader *header)
{
  static const gchar *MAGIC = "PANGODICT";
  static const guint8 VERSION[3] = { 0, 0, 1 };

  return memcmp (MAGIC, header->magic, 9) == 0 && memcmp (VERSION, header->version, 3) == 0;
}

PangoMappedDict *
pango_mapped_dict_new (const gchar *filename)
{
  GMappedFile *dict_file;
  GError *error = NULL;
  gsize file_len;
  PangoDictFileHeader header;
  const guint8 *contents;
  PangoMappedDict *dict;

  g_return_val_if_fail (filename != NULL, NULL);

  dict_file = g_mapped_file_new (filename, FALSE, &error);
  if (!dict_file)
    {
      g_warning ("Cannot open dict file %s: %s\n", filename, error->message);
      g_error_free (error);
      return NULL;
    }

  file_len = g_mapped_file_get_length (dict_file);
  if (file_len < PANGO_DICT_FILE_HEADER_LEN)
    {
      g_warning ("Cannot open dict file %s: file corrupted", filename);
      g_mapped_file_unref (dict_file);
      return NULL;
    }

  contents = (const guint8 *)g_mapped_file_get_contents (dict_file);

  /* Read the header */
  memcpy (&header.magic, contents, 9);
  memcpy (&header.version, contents + 9, 3);
  memcpy (&header.payload_length, contents + 12, 4);
  header.payload_length = GUINT32_FROM_BE (header.payload_length);

  if (!pango_dict_file_header_is_valid (&header)
      || header.payload_length != file_len - PANGO_DICT_FILE_HEADER_LEN)
    {
      g_warning ("Cannot open dict file %s: file corrupted", filename);
      g_mapped_file_unref (dict_file);
      return NULL;
    }

  dict = g_object_new (pango_mapped_dict_get_type (), NULL);
  dict->dict_file = dict_file;
  memcpy (&dict->header, &header, sizeof (header));
  dict->payload = contents + PANGO_DICT_FILE_HEADER_LEN;
  return dict;
}

PangoMappedDict *
pango_mapped_dict_ref (PangoMappedDict *dict)
{
  g_return_val_if_fail (dict != NULL, NULL);
  return PANGO_MAPPED_DICT (g_object_ref (G_OBJECT (dict)));
}

void
pango_mapped_dict_unref (PangoMappedDict *dict)
{
  g_return_if_fail (dict != NULL);
  g_object_unref (G_OBJECT (dict));
}

static gboolean
check_trie_node_fits (gsize space, guint8 key_len, guint8 num_children)
{
  if (space < PANGO_TRIE_NODE_HEADER_LEN)
    {
      return FALSE;
    }
  space -= PANGO_TRIE_NODE_HEADER_LEN;
  if (space < key_len)
    {
      return FALSE;
    }
  space -= key_len;
  return space / PANGO_TRIE_CHILD_LEN >= num_children;
}

static gboolean
pango_mapped_dict_get_node (PangoTrieNode *node, PangoMappedDict *dict, gsize offset)
{
  gsize payload_length = dict->header.payload_length;
  guint8 key_len;
  guint8 num_children;
  guint8 frequency;
  const guint8 *node_start;

  if (offset >= payload_length || payload_length - offset < PANGO_TRIE_NODE_HEADER_LEN)
    {
      return FALSE;
    }

  node_start = dict->payload + offset;
  key_len = node_start[0];
  num_children = node_start[1];
  frequency = node_start[2];

  if (!check_trie_node_fits (payload_length - offset, key_len, num_children))
    {
      return FALSE;
    }

  node->key_len = key_len;
  node->frequency = frequency;
  node->key = (gchar *)node_start + 3;
  node->children.length = num_children;
  node->children.data = node_start + 3 + key_len;
  return TRUE;
}

PangoTrieVisitor *
pango_mapped_dict_get_visitor (PangoMappedDict *dict)
{
  PangoTrieNode node;
  PangoTrieVisitor *visitor;

  g_return_val_if_fail (dict != NULL, NULL);

  if (!pango_mapped_dict_get_node (&node, dict, 0))
    {
      return NULL;
    }
  visitor = g_object_new (pango_trie_visitor_get_type (), NULL);
  visitor->dict = pango_mapped_dict_ref (dict);
  memcpy (&visitor->node, &node, sizeof (node));
  return visitor;
}

/* check index before calling */
static guint8
trie_children_view_get_byte (const TrieChildrenView *children, gsize index)
{
  return children->data[index * 4];
}

/* check index before calling */
static gsize
trie_children_view_get_offset (const TrieChildrenView *children, gsize index)
{
  gsize ret = 0;
  for (gsize i = index * 4 + 1; i < index * 4 + 4; i++)
    {
      ret = (ret << 8) | (gsize)children->data[i];
    }
  return ret;
}

gsize
pango_trie_visitor_advance (PangoTrieVisitor *visitor, const gchar *str, gsize len)
{
  gsize l, r, mid;
  PangoTrieNode next;

  g_return_val_if_fail (visitor != NULL, 0);
  g_return_val_if_fail (str != NULL, 0);

  if (visitor->node.children.length == 0 || len == 0)
    {
      return 0;
    }

  l = 0;
  r = visitor->node.children.length - 1;
  while (l < r)
    {
      mid = (l + r) >> 1;
      if ((guint8)str[0] <= trie_children_view_get_byte (&visitor->node.children, mid))
        {
          r = mid;
        }
      else
        {
          l = mid + 1;
        }
    }
  if ((guint8)str[0] != trie_children_view_get_byte (&visitor->node.children, l))
    {
      return 0;
    }
  if (!pango_mapped_dict_get_node (&next, visitor->dict,
                                   trie_children_view_get_offset (&visitor->node.children, l)))
    {
      return 0;
    }
  if (next.key_len > len - 1 || memcmp (str + 1, next.key, next.key_len) != 0)
    {
      return 0;
    }
  memcpy (&visitor->node, &next, sizeof (next));
  return 1 + next.key_len;
}

guint8
pango_trie_visitor_get_frequency (PangoTrieVisitor *visitor)
{
  g_return_val_if_fail (visitor != NULL, 0);

  return visitor->node.frequency;
}

void
pango_trie_visitor_reset (PangoTrieVisitor *visitor)
{
  g_return_if_fail (visitor != NULL);

  pango_mapped_dict_get_node (&visitor->node, visitor->dict, 0);
}

static void
pango_mapped_dict_finalize (GObject *self)
{
  PangoMappedDict *dict = PANGO_MAPPED_DICT (self);
  g_mapped_file_unref (dict->dict_file);
  G_OBJECT_CLASS (pango_mapped_dict_parent_class)->finalize (self);
}

static void
pango_mapped_dict_class_init (PangoMappedDictClass *klass)
{
  GObjectClass *parent_class = G_OBJECT_CLASS (klass);
  parent_class->finalize = pango_mapped_dict_finalize;
}

static void
pango_mapped_dict_init (PangoMappedDict *self)
{
  (void)self;
}

static void
pango_trie_visitor_finalize (GObject *self)
{
  PangoTrieVisitor *visitor = PANGO_TRIE_VISITOR (self);
  pango_mapped_dict_unref (visitor->dict);
  G_OBJECT_CLASS (pango_trie_visitor_parent_class)->finalize (self);
}

static void
pango_trie_visitor_class_init (PangoTrieVisitorClass *klass)
{
  GObjectClass *parent_class = G_OBJECT_CLASS (klass);
  parent_class->finalize = pango_trie_visitor_finalize;
}

static void
pango_trie_visitor_init (PangoTrieVisitor *self)
{
  (void)self;
}
