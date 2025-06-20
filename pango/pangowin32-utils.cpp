/*
 * Copyright (C) 2022 Chun-wei Fan
 * Copyright (C) 2022-2025 Luca Bacci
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
#include "pangowin32-utils.h"

#include <dwrite_3.h>

#include <algorithm>

G_BEGIN_DECLS

int
pango_weight_to_dwrite (int pango_weight)
{
  // DirectWrite weight values range from 1 to 999
  // Pango weight values range from 100 to 1000
  constexpr int dwrite_weight_min = 1;
  constexpr int dwrite_weight_max = 999;

  return std::clamp (pango_weight, dwrite_weight_min, dwrite_weight_max);
}

int
pango_font_description_weight_to_dwrite (const PangoFontDescription *description)
{
  return pango_weight_to_dwrite (pango_font_description_get_weight (description));
}

DWRITE_FONT_STYLE
pango_style_to_dwrite (PangoStyle pango_style)
{
  switch (pango_style)
    {
    case PANGO_STYLE_NORMAL:
      return DWRITE_FONT_STYLE_NORMAL;
    case PANGO_STYLE_OBLIQUE:
      return DWRITE_FONT_STYLE_OBLIQUE;
    case PANGO_STYLE_ITALIC:
      return DWRITE_FONT_STYLE_ITALIC;
    default:
      g_warn_if_reached ();
      return DWRITE_FONT_STYLE_NORMAL;
    }
}

DWRITE_FONT_STYLE
pango_font_description_style_to_dwrite (const PangoFontDescription *description)
{
  return pango_style_to_dwrite (pango_font_description_get_style (description));
}

DWRITE_FONT_STRETCH
pango_stretch_to_dwrite (PangoStretch pango_stretch)
{
  switch (pango_stretch)
    {
      case PANGO_STRETCH_ULTRA_CONDENSED:
        return DWRITE_FONT_STRETCH_ULTRA_CONDENSED;
      case PANGO_STRETCH_EXTRA_CONDENSED:
        return DWRITE_FONT_STRETCH_EXTRA_CONDENSED;
     case PANGO_STRETCH_CONDENSED:
        return DWRITE_FONT_STRETCH_CONDENSED;
      case PANGO_STRETCH_SEMI_CONDENSED:
        return DWRITE_FONT_STRETCH_SEMI_CONDENSED;
      case PANGO_STRETCH_NORMAL:
        /* also DWRITE_FONT_STRETCH_MEDIUM */
        return DWRITE_FONT_STRETCH_NORMAL;
      case PANGO_STRETCH_SEMI_EXPANDED:
        return DWRITE_FONT_STRETCH_SEMI_EXPANDED;
      case PANGO_STRETCH_EXPANDED:
        return DWRITE_FONT_STRETCH_EXPANDED;
      case PANGO_STRETCH_EXTRA_EXPANDED:
        return DWRITE_FONT_STRETCH_EXTRA_EXPANDED;
      case PANGO_STRETCH_ULTRA_EXPANDED:
        return DWRITE_FONT_STRETCH_ULTRA_EXPANDED;
      // TODO: test if compiler warns wghen removing an entry
      // with the default case present
      default:
        g_warn_if_reached ();
        return DWRITE_FONT_STRETCH_NORMAL;
    }
}

DWRITE_FONT_STRETCH
pango_font_description_stretch_to_dwrite (const PangoFontDescription *description)
{
  return pango_stretch_to_dwrite (pango_font_description_get_stretch (description));
}

int
dwrite_weight_to_pango (int dwrite_weight)
{
  // DirectWrite weight values range from 1 to 999
  // Pango weight values range from 100 to 1000
  constexpr int pango_weight_min = 100;
  constexpr int pango_weight_max = 1000;
  // TODO: maybe Pango supports values less than 100?

  return std::clamp (dwrite_weight, pango_weight_min, pango_weight_max);
}

PangoStretch
dwrite_stretch_to_pango (DWRITE_FONT_STRETCH dwrite_stretch)
{
  switch (dwrite_stretch)
    {
      case DWRITE_FONT_STRETCH_ULTRA_CONDENSED:
        return PANGO_STRETCH_ULTRA_CONDENSED;
      case DWRITE_FONT_STRETCH_EXTRA_CONDENSED:
        return PANGO_STRETCH_EXTRA_CONDENSED;
      case DWRITE_FONT_STRETCH_CONDENSED:
        return PANGO_STRETCH_CONDENSED;
      case DWRITE_FONT_STRETCH_SEMI_CONDENSED:
        return PANGO_STRETCH_SEMI_CONDENSED;
      case DWRITE_FONT_STRETCH_NORMAL:
        /* also DWRITE_FONT_STRETCH_MEDIUM */
        return PANGO_STRETCH_NORMAL;
      case DWRITE_FONT_STRETCH_SEMI_EXPANDED:
        return PANGO_STRETCH_SEMI_EXPANDED;
      case DWRITE_FONT_STRETCH_EXPANDED:
        return PANGO_STRETCH_EXPANDED;
      case DWRITE_FONT_STRETCH_EXTRA_EXPANDED:
        return PANGO_STRETCH_EXTRA_EXPANDED;
      case DWRITE_FONT_STRETCH_ULTRA_EXPANDED:
        return PANGO_STRETCH_ULTRA_EXPANDED;
      case DWRITE_FONT_STRETCH_UNDEFINED:
        return PANGO_STRETCH_NORMAL;
      default:
        g_warning_once ("Invalid DWRITE_FONT_STRETCH value: %d", (int)dwrite_stretch);
    }

  return PANGO_STRETCH_NORMAL;
}

PangoStyle
dwrite_style_to_pango (DWRITE_FONT_STYLE dwrite_style)
{
  switch (dwrite_style)
    {
    case DWRITE_FONT_STYLE_NORMAL:
      return PANGO_STYLE_NORMAL;
    case DWRITE_FONT_STYLE_OBLIQUE:
      return PANGO_STYLE_OBLIQUE;
    case DWRITE_FONT_STYLE_ITALIC:
      return PANGO_STYLE_ITALIC;
    default:
      g_warning_once ("Invalid DWRITE_FONT_STYLE value: %d", (int)dwrite_style);
    }

  return PANGO_STYLE_NORMAL;
}

wchar_t *
dwrite_string_free_get_utf16 (IDWriteLocalizedStrings *dwrite_string)
{
  wchar_t *utf16 = NULL;

  if (dwrite_string->GetCount() > 0)
    {
      UINT32 index = 0;
      BOOL exists = FALSE;
      UINT32 length = 0;
      HRESULT hr;

      hr = dwrite_string->FindLocaleName (L"en-us", &index, &exists);
      if (FAILED (hr) || !exists || index == UINT32_MAX)
        index = 0;

      hr = dwrite_string->GetStringLength (index, &length);
      if (SUCCEEDED (hr))
        {
          // We cannot get UINT32_MAX, otherwise GetString() would
          // not be able to return us the entire string.
          g_assert (length < UINT32_MAX);

          utf16 = g_new (wchar_t, length + 1);

          hr = dwrite_string->GetString (index, utf16, length + 1);
          if (FAILED (hr))
            g_clear_pointer (&utf16, g_free);
        }
    }

  dwrite_string->Release ();
  return utf16;
}

char *
dwrite_string_free_get_utf8 (IDWriteLocalizedStrings *dwrite_string)
{
  wchar_t *utf16 = dwrite_string_free_get_utf16 (dwrite_string);
  char *utf8 = g_utf16_to_utf8 ((gunichar2*)utf16, -1, NULL, NULL, NULL);
  g_free (utf16);

  return utf8;
}

/**< private >
 *
 * pango_win32_font_description_from_dwrite_base:
 *
 * Creates a base PangoFontDescription from some DWrite values. This
 * can be considered the very minimum.
 */
static PangoFontDescription *
pango_win32_font_description_from_dwrite_base (const wchar_t       *family_name,
                                               int                  dwrite_weight,
                                               DWRITE_FONT_STRETCH  dwrite_stretch,
                                               DWRITE_FONT_STYLE    dwrite_style)
{
  PangoFontDescription *description = pango_font_description_new ();

  char *family_name_utf8 = g_utf16_to_utf8 ((gunichar2*)family_name, -1, NULL, NULL, NULL);
  // TODO: what if NULL?

  pango_font_description_set_family (description, family_name_utf8);
  pango_font_description_set_weight (description,
                                     static_cast<PangoWeight>(dwrite_weight_to_pango (dwrite_weight)));
  pango_font_description_set_stretch (description, dwrite_stretch_to_pango (dwrite_stretch));
  pango_font_description_set_style (description, dwrite_style_to_pango (dwrite_style));

  g_free (family_name_utf8);

  return description;
}

PangoFontDescription *
pango_win32_font_description_from_dwrite_font_face3 (IDWriteFontFace3 *dwrite_font_face3)
{
  PangoFontDescription *description;
  IDWriteLocalizedStrings *dwrite_family_name = nullptr;
  HRESULT hr;

  hr = dwrite_font_face3->GetFamilyNames (&dwrite_family_name);
  if (FAILED (hr))
    {
      HR_LOG (hr, "%s::%s", "IDWriteFontFace3", "GetFamilyNames");
    }

  wchar_t *family_name = dwrite_string_free_get_utf16 (dwrite_family_name);

  description = pango_win32_font_description_from_dwrite_base (family_name,
                                                               static_cast<int>
                                                               (dwrite_font_face3->GetWeight ()),
                                                               dwrite_font_face3->GetStretch (),
                                                               dwrite_font_face3->GetStyle ());

  g_free (family_name);
  return description;
}

PangoFontDescription *
pango_win32_font_description_from_dwrite_font_face5 (IDWriteFontFace5 *dwrite_font_face5)
{
  PangoFontDescription *description = pango_win32_font_description_from_dwrite_font_face3 (dwrite_font_face5);

  if (dwrite_font_face5->HasVariations ())
    {
      // TODO
    }

  return description;
}

void
pango_win32_com_release (void *p_unknown_)
{
  IUnknown *p_unknown = static_cast<IUnknown*>(p_unknown_);
  p_unknown->Release ();
}

void
pango_win32_com_clear (IUnknown **pp_unknown)
{
  IUnknown*& p_unknown = *pp_unknown;
  if (p_unknown)
    {
      p_unknown->Release ();
      p_unknown = nullptr;
    }
}

static void
api_log_code_internal (DWORD       code,
                       const char *where,
                       const char *format_string,
                       va_list     args)
{
  if (code != 0)
    {
      char *message = g_win32_error_message (code);
      // TODO
      g_warning ("");
      g_free (message);
    }
}

void
pango_win32_api_log_code (DWORD       code,
                          const char *where,
                          const char *format_string,
                          ...)
{
  va_list args;
  va_start (args, format_string);
  api_log_code_internal (code, where, format_string, args);
  va_end (args);
}

void
pango_win32_api_log (const char *where,
                     const char *format_string,
                     ...)
{
  DWORD code = GetLastError ();

  va_list args;
  va_start (args, format_string);
  api_log_code_internal (code, where, format_string, args);
  va_end (args);
}

void
pango_win32_hr_log (HRESULT     hr,
                    const char *where,
                    const char *format_string,
                    ...)
{
  va_list args;
  va_start (args, format_string);
  api_log_code_internal ((DWORD)hr, where, format_string, args);
  va_end (args);
}

G_END_DECLS
