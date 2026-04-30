/*
 * Copyright (C) 2022 Luca Bacci
 * Copyright (C) 2022 Chun-wei Fan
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

#pragma once

#include "pango.h"

#include <dwrite_3.h>

G_BEGIN_DECLS

int                    pango_weight_to_dwrite                   (int pango_weight);
int                    pango_font_description_weight_to_dwrite  (const PangoFontDescription *description);

DWRITE_FONT_STYLE      pango_style_to_dwrite                    (PangoStyle pango_style);
DWRITE_FONT_STYLE      pango_font_description_style_to_dwrite   (const PangoFontDescription *description);

DWRITE_FONT_STRETCH    pango_stretch_to_dwrite                  (PangoStretch pango_stretch);
DWRITE_FONT_STRETCH    pango_font_description_stretch_to_dwrite (const PangoFontDescription *description);

int                    dwrite_weight_to_pango                   (int dwrite_weight);
PangoStretch           dwrite_stretch_to_pango                  (DWRITE_FONT_STRETCH dwrite_stretch);
PangoStyle             dwrite_style_to_pango                    (DWRITE_FONT_STYLE dwrite_style);

wchar_t *              dwrite_string_free_get_utf16             (IDWriteLocalizedStrings *dwrite_string);
char *                 dwrite_string_free_get_utf8              (IDWriteLocalizedStrings *dwrite_string);

/**<private>
 * pango_win32_font_description_from_dwrite_font_face3:
 *
 * Creates a PangoFontDescription that best represents the passed IDWriteFontFace3.
 *
 * Note: since IDWriteFontFace doesn't have a size, callers should set a size after
 * calling this function.
 **/
PangoFontDescription * pango_win32_font_description_from_dwrite_font_face3 (IDWriteFontFace3 *dwrite_font_face3);

/**<private>
 * pango_win32_font_description_from_dwrite_font_face5:
 *
 * Creates a PangoFontDescription that best represents the passed IDWriteFontFace5.
 *
 * This is like pango_win32_font_description_from_dwrite_font_face3, but also sets
 * variations on the PangoFontDescription if supported by @dwrite_font_face5.
 *
 * Note: since IDWriteFontFace doesn't have a size, callers should set a size after
 * calling this function.
 **/
PangoFontDescription * pango_win32_font_description_from_dwrite_font_face5 (IDWriteFontFace5 *dwrite_font_face5);

//void                  pango_win32_com_release                  (IUnknown *p_unknown);
void                  pango_win32_com_release                  (void *p_unknown_);

void                  pango_win32_com_clear                    (IUnknown **pp_unknown);

void                  pango_win32_api_log_code                 (DWORD       code,
                                                                const char *where,
                                                                const char *format_string,
                                                                ...) G_GNUC_PRINTF (3, 4);

void                  pango_win32_api_log                      (const char *where,
                                                                const char *format_string,
                                                                ...) G_GNUC_PRINTF (2, 3);

void                  pango_win32_hr_log                       (HRESULT     hr,
                                                                const char *where,
                                                                const char *format_string,
                                                                ...) G_GNUC_PRINTF (3, 4);

#define API_LOG_CODE(code, fmt, ...) do { pango_win32_api_log_code (code, G_STRLOC, fmt, __VA_ARGS__); } while (0)
#define API_LOG(fmt, ...) do { pango_win32_api_log (G_STRLOC, fmt, __VA_ARGS__); } while (0)
#define HR_LOG(hr, fmt, ...) do { pango_win32_hr_log (hr, G_STRLOC, fmt, __VA_ARGS__); } while (0)

G_END_DECLS
