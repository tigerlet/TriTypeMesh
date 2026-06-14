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

#ifndef TTF_OUTLINE_H
#define TTF_OUTLINE_H

#include "ttf_common.h"
#include "ttf_format.h"

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
/********************************* BEZIER CURVE PROCESSING *******************/
/******************************************************************************/

/**
 * @brief Calculate quadratic Bezier curve coordinates
 * @param p0 Control point 0
 * @param p1 Control point 1 (off-curve)
 * @param p2 Control point 2
 * @param t Curve parameter (0.0 to 1.0)
 * @return Interpolated coordinate value
 */
float qbezier(float p0, float p1, float p2, float t);

/**
 * @brief First derivative of quadratic Bezier function
 * @param p0 Control point 0
 * @param p1 Control point 1 (off-curve)
 * @param p2 Control point 2
 * @param t Curve parameter (0.0 to 1.0)
 * @return Derivative value (tangent slope)
 */
float qbezier_diff1(float p0, float p1, float p2, float t);

/**
 * @brief Linearize a quadratic Bezier curve segment
 * 
 * Converts a quadratic Bezier curve defined by three control points into
 * a series of line segments with quality-controlled tessellation.
 * Uses angle-based adaptive tessellation for optimal point distribution.
 * 
 * @param curve Array of 3 control points defining the Bezier curve
 * @param dst Destination array for linearized points (NULL for count-only)
 * @param quality Quality factor for tessellation (higher = more points)
 * @return Number of points generated (excluding endpoints)
 */
int linearize_qbezier(ttf_point_t curve[3], ttf_point_t *dst, uint8_t quality);

/******************************************************************************/
/********************************* CONTOUR PROCESSING ************************/
/******************************************************************************/

/**
 * @brief Linearize a complete contour with Bezier curve handling
 * 
 * Processes a TrueType contour containing both on-curve and off-curve points,
 * converting quadratic Bezier curves to linear segments while preserving
 * the outline shape with quality-controlled tessellation.
 * 
 * @param src Source contour points (may contain off-curve control points)
 * @param dst Destination array for linearized points (NULL for count-only)
 * @param src_count Number of points in source contour
 * @param quality Tessellation quality (0-255, higher = more detail)
 * @return Number of linearized points generated
 */
int linearize_contour(ttf_point_t *src, ttf_point_t *dst, int src_count, uint8_t quality);

/**
 * @brief Remove degenerate linear segments from contour
 * 
 * Eliminates near-zero-area triangles and collinear points that can cause
 * numerical instability in triangulation. Preserves contour topology while
 * removing geometric degeneracies.
 * 
 * @param pt Contour points to process (modified in-place)
 * @param count Number of points in contour
 * @return Number of points after cleanup (may be less than input)
 */
int ttf_fix_linear_bags(ttf_point_t *pt, int count);

/**
 * @brief Fill shading flags for smooth normal computation
 * 
 * Analyzes the relationship between on-curve and off-curve points to
 * set shading flags that help with normal vector computation for
 * high-quality font rendering with smooth curves.
 * 
 * @param pt Contour points to process (modified in-place)
 * @param count Number of points in contour
 */
void fill_shading_flags(ttf_point_t *pt, int count);

/**
 * @brief Split quadratic Bezier contours for alternate processing
 * 
 * Converts implicit Bezier curve representation to explicit segments
 * by inserting intermediate on-curve points. Useful for certain
 * triangulation algorithms that require all curve segments to be explicit.
 * 
 * @param src Source contour with implicit Bezier curves
 * @param dst Destination array for split contour
 * @param len Number of points in source contour
 * @return Number of points in split contour
 */
int split_qbezier_contour(ttf_point_t *src, ttf_point_t *dst, int len);

/******************************************************************************/
/********************************* OUTLINE GENERATION ************************/
/******************************************************************************/

/**
 * @brief Generate fully linearized outline from glyph
 * 
 * Creates a new outline where all quadratic Bezier curves are converted
 * to linear segments. This is the primary function for preparing glyph
 * outlines for triangulation.
 * 
 * The linearization process:
 * - Analyzes curve angles to determine optimal tessellation density
 * - Converts all off-curve points to linear segments
 * - Removes degenerate segments and collinear points
 * - Fills shading flags for smooth normal computation
 * - Preserves all contour metadata (subglyph info, etc.)
 * 
 * @param glyph Source glyph with original outline
 * @param quality Linearization quality (0-255, recommended: 32-128)
 * @return New linearized outline (caller must free) or NULL on error
 */
ttf_outline_t *ttf_linear_outline(const ttf_glyph_t *glyph, uint8_t quality);

/**
 * @brief Generate split-curve outline for specialized processing
 * 
 * Creates an outline where quadratic Bezier curves are split into
 * explicit segments but not linearized. Each off-curve control point
 * becomes an explicit curve segment with inserted on-curve points.
 * 
 * Used for:
 * - SVG path generation (preserves original curves)
 * - Alternative triangulation algorithms
 * - Debug visualization of curve structure
 * 
 * @param glyph Source glyph with original outline
 * @return New split-curve outline (caller must free) or NULL on error
 */
ttf_outline_t *ttf_splitted_outline(const ttf_glyph_t *glyph);

/**
 * @brief Allocate memory for a TTF outline structure
 * @param ncontours Number of contours in the outline
 * @param npoints Total number of points across all contours
 * @return Allocated outline structure or NULL on error
 */
ttf_outline_t *allocate_ttf_outline(int ncontours, int npoints);

/**
 * @brief Free memory allocated for an outline
 * @param outline Outline to free
 */
void ttf_free_outline(ttf_outline_t *outline);

/******************************************************************************/
/********************************* GEOMETRIC UTILITIES ***********************/
/******************************************************************************/

/**
 * @brief Calculate triangle area using Heron's formula
 * @param a Length of side a
 * @param b Length of side b
 * @param c Length of side c
 * @return Triangle area
 */
float herons_area(float a, float b, float c);

/**
 * @brief Calculate triangle area from three 2D vectors
 * @param v1 First vertex as 2D vector [x, y]
 * @param v2 Second vertex as 2D vector [x, y]
 * @param v3 Third vertex as 2D vector [x, y]
 * @return Triangle area using Heron's formula
 */
float herons_area_v(const float v1[2], const float v2[2], const float v3[2]);

/**
 * @brief Calculate triangle area from three outline points
 * @param a First vertex
 * @param b Second vertex
 * @param c Third vertex
 * @return Triangle area using Heron's formula
 */
float herons_area_p(const ttf_point_t *a, const ttf_point_t *b, const ttf_point_t *c);

/******************************************************************************/
/********************************* POINT-IN-POLYGON TESTING ******************/
/******************************************************************************/

/**
 * @brief Test point containment using even-odd rule (single contour)
 * 
 * Implements ray casting algorithm to determine if a point is inside
 * a single contour using the even-odd (parity) rule. Also calculates
 * the distance to the nearest edge for proximity queries.
 * 
 * @param outline Outline containing the contour
 * @param point Point to test [x, y]
 * @param contour Index of contour to test against
 * @param dist Output parameter for distance to nearest edge (can be NULL)
 * @return Number of edge crossings (odd = inside for even-odd rule)
 */
int ttf_outline_evenodd_base(const ttf_outline_t *outline, const float point[2], int contour, float *dist);

/**
 * @brief Test point containment using even-odd rule (all contours)
 * 
 * Tests if a point is inside the glyph using the even-odd winding rule
 * across all contours in the outline. Handles complex glyphs with
 * multiple contours and holes correctly.
 * 
 * @param outline Complete glyph outline
 * @param point Point to test [x, y]
 * @param subglyph_order Filter by subglyph order (-1 for all subglyphs)
 * @return true if point is inside the glyph
 */
bool ttf_outline_evenodd(const ttf_outline_t *outline, const float point[2], int subglyph_order);

/**
 * @brief Analyze contour nesting and hole relationships
 * 
 * Determines if a contour is a hole and which contour it's nested within.
 * Uses multiple test points for robust hole detection in complex geometric
 * configurations.
 * 
 * @param outline Complete glyph outline
 * @param subglyph_order Filter by subglyph order (-1 for all subglyphs)
 * @param contour Index of contour to analyze
 * @param test_point Index of point within contour to use for testing
 * @param nested_to Output parameter for parent contour index (can be NULL)
 * @return false if contour is a hole, true if it's a solid region
 */
bool ttf_outline_contour_info(const ttf_outline_t *outline, int subglyph_order, 
                              int contour, int test_point, int *nested_to);

/**
 * @brief Robust contour analysis using majority voting
 * 
 * Analyzes contour type (hole vs solid) using multiple test points
 * and majority voting to handle edge cases and geometric degeneracies
 * that might fool single-point testing.
 * 
 * @param outline Complete glyph outline
 * @param subglyph_order Filter by subglyph order
 * @param contour Index of contour to analyze
 * @param nested_to Output parameter for parent contour index
 * @return false if contour is determined to be a hole
 */
bool ttf_outline_contour_info_majority(const ttf_outline_t *outline, int subglyph_order,
                                       int contour, int *nested_to);

/******************************************************************************/
/********************************* SVG PATH GENERATION ***********************/
/******************************************************************************/

/**
 * @brief Generate SVG path string from glyph outline
 * 
 * Converts a glyph outline to an SVG path data string with proper
 * curve commands (M, L, Q) and coordinate scaling. The generated
 * path uses the split-curve representation to preserve original
 * Bezier curves where possible.
 * 
 * @param glyph Source glyph to convert
 * @param xscale Horizontal scaling factor
 * @param yscale Vertical scaling factor
 * @return Allocated SVG path string (caller must free) or NULL on error
 */
char *ttf_glyph2svgpath(ttf_glyph_t *glyph, float xscale, float yscale);

/**
 * @brief Internal SVG path generation implementation
 * 
 * Core implementation for SVG path string generation. Can be called
 * with NULL destination for size calculation.
 * 
 * @param o Outline to convert (should be split-curve format)
 * @param s Destination string buffer (NULL for size calculation)
 * @param len Size of destination buffer
 * @param xscale Horizontal scaling factor
 * @param yscale Vertical scaling factor
 * @return Required buffer size or number of characters written
 */
int ttf_glyph2svgpath_impl(ttf_outline_t *o, char *s, int len, float xscale, float yscale);

#ifdef __cplusplus
}
#endif

#endif /* TTF_OUTLINE_H */
