/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2020 by Sergey Fetisov <fsenok@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef TTF_PARSER_H
#define TTF_PARSER_H

#include "ttf_common.h"
#include "ttf_format.h"
#include "ttf_endian.h"
#include "TriTypeMesh.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
/******************************* FONT LOADING AND PARSING *******************/
/******************************************************************************/

/**
 * Allocate memory for a TrueType outline structure
 * 
 * This function allocates a single contiguous block of memory to hold
 * the outline structure, all contour descriptors, and all point data.
 * The memory layout is carefully arranged so that pointers within the
 * structure point to correct offsets within the same allocation.
 * 
 * @param ncontours Number of contours in the outline
 * @param npoints Total number of points across all contours
 * @return Allocated outline structure, or NULL on memory allocation failure
 */
ttf_outline_t *allocate_ttf_outline(int ncontours, int npoints);

/**
 * Parse a simple (non-composite) glyph from the glyf table
 * 
 * Simple glyphs contain their outline data directly in the glyf table.
 * The data consists of:
 * 1. Glyph header with contour count and bounding box
 * 2. Array of ending point indices for each contour
 * 3. Instruction length and instruction data (skipped)
 * 4. Compressed point flags and coordinate data
 * 
 * The coordinate compression uses delta encoding with variable-length
 * representation to minimize storage requirements.
 * 
 * @param glyph Output glyph structure to populate
 * @param glyph_index Index of this glyph in the font
 * @param p Pointer to glyph data in glyf table
 * @param avail Number of bytes available from p
 * @return 0 on success, error code on failure
 */
int parse_simple_glyph(ttf_glyph_t *glyph, int glyph_index, uint8_t *p, int avail);

/**
 * Parse a composite glyph from the glyf table
 * 
 * Composite glyphs reference other glyphs and apply transformations
 * to create complex shapes from simpler components.
 * 
 * @param ttf Font structure containing all glyphs
 * @param glyph Output glyph structure to populate
 * @param p Pointer to glyph data in glyf table
 * @param avail Number of bytes available from p
 * @return 0 on success, error code on failure
 */
int parse_composite_glyph(ttf_t *ttf, ttf_glyph_t *glyph, uint8_t *p, int avail);

/**
 * Parse the glyf table and extract all glyph data
 * 
 * @param ttf Font structure to populate
 * @param pp Parser private structure with table pointers
 * @return 0 on success, error code on failure
 */
int parse_glyf_table(ttf_t *ttf, pps_t *pp);

/**
 * Parse OS/2 table for Windows-specific metrics
 * 
 * @param ttf Font structure to populate
 * @param pps Parser private structure
 * @return TTF_DONE on success, error code on failure
 */
int parse_os2_table(ttf_t *ttf, pps_t *pps);

/**
 * Parse horizontal metrics table (hmtx)
 * 
 * @param ttf Font structure to populate
 * @param pp Parser private structure
 * @return TTF_DONE on success, error code on failure
 */
int parse_hmtx_table(ttf_t *ttf, pps_t *pp);

/**
 * Parse character map format 4 subtable
 * 
 * @param ttf Font structure to populate
 * @param data Raw table data
 * @param dataSize Size of table data
 * @param headers_only Whether to parse only headers
 * @return TTF_DONE on success, error code on failure
 */
int parse_fmt4(ttf_t *ttf, uint8_t *data, int dataSize, bool headers_only);

/**
 * Parse character map format 12 subtable
 * 
 * @param ttf Font structure to populate
 * @param data Raw table data
 * @param dataSize Size of table data
 * @param headers_only Whether to parse only headers
 * @return TTF_DONE on success, error code on failure
 */
int parse_fmt12(ttf_t *ttf, uint8_t *data, int dataSize, bool headers_only);

/**
 * Extract and validate TrueType tables from font data
 * 
 * @param data Font file data
 * @param size Size of font data
 * @param s Parser private structure to populate
 * @return 0 on success, error code on failure
 */
int ttf_extract_tables(const uint8_t *data, int size, pps_t *s);

/**
 * Locate and validate format 4 character map table
 * 
 * @param s Parser private structure
 * @return TTF_DONE on success, error code on failure
 */
int locate_fmt4_table(pps_t *s);

/**
 * Locate and validate format 12 character map table
 * 
 * @param s Parser private structure
 * @return TTF_DONE on success, error code on failure
 */
int locate_fmt12_table(pps_t *s);

/**
 * Find Unicode character range index for a character
 * 
 * @param utf16 Unicode character code
 * @return Range index, or -1 if not found
 */
int find_ubrange(int utf16);

/**
 * Convert name record to ASCII string
 * 
 * @param p Raw string data
 * @param len String length
 * @param platformID Platform identifier
 * @param encodingID Encoding identifier
 * @param languageID Language identifier
 * @return Allocated ASCII string, or empty_string on failure
 */
const char *namerec2ascii(const char *p, int len, int platformID, int encodingID, int languageID);

/**
 * Parse font naming table
 * 
 * @param ttf Font structure to populate
 * @param tab Raw table data
 * @param tabsize Table size
 * @return true on success, false on failure
 */
bool parse_name(ttf_t *ttf, uint8_t *tab, int tabsize);

/**
 * Allocate and initialize TTF structure
 * 
 * @param nglyphs Number of glyphs
 * @param headers_only Whether to allocate only for headers
 * @return Allocated TTF structure, or NULL on failure
 */
ttf_t *allocate_ttf_structure(int nglyphs, bool headers_only);

/**
 * Prepare TTF structure for output (normalize metrics, sort characters)
 * 
 * @param ttf Font structure
 * @param pps Parser private structure
 */
void ttf_prepare_to_output(ttf_t *ttf, pps_t *pps);

/**
 * Helper function for string duplication with error checking
 * 
 * @param s Source string
 * @param dest Destination string pointer
 * @return true on success, false on failure
 */
bool try_strdup(const char *s, char **dest);

/******************************************************************************/
/******************************* FONT DISCOVERY AND MATCHING ****************/
/******************************************************************************/

#if !defined(TTF_NO_FILESYSTEM)

/**
 * Load fonts from directory (platform-specific implementation)
 * 
 * @param list Current font list
 * @param count Current font count
 * @param cap Current list capacity
 * @param dir Directory to scan
 * @param fullpath Working path buffer
 * @param deepmax Maximum recursion depth
 * @param mask Filename mask filter
 * @return Updated font list
 */
ttf_t **load_fonts_from_dir(ttf_t **list, int *count, int *cap, const char *dir, 
                           char *fullpath, int deepmax, const char *mask);

/**
 * Replace tilde with home directory path (Unix systems)
 * 
 * @param path Path to modify in-place
 */
#ifndef TTF_WINDOWS
void replace_tilda_to_home_path(char path[PATH_MAX]);
#endif

/**
 * Build full file path from components
 * 
 * @param fullpath Target path buffer
 * @param part Path component to append
 * @return true on success, false on buffer overflow
 */
bool make_full_path(char *fullpath, const char *part);

/**
 * Check if filename has TTF extension
 * 
 * @param file_name Filename to check
 * @return true if has .ttf extension (case-insensitive)
 */
bool check_font_ext(const char *file_name);

/**
 * Check filename against pattern mask
 * 
 * @param file_name Filename to check
 * @param mask Pattern mask (supports * and ? wildcards)
 * @return true if filename matches mask
 */
bool check_by_mask(const char *file_name, const char *mask);

/**
 * Match single pattern against string
 * 
 * @param str String to test
 * @param pattern Pattern to match
 * @param slen String length
 * @param plen Pattern length
 * @return true if pattern matches
 */
bool single_match(const char *str, const char *pattern, int slen, int plen);

/**
 * Font list sorting comparison function
 * 
 * @param a First font pointer
 * @param b Second font pointer
 * @return Comparison result for qsort
 */
int font_list_sorting(const void *a, const void *b);

#endif /* !TTF_NO_FILESYSTEM */

/**
 * Calculate font matching metric for specific requirement
 * 
 * @param font Font to evaluate
 * @param req Requirement character
 * @param args Variable arguments for requirement
 * @return Matching score 0-3 (3 = perfect match)
 */
int font_matching_metric(const ttf_t *font, char req, va_list args);

/******************************************************************************/
/******************************* UTILITY CONSTANTS ***************************/
/******************************************************************************/

/* Global empty string constant for default values */
extern const char *empty_string;

/* Fixed-point to float conversion factor for composite glyph transformations */
static inline float f2dot14_to_float(int16_t f2dot14)
{
    return (float)f2dot14 / 16384;
}

#ifdef __cplusplus
}
#endif

#endif /* TTF_PARSER_H */
