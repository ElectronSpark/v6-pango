/* Pango
 * break-cjk.c:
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

#include "glib-object.h"
#include "glib.h"
#include "glibconfig.h"
#include "pango-break.h"
#include "pango-dict.h"
#include "pango-item.h"

static PangoMappedDict *cj_dict = NULL;

static void
ensure_cj_dict (void)
{
  static gsize init = 0;

  if (g_once_init_enter (&init))
    {
      const gchar *dict_path;

      dict_path = g_getenv ("PANGO_CJ_DICT");
      if (!dict_path)
        dict_path = PANGO_DATADIR G_DIR_SEPARATOR_S "pango" G_DIR_SEPARATOR_S "cjdict.pangodict";

      cj_dict = pango_mapped_dict_new (dict_path);

      if (!cj_dict)
        g_info ("cjdict not loaded");

      g_once_init_leave (&init, 1);
    }
}

/**
 * Dynamic-programming word segmentation using the trie dictionary.
 *
 * We minimise the total word-frequency cost over all possible
 * segmentations.  dp[i] stores the lowest cost achievable for
 * the first i characters; from[i] records the start of the last
 * word in that optimal segmentation so we can backtrack.
 *
 * Characters not covered by any dictionary word are consumed
 * one at a time with a high penalty cost (single-character fallback).
 */

#define STACK_BUF_SIZE 512
#define SINGLE_CHAR_PENALTY 256

static gboolean
is_katakana (gunichar ch)
{
  return (ch >= 0x30A0 && ch <= 0x30FF) || (ch >= 0x31F0 && ch <= 0x31FF)
         || (ch >= 0xFF65 && ch <= 0xFF9F);
}

/**
 * DP transition for one starting position.
 *
 * dp and from are offset so that dp[0] / from[0] refer to the
 * current character position in the caller's outer loop.
 * @start is the absolute character index of dp[0], used to
 * store absolute back-pointers in @from.
 */
static void
break_cjk_dp_transition (const char *text,
                         int len,
                         int n_chars,
                         int start,
                         gint32 *dp,
                         int *from,
                         PangoTrieVisitor *visitor)
{
  const char *p;
  const char *cursor;
  gsize offset;
  int i;
  gint32 freq;

  if (dp[0] == G_MAXINT32)
    return;

  /* Single-character fallback with penalty */
  if (n_chars > 0 && dp[0] + SINGLE_CHAR_PENALTY < dp[1])
    {
      dp[1] = dp[0] + SINGLE_CHAR_PENALTY;
      from[1] = start;
    }

  /* Consecutive digits or katakana: treat the whole run as one word */
  {
    gunichar ch = g_utf8_get_char (text);
    gboolean is_digit_run = g_unichar_isdigit (ch);
    gboolean is_kata_run = is_katakana (ch);

    if (is_digit_run || is_kata_run)
      {
        const char *q = g_utf8_next_char (text);
        int run = 1;

        while (q < text + len)
          {
            ch = g_utf8_get_char (q);
            if (is_digit_run ? !g_unichar_isdigit (ch) : !is_katakana (ch))
              break;
            run++;
            q = g_utf8_next_char (q);
          }
        if (run > 1 && run <= n_chars && dp[0] + SINGLE_CHAR_PENALTY < dp[run])
          {
            dp[run] = dp[0] + SINGLE_CHAR_PENALTY;
            from[run] = start;
          }
      }
  }

  /* Try every dictionary word starting here */
  pango_trie_visitor_reset (visitor);

  p = text;
  cursor = text;
  i = 0;
  while (cursor < text + len)
    {
      offset = pango_trie_visitor_advance (visitor, cursor, text + len - cursor);
      if (offset == 0)
        break;

      cursor += offset;

      /* Advance p to catch up with cursor, counting characters */
      while (p < cursor)
        {
          i++;
          p = g_utf8_next_char (p);
        }

      /* cursor may land mid-character; only check at exact boundaries */
      if (p != cursor)
        continue;

      freq = pango_trie_visitor_get_frequency (visitor);
      if (freq > 0 && i <= n_chars)
        {
          gint32 cost = dp[0] + freq;
          if (cost < dp[i])
            {
              dp[i] = cost;
              from[i] = start;
            }
        }
    }
}

static void
break_cjk (const char *text,
           int len,
           const PangoAnalysis *analysis G_GNUC_UNUSED,
           PangoLogAttr *attrs,
           int attrs_len)
{
  PangoTrieVisitor *visitor;
  gint32 *dp;
  int *from;
  int n_chars;
  int i;
  const char *p;

  ensure_cj_dict ();
  if (!cj_dict)
    return;
  visitor = pango_mapped_dict_get_visitor (cj_dict);
  if (!visitor)
    return;

  n_chars = attrs_len - 1;
  if (n_chars <= 0)
    {
      g_object_unref (visitor);
      return;
    }

  dp = g_new (gint32, n_chars + 1);
  from = g_new (int, n_chars + 1);

  /* Initialise DP */
  dp[0] = 0;
  from[0] = 0;
  for (i = 1; i <= n_chars; i++)
    {
      dp[i] = G_MAXINT32;
      from[i] = i - 1;
    }

  /* Fill DP table: advance text pointer alongside the char index */
  for (i = 0, p = text; i < n_chars; i++)
    {
      break_cjk_dp_transition (p, text + len - p, n_chars - i, i, dp + i, from + i, visitor);
      p = g_utf8_next_char (p);
    }

  /* Backtrack to mark word boundaries */
  i = n_chars;
  while (i > 0)
    {
      int word_start = from[i];

      if (word_start < attrs_len)
        attrs[word_start].is_word_start = TRUE;
      if (i < attrs_len)
        attrs[i].is_word_end = TRUE;

      i = word_start;
    }

  g_object_unref (visitor);
  g_free (dp);
  g_free (from);
}

#undef STACK_BUF_SIZE
