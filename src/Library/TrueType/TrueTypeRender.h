#pragma once

#include "Library/LodFormats/LodFont.h"

#include "Utility/String/Encoding.h"

#include "FreeTypeFace.h"
#include "TrueTypeFontSettings.h"

/**
 * Renders a typeface into a LOD font, with its shadow baked in.
 *
 * Every glyph's box is its ink plus the shadow around it. A glyph with no ink, like a space, gets a blank box as
 * wide as its advance, the way MM7's fonts have it.
 *
 * @param face                          Face to render.
 * @param settings                      Render settings.
 * @param encoding                      Single-byte encoding of the text the font will draw. Bytes `0x20` to `0xFF`
 *                                      are rendered as the characters they decode to. The bytes that decode to a
 *                                      character the face doesn't have are rendered as the face's `.notdef` glyph,
 *                                      usually a box, like MM7 has a box for them.
 * @return                              LOD font for bytes `0x20` to `0xFF`.
 * @throws Exception                    If FreeType fails to render the face at these settings, or the font doesn't
 *                                      fit the limits of a LOD font.
 */
LodFont renderLodFont(FreeTypeFace &face, const TrueTypeFontSettings &settings, TextEncoding encoding);
