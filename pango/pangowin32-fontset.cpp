/*
 * Copyright (C) 2025 Luca Bacci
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
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 59 Temple Place - Suite 330,
 * Boston, MA 02111-1307, USA.
 */

#include "config.h"

#include "pango.h"
#include "pangowin32-private.h"
#include "pangowin32-utils.h"

#include <dwrite_2.h>

#include <algorithm>
#include <limits>

class PangoDWriteTextAnalysisSource final
 : public IDWriteTextAnalysisSource1
{
public:
  PangoDWriteTextAnalysisSource (const WCHAR *text,
                                 UINT32       text_length,
                                 const WCHAR *locale_name) noexcept;

  ~PangoDWriteTextAnalysisSource () noexcept;

  PangoDWriteTextAnalysisSource (const PangoDWriteTextAnalysisSource&) = delete;
  PangoDWriteTextAnalysisSource& operator= (const PangoDWriteTextAnalysisSource&) = delete;

  IFACEMETHOD  (QueryInterface)        (REFIID        riid,
                                        void        **ppvObject) noexcept override;
  IFACEMETHOD_ (ULONG, AddRef)         ()                        noexcept override;
  IFACEMETHOD_ (ULONG, Release)        ()                        noexcept override;

  IFACEMETHOD  (GetTextAtPosition)     (UINT32        position,
                                        const WCHAR **text,
                                        UINT32       *text_len)  noexcept override;

  IFACEMETHOD  (GetTextBeforePosition) (UINT32        position,
                                        const WCHAR **text,
                                        UINT32       *text_len)  noexcept override;

  IFACEMETHOD_ (DWRITE_READING_DIRECTION,
                GetParagraphReadingDirection)()                  noexcept override;

  IFACEMETHOD  (GetLocaleName)         (UINT32 position,
                                        UINT32 *text_len,
                                        const WCHAR **locale)    noexcept override;

  IFACEMETHOD  (GetNumberSubstitution) (UINT32                      position,
                                        UINT32                     *text_len,
                                        IDWriteNumberSubstitution **substitution)
                                                                 noexcept override;

  IFACEMETHOD  (GetVerticalGlyphOrientation) (UINT32                             pos,
                                              UINT32                            *length,
                                              DWRITE_VERTICAL_GLYPH_ORIENTATION *orientation,
                                              UINT8                             *bidi_level)
                                                                 noexcept override;

private:
  bool
  resolve_all_text_after_position (UINT32  position,
                                   UINT32 *text_len) noexcept;

  bool
  resolve_all_text_before_position (UINT32  position,
                                    UINT32 *text_len) noexcept;

  void
  public_method_check () noexcept;

private:
  const WCHAR *m_text;
  UINT32       m_text_length;

  const WCHAR *m_locale_name;

  // Tracks external references (everything but the owner)
  // Used only for debugging purposes
  ULONG        m_external_references;

  DWORD        m_thread_id;
#ifdef G_DEBUG
  static constexpr MAGIC = 0x12345678;
  UINT32       m_magic;
#endif
};

PangoDWriteTextAnalysisSource::PangoDWriteTextAnalysisSource (const WCHAR *text,
                                                              UINT32       text_length,
                                                              const WCHAR *locale_name)
                                                              noexcept
 : m_text (text)
 , m_text_length (text_length)
 , m_locale_name (locale_name)
 , m_external_references (0)
 , m_thread_id (GetCurrentThreadId ())
#ifdef G_DEBUG
 , m_magic (MAGIC)
#endif
{
}

PangoDWriteTextAnalysisSource::~PangoDWriteTextAnalysisSource () noexcept
{
  g_assert (m_external_references == 0);
#ifdef G_DEBUG
  m_magic = 0;
#endif
}

bool
PangoDWriteTextAnalysisSource::resolve_all_text_after_position (UINT32  position,
                                                                UINT32 *text_length) noexcept
{
  if (position > m_text_length)
    {
      *text_length = 0;
      return false;
    }
  else
    {
      *text_length = m_text_length - position;
      return true;
    }
}

bool
PangoDWriteTextAnalysisSource::resolve_all_text_before_position (UINT32  position,
                                                                 UINT32 *text_length) noexcept
{
  if (position == 0 || position > m_text_length)
    {
      *text_length = 0;
      return false;
    }
  else
    {
      *text_length = position;
      return true;
    }
}

void
PangoDWriteTextAnalysisSource::public_method_check () noexcept
{
  g_assert (GetCurrentThreadId () == m_thread_id);
#ifdef G_DEBUG
  g_assert (m_magic == MAGIC);
#endif
}

IFACEMETHODIMP
PangoDWriteTextAnalysisSource::QueryInterface (REFIID   riid,
                                               void   **ppvObject) noexcept
{
  public_method_check ();

  if (!ppvObject)
    return E_POINTER;

  if (riid == IID_IUnknown ||
      riid == IID_IDWriteTextAnalysisSource ||
      riid == IID_IDWriteTextAnalysisSource1)
    {
      AddRef ();
      *ppvObject = this;
      return S_OK;
    }

  *ppvObject = nullptr;
  return E_NOINTERFACE;
}

IFACEMETHODIMP_ (ULONG)
PangoDWriteTextAnalysisSource::AddRef () noexcept
{
  public_method_check ();

  constexpr auto REF_COUNT_MAX = std::numeric_limits<decltype(m_external_references)>::max() - 1;

  if (m_external_references < REF_COUNT_MAX)
    m_external_references++;

  return m_external_references + 1;
}

IFACEMETHODIMP_ (ULONG)
PangoDWriteTextAnalysisSource::Release () noexcept
{
  public_method_check ();

  if (m_external_references > 0)
    m_external_references--;

  return m_external_references + 1;
}

IFACEMETHODIMP
PangoDWriteTextAnalysisSource::GetTextAtPosition (UINT32        position,
                                                  const WCHAR **text,
                                                  UINT32       *text_length)
                                                  noexcept
{
  public_method_check ();

  bool check = resolve_all_text_after_position (position, text_length);
  *text = check ? &m_text[position] : nullptr;

  return S_OK;
}

IFACEMETHODIMP
PangoDWriteTextAnalysisSource::GetTextBeforePosition (UINT32        position,
                                                      const WCHAR **text,
                                                      UINT32       *text_length)
                                                      noexcept
{
  public_method_check ();

  bool check = resolve_all_text_before_position (position, text_length);
  *text = check ? m_text : nullptr;

  return S_OK;
}

IFACEMETHODIMP_ (DWRITE_READING_DIRECTION)
PangoDWriteTextAnalysisSource::GetParagraphReadingDirection () noexcept
{
  public_method_check ();

  return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT;
}

IFACEMETHODIMP
PangoDWriteTextAnalysisSource::GetLocaleName (UINT32        position,
                                              UINT32       *text_length,
                                              const WCHAR **locale)
                                              noexcept
{
  public_method_check ();

  resolve_all_text_after_position (position, text_length);
  *locale = m_locale_name;

  return S_OK;
}

IFACEMETHODIMP
PangoDWriteTextAnalysisSource::GetNumberSubstitution (UINT32                      position,
                                                      UINT32                     *text_length,
                                                      IDWriteNumberSubstitution **dwrite_number_substitution)
                                                      noexcept
{
  public_method_check ();

  resolve_all_text_after_position (position, text_length);
  // TODO: can we return nullptr?
  *dwrite_number_substitution = nullptr;

  return S_OK;
}

IFACEMETHODIMP
PangoDWriteTextAnalysisSource::GetVerticalGlyphOrientation (UINT32                             position,
                                                            UINT32                            *text_length,
                                                            DWRITE_VERTICAL_GLYPH_ORIENTATION *orientation,
                                                            UINT8                             *bidi_level)
                                                            noexcept
{
  public_method_check ();

  resolve_all_text_after_position (position, text_length);
  *orientation = DWRITE_VERTICAL_GLYPH_ORIENTATION_DEFAULT;
  *bidi_level = 0;

  return S_OK;
}

typedef struct _PangoWin32Fontset
{
  PangoFontset parent_instance;

  PangoWin32FontMap *fontmap_win32;  /* (holds a ref) */

  PangoContext *context;
  PangoLanguage *language;
  wchar_t *locale_name; // TODO: make const and cache values?

  PangoFontDescription *description;
  wchar_t *family_name;
  // used if variations are supported:
  // TODO: add support
  DWRITE_FONT_AXIS_VALUE *axis_values;
  UINT32 axis_values_count;
  // used if variations are not supported:
  int dwrite_weight;
  DWRITE_FONT_STYLE dwrite_style;
  DWRITE_FONT_STRETCH dwrite_stretch;

  PangoFont *main_font;
  GPtrArray *fallback_list;  /* (PangoFont) */

  /* Maps IDWriteFonts (or IDWriteFontFace5) to PangoFonts */
  GHashTable *mapped_fonts_table;
} PangoWin32Fontset;

typedef PangoFontsetClass PangoWin32FontsetClass;

// TODO: move to public header? also move pango_win32_fontset_new to private header

#define PANGO_WIN32_TYPE_FONTSET           (pango_win32_fontset_get_type ())
#define PANGO_WIN32_FONTSET(object)        (G_TYPE_CHECK_INSTANCE_CAST ((object), PANGO_WIN32_TYPE_FONTSET, PangoWin32Fontset))
#define PANGO_WIN32_IS_FONTSET(object)     (G_TYPE_CHECK_INSTANCE_TYPE ((object), PANGO_WIN32_TYPE_FONTSET))

G_DEFINE_TYPE (PangoWin32Fontset, pango_win32_fontset, PANGO_TYPE_FONTSET)



static PangoFont *
pango_win32_fontset_get_font_for_string_utf16 (PangoWin32Fontset *fontset_win32,
                                               const wchar_t     *utf16,
                                               size_t            *length)
{
  PangoFont *font;
  HRESULT hr;

  PangoDWriteTextAnalysisSource provider(utf16, *length, fontset_win32->locale_name);

  PangoWin32FontMap *fontmap_win32 = fontset_win32->fontmap_win32;
  IDWriteFontCollection *dwrite_font_collection = fontmap_win32->dwrite_font_collection;
  IDWriteFontFallback *dwrite_font_fallback = fontmap_win32->dwrite_font_fallback;
  IDWriteFontFallback1 *dwrite_font_fallback1 = fontmap_win32->dwrite_font_fallback1;

  UINT32 length_local = std::min (*length, static_cast<size_t>(UINT32_MAX / 4));
  g_assert_true (length_local > 0);

  // Do not end in the middle of a surrogate sequence
  if (IS_LOW_SURROGATE (utf16[length_local - 1]))
    {
      if (length_local == 1)
        return nullptr;
      length_local--;
    }

  // TODO: is dwrite_font_collection needed?
  if (dwrite_font_fallback1)
    {
      IDWriteFontFace5 *dwrite_font_face5 = nullptr;
      FLOAT scale = 1.0;

      // TODO: add variations
      hr = dwrite_font_fallback1->MapCharacters (&provider, 0,
                                                 *length,
                                                 dwrite_font_collection,
                                                 fontset_win32->family_name,
                                                 fontset_win32->axis_values,
                                                 fontset_win32->axis_values_count,
                                                 &length_local,
                                                 &scale,
                                                 &dwrite_font_face5);
      if (FAILED (hr)/* && hr != DWRITE_E_TODO*/)
        {
          HR_LOG (hr, "%s::%s", "IDWriteFontFallback1", "MapCharacters");
          return nullptr;
        }

      g_assert (length_local > 0);
      *length = length_local;

      if (!dwrite_font_face5)
        return nullptr;

      font = (PangoFont*) g_hash_table_lookup (fontset_win32->mapped_fonts_table, dwrite_font_face5);
      if (!font)
        {
#if 0
          // TODO: pass context
          font = pango_win32_font_map_load_font_from_dwrite_font_face5 (dwrite_font_face5);
#else
          PangoFontDescription *description_local = pango_win32_font_description_from_dwrite_font_face5 (dwrite_font_face5);
          if (pango_font_description_get_size_is_absolute (fontset_win32->description))
            {
              double size = pango_font_description_get_size (fontset_win32->description);
              pango_font_description_set_absolute_size (description_local, size * scale);
            }
          else
            {
              double size = pango_font_description_get_size (fontset_win32->description);
              pango_font_description_set_size (description_local, size * scale);
            }

          font = pango_font_map_load_font ((PangoFontMap*)fontset_win32->fontmap_win32, fontset_win32->context, description_local);
          pango_font_description_free (description_local);
#endif
          // TODO: can font be NULL?
          g_hash_table_insert (fontset_win32->mapped_fonts_table, dwrite_font_face5, font);
        }
    }
  else
    {
      IDWriteFont *dwrite_font = nullptr;
      FLOAT scale = 1.0;

      hr = dwrite_font_fallback->MapCharacters (&provider, 0,
                                                *length,
                                                dwrite_font_collection,
                                                fontset_win32->family_name,
                                                static_cast<DWRITE_FONT_WEIGHT>
                                                (fontset_win32->dwrite_weight),
                                                fontset_win32->dwrite_style,
                                                fontset_win32->dwrite_stretch,
                                                &length_local,
                                                &dwrite_font,
                                                &scale);
      if (FAILED (hr)/* && hr != DWRITE_E_TODO*/)
        {
          HR_LOG (hr, "%s::%s", "IDWriteFontFallback", "MapCharacters");
          return nullptr;
        }

      g_assert (length_local > 0);
      *length = length_local;

      if (!dwrite_font)
        return nullptr;

      font = (PangoFont*) g_hash_table_lookup (fontset_win32->mapped_fonts_table, dwrite_font);
      if (!font)
        {
#if 0
          // TODO: pass context
          font = pango_win32_font_map_load_font_from_dwrite_font (dwrite_font);
#else
          PangoFontDescription *description_local = pango_win32_font_description_from_dwrite_font (dwrite_font);
          if (pango_font_description_get_size_is_absolute (fontset_win32->description))
            {
              double size = pango_font_description_get_size (fontset_win32->description);
              pango_font_description_set_absolute_size (description_local, size * scale);
            }
          else
            {
              double size = pango_font_description_get_size (fontset_win32->description);
              pango_font_description_set_size (description_local, size * scale);
            }

          font = pango_font_map_load_font ((PangoFontMap*)fontset_win32->fontmap_win32, fontset_win32->context, description_local);
          pango_font_description_free (description_local);
#endif
          // TODO: can font be NULL?
          g_hash_table_insert (fontset_win32->mapped_fonts_table, dwrite_font, font);
        }
    }

  return font;
}

#if 0

static PangoFont *
pango_win32_fontset_get_font_for_string_utf8 (PangoFontset *fontset,
                                              const char   *utf8,
                                              unsigned int *length)
{
  wchar_t utf16[4096];
  unsigned int length_utf16 = 0;

  // TODO: can we assume that utf8 is valid?

  const char *src = utf8;
  const wchar_t *dst = utf16;
  while (iter < end)
    {
      gunichar c = g_utf8_get_char ();

      if (c <= 0xFFFF)
        {
          utf16[0] = (wchar_t) c;
          iter += 1;
        }
      else
        {
          gunichar subtract = c - 0x010000;
          utf16[0] = 0xD800 + ((subtract >> 10) & 0x3FF);
          utf16[1] = 0xDC00 + (subtract & 0x3FF);
          length = 2;
        }

      pos += ;
    }

  // TODO: performance savings?
}

#endif

static PangoFont *
pango_win32_fontset_get_font (PangoFontset *fontset,
                              guint         c)
{
  // TODO: document that it refs the PangoFont?
  PangoWin32Fontset *fontset_win32 = (PangoWin32Fontset*) fontset;
  wchar_t utf16[2];
  size_t length;

  if (c <= 0xFFFF)
    {
      utf16[0] = (wchar_t) c;
      length = 1;
    }
  else
    {
      gunichar subtract = c - 0x010000;
      utf16[0] = 0xD800 + ((subtract >> 10) & 0x3FF);
      utf16[1] = 0xDC00 + (subtract & 0x3FF);
      length = 2;
    }

  // TODO: take a ref
  return pango_win32_fontset_get_font_for_string_utf16 (fontset_win32, utf16, &length);
}

static void
ensure_fallback_list (PangoWin32Fontset *fontset_win32)
{
  if (fontset_win32->fallback_list)
    return;

  fontset_win32->fallback_list = g_ptr_array_new ();

  const char *sample_utf8 = pango_language_get_sample_string (fontset_win32->language);
  // TODO: add context struct to avoid repeated conversions from utf8 to utf16?
  wchar_t *sample_utf16 = (wchar_t*) g_utf8_to_utf16 (sample_utf8, -1, nullptr, nullptr, nullptr);

  g_assert (sample_utf16 != nullptr);

  size_t remaining = wcslen (sample_utf16);
  while (remaining > 0)
    {
      size_t length = remaining;
      PangoFont *font = pango_win32_fontset_get_font_for_string_utf16 (fontset_win32, sample_utf16, &length);

      if (font != nullptr &&
          !g_ptr_array_find (fontset_win32->fallback_list, font, nullptr))
        {
          g_ptr_array_add (fontset_win32->fallback_list, font);
        }

      g_assert (remaining >= length);
      remaining -= length;
    }

  g_free (sample_utf16);
}

static void
pango_win32_fontset_foreach (PangoFontset            *fontset,
                             PangoFontsetForeachFunc  func,
                             gpointer                 data)
{
  PangoWin32Fontset *fontset_win32 = PANGO_WIN32_FONTSET (fontset);

  ensure_fallback_list (fontset_win32);

  if (func (fontset, fontset_win32->main_font, data))
    return;

  for (unsigned int i = 0; i < fontset_win32->fallback_list->len; i++)
    {
      PangoFont *font = (PangoFont*) g_ptr_array_index (fontset_win32->fallback_list, i);

      if (func (fontset, font, data))
        return;
    }
}

static PangoLanguage *
pango_win32_fontset_get_language (PangoFontset  *fontset)
{
  PangoWin32Fontset *fontset_win32 = PANGO_WIN32_FONTSET (fontset);

  return fontset_win32->language;
}

PangoFontset *
pango_win32_fontset_new (PangoWin32FontMap          *fontmap_win32,
                         const PangoFontDescription *description,
                         PangoContext               *context,
                         PangoLanguage              *language)
{
  PangoWin32Fontset *fontset_win32;

  fontset_win32 = (PangoWin32Fontset*) g_object_new (PANGO_WIN32_TYPE_FONTSET, NULL);

  if (!language && context)
    language = pango_context_get_language (context);

  fontset_win32->fontmap_win32 = g_object_ref (fontmap_win32);
  fontset_win32->context = g_object_ref (context);
  fontset_win32->main_font = pango_font_map_load_font ((PangoFontMap*)fontmap_win32, context, description);
  fontset_win32->description = pango_font_description_copy (description);
  // TODO: do family map exactl in DWrite? Better retrieve that from main_font
  // TODO: can utf8 to utf16 conversion fail?
  fontset_win32->family_name = (wchar_t*) g_utf8_to_utf16 (pango_font_description_get_family (description), -1, NULL, NULL, NULL);
  fontset_win32->dwrite_weight = pango_font_description_weight_to_dwrite (description);
  fontset_win32->dwrite_style = pango_font_description_style_to_dwrite (description);
  fontset_win32->dwrite_stretch = pango_font_description_stretch_to_dwrite (description);
  fontset_win32->language = language;
  fontset_win32->locale_name = (wchar_t*) g_utf8_to_utf16 (pango_language_to_string (language), -1, NULL, NULL, NULL);

  constexpr GDestroyNotify com_release = pango_win32_com_release;
  fontset_win32->mapped_fonts_table = g_hash_table_new_full (g_direct_hash,
                                                             g_direct_equal,
                                                             com_release,
                                                             g_object_unref);

#ifdef G_DEBUG
  if (!IsValidLocaleName (fontset_win32->locale_name))
    {
      g_debug ("PangoLanguage %S is not a valid system locale name\n",
               fontset_win32->locale_name);
    }
#endif

  return (PangoFontset*) fontset_win32;
}

static void
pango_win32_fontset_init (PangoWin32Fontset *fontset_win32)
{
}

static void
pango_win32_fontset_dispose (GObject *object)
{
  PangoWin32Fontset *fontset_win32 = PANGO_WIN32_FONTSET (object);

  // if your instance holds some object that has a lifetime
  // longer than the instance, release it at dispose time.
  // Note also that dispose can be called multiple times.
  g_clear_object (&fontset_win32->fontmap_win32);
  g_clear_object (&fontset_win32->context);
  g_clear_object (&fontset_win32->main_font);

  if (fontset_win32->mapped_fonts_table)
    {
      g_hash_table_destroy (fontset_win32->mapped_fonts_table);
      fontset_win32->mapped_fonts_table = nullptr;
    }

  if (fontset_win32->fallback_list)
    {
      g_ptr_array_free (fontset_win32->fallback_list, TRUE);
      fontset_win32->fallback_list = nullptr;
    }

  G_OBJECT_CLASS (pango_win32_fontset_parent_class)->dispose (object);
}

static void
pango_win32_fontset_finalize (GObject *object)
{
  PangoWin32Fontset *fontset_win32 = PANGO_WIN32_FONTSET (object);

  pango_font_description_free (fontset_win32->description);
  g_free (fontset_win32->family_name);
  g_free (fontset_win32->locale_name);

  G_OBJECT_CLASS (pango_win32_fontset_parent_class)->finalize (object);
}

static void
pango_win32_fontset_class_init (PangoWin32FontsetClass *class_)
{
  GObjectClass *object_class = G_OBJECT_CLASS (class_);
  PangoFontsetClass *fontset_class = PANGO_FONTSET_CLASS (class_);

  object_class->dispose = pango_win32_fontset_dispose;
  object_class->finalize = pango_win32_fontset_finalize;

  fontset_class->get_font = pango_win32_fontset_get_font;
  fontset_class->get_language = pango_win32_fontset_get_language;
  fontset_class->foreach = pango_win32_fontset_foreach;
}
