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

#include "ttf_outline.h"
#include "ttf_parser.h"
#include <stdio.h>

/******************************************************************************/
/********************************* BEZIER CURVE PROCESSING *******************/
/******************************************************************************/

float qbezier(float p0, float p1, float p2, float t)
{
    float tt = 1.0f - t;
    return tt * tt * p0 + 2.0f * t * tt * p1 + t * t * p2;
}

float qbezier_diff1(float p0, float p1, float p2, float t)
{
    return 2.0f * (t * (p0 - 2.0f * p1 + p2) - p0 + p1);
}

int linearize_qbezier(ttf_point_t curve[3], ttf_point_t *dst, uint8_t quality)
{
    int i, res;
    float v1[2], v2[2], angle, step;

    /* Find tangent vectors to the curve at t=0 and t=1 */
    v1[0] = qbezier_diff1(curve[0].x, curve[1].x, curve[2].x, 0.0f);
    v1[1] = qbezier_diff1(curve[0].y, curve[1].y, curve[2].y, 0.0f);
    v2[0] = qbezier_diff1(curve[0].x, curve[1].x, curve[2].x, 1.0f);
    v2[1] = qbezier_diff1(curve[0].y, curve[1].y, curve[2].y, 1.0f);

    /* Find the angle between tangent vectors */
    angle = fabsf(VECCROSS(v1, v2));
    if (angle < EPSILON) return 0;
    angle /= VECLEN(v1);
    angle /= VECLEN(v2);
    if (angle >= 1.0f) angle = 1.0f;
    angle = asinf(angle);

    /* Find the number of points to place in the contour */
    res = lroundf(angle / (float)(pi * 2) * quality);
    if (res == 0) return 0;
    if (dst == 0) return res;

    /* Place points equidistantly */
    step = 1.0f / (res + 1);
    for (i = 0; i < res; i++)
    {
        float t = step * (i + 1);
        dst[i].x = qbezier(curve[0].x, curve[1].x, curve[2].x, t);
        dst[i].y = qbezier(curve[0].y, curve[1].y, curve[2].y, t);
    }

    return res;
}

/******************************************************************************/
/********************************* GEOMETRIC UTILITIES ***********************/
/******************************************************************************/

float herons_area(float a, float b, float c)
{
    float p = (a + b + c) / 2.0f;
    return sqrtf(p * (p - a) * (p - b) * (p - c));
}

float herons_area_v(const float v1[2], const float v2[2], const float v3[2])
{
    float e1[2], e2[2], e3[2];
    VECSUB(e1, v1, v2);
    VECSUB(e2, v2, v3);
    VECSUB(e3, v3, v1);
    return herons_area(VECLEN(e1), VECLEN(e2), VECLEN(e3));
}

float herons_area_p(const ttf_point_t *a, const ttf_point_t *b, const ttf_point_t *c)
{
    return herons_area_v(&a->x, &b->x, &c->x);
}

/******************************************************************************/
/********************************* CONTOUR PROCESSING ************************/
/******************************************************************************/

int linearize_contour(ttf_point_t *src, ttf_point_t *dst, int src_count, uint8_t quality)
{
    int i, state, res;
    ttf_point_t queue[3];

    state = 0;
    res = 0;
    for (i = 0; i < src_count; i++)
        switch (state)
        {
        case 0:
            queue[0] = src[0];
            if (dst) dst[0] = src[0];
            state = 1;
            res = 1;
            break;
        case 1:
            if (src[i].onc)
            {
                /* Add straight line segment */
                if (dst) dst[res] = src[i];
                queue[0] = src[i];
                state = 1;
                res++;
            }
            else
            {
                /* Start of curve segment */
                queue[1] = src[i];
                state = 2;
            }
            break;
        case 2:
            if (src[i].onc)
            {
                /* End of curve - linearize the quadratic Bezier */
                queue[2] = src[i];
                if (herons_area_p(queue + 0, queue + 1, queue + 2) > 1e-5)
                    res += linearize_qbezier(queue, dst ? dst + res : NULL, quality);
                if (dst) dst[res] = src[i];
                res++;
                queue[0] = src[i];
                state = 1;
            }
            else
            {
                /* Consecutive off-curve points - insert implicit on-curve point */
                queue[2].x = (queue[1].x + src[i].x) / 2;
                queue[2].y = (queue[1].y + src[i].y) / 2;
                if (herons_area_p(queue + 0, queue + 1, queue + 2) > 1e-5)
                {
                    res += linearize_qbezier(queue, dst ? dst + res : NULL, quality);
                    if (dst) dst[res] = queue[2];
                    res++;
                    queue[0] = queue[2];
                    queue[1] = src[i];
                    state = 2;
                }
                else
                {
                    /* Degenerate curve - just move control point */
                    queue[1] = queue[2];
                    state = 2;
                }
            }
            break;
        }

    /* Handle final curve segment that wraps to beginning */
    if (state == 2)
    {
        queue[2] = src[0];
        if (herons_area_p(queue + 0, queue + 1, queue + 2) > 1e-5)
            res += linearize_qbezier(queue, dst ? dst + res : NULL, quality);
    }

    return res;
}

int ttf_fix_linear_bags(ttf_point_t *pt, int count)
{
    int i, n;
    if (count < 3) return 0;
    
    /* Remove collinear points and near-zero-area triangles */
    n = 1;
    for (i = 1; i < count - 1; i++)
        if (herons_area_p(pt + n - 1, pt + i, pt + i + 1) > EPSILON)
            pt[n++] = pt[i];
    pt[n++] = pt[count - 1];
    
    /* Remove duplicate points at the end */
    while (n > 1)
    {
        float dx, dy;
        dx = pt->x - pt[n - 1].x;
        dy = pt->y - pt[n - 1].y;
        if (fabsf(dx) > EPSILON || fabsf(dy) > EPSILON) break;
        n--;
    }
    
    return n >= 3 ? n : 0;
}

void fill_shading_flags(ttf_point_t *pt, int count)
{
    if (count < 3) return;
    
    for (int i = 0; i < count; i++)
    {
        ttf_point_t *p[3];
        p[0] = pt + (count + i - 1) % count;
        p[1] = pt + i;
        p[2] = pt + (i + 1) % count;
        
        /* Shading flag logic for smooth normal computation */
        if (p[1]->onc)
            p[1]->shd = ~p[0]->onc & ~p[2]->onc; 
        else
            p[1]->shd = 1;
    }
}

int split_qbezier_contour(ttf_point_t *src, ttf_point_t *dst, int len)
{
    int i, j, n;
    n = 0;
    j = 0;
    
    for (i = 0; i < len; i++)
        switch (n)
        {
        case 0:
            /* First point - always copy */
            dst[j++] = src[i];
            n = 1;
            break;
        case 1:
            /* Second point - copy and update state */
            dst[j++] = src[i];
            n = src[i].onc ? 1 : 2;
            break;
        case 2:
            /* In curve segment */
            if (src[i].onc)
            {
                /* End of curve segment */
                dst[j++] = src[i];
                n = 1;
                break;
            }
            /* Two consecutive off-curve points - insert midpoint */
            dst[j].onc = 1;
            dst[j].spl = 1;  /* Mark as split point */
            dst[j].x = (dst[j - 1].x + src[i].x) / 2;
            dst[j].y = (dst[j - 1].y + src[i].y) / 2;
            dst[j + 1] = src[i];
            j += 2;
            n = 2;
            break;
        }
    return j;
}

/******************************************************************************/
/********************************* OUTLINE GENERATION ************************/
/******************************************************************************/

ttf_outline_t *ttf_linear_outline(const ttf_glyph_t *glyph, uint8_t quality)
{
    int i, npoints;
    ttf_outline_t *o, *s;

    o = glyph->outline;
    if (o == NULL) return NULL;

    /* First pass: calculate total number of points needed */
    npoints = 0;
    for (i = 0; i < o->ncontours; i++)
        npoints += linearize_contour(o->cont[i].pt, NULL, o->cont[i].length, quality);

    /* Allocate linearized outline */
    s = allocate_ttf_outline(o->ncontours, npoints);
    if (s == NULL) return NULL;

    /* Second pass: actually linearize each contour */
    s->total_points = 0;
    for (i = 0; i < o->ncontours; i++)
    {
        /* Linearize contour */
        npoints = linearize_contour(o->cont[i].pt, s->cont[i].pt, o->cont[i].length, quality);
        
        /* Clean up degenerate segments */
        npoints = ttf_fix_linear_bags(s->cont[i].pt, npoints);
        
        /* Fill shading flags for smooth normals */
        fill_shading_flags(s->cont[i].pt, npoints);
        
        /* Set up contour pointers for next contour */
        if (i != o->ncontours - 1)
            s->cont[i + 1].pt = s->cont[i].pt + npoints;
        
        /* Copy contour metadata */
        s->cont[i].length = npoints;
        s->cont[i].subglyph_id = o->cont[i].subglyph_id;
        s->cont[i].subglyph_order = o->cont[i].subglyph_order;
        s->total_points += npoints;
    }

    return s;
}

ttf_outline_t *ttf_splitted_outline(const ttf_glyph_t *glyph)
{
    int i, npoints;
    ttf_outline_t *o, *s;

    o = glyph->outline;
    if (o == NULL) return NULL;

    /* Calculate maximum points needed (worst case: every point could be split) */
    npoints = 0;
    for (i = 0; i < o->ncontours; i++)
        npoints += o->cont[i].length;

    /* Allocate split outline with extra space for inserted points */
    s = allocate_ttf_outline(o->ncontours, npoints * 2);
    if (s == NULL) return NULL;

    /* Process each contour */
    s->total_points = 0;
    for (i = 0; i < s->ncontours; i++)
    {
        /* Split Bezier curves by inserting explicit midpoints */
        npoints = split_qbezier_contour(o->cont[i].pt, s->cont[i].pt, o->cont[i].length);
        
        /* Update contour info */
        s->cont[i].length = npoints;
        s->total_points += npoints;
        s->cont[i].subglyph_id = o->cont[i].subglyph_id;
        s->cont[i].subglyph_order = o->cont[i].subglyph_order;
        
        /* Set up pointer for next contour */
        if (i != s->ncontours - 1)
            s->cont[i + 1].pt = s->cont[i].pt + npoints;
    }

    return s;
}

/******************************************************************************/
/********************************* POINT-IN-POLYGON TESTING ******************/
/******************************************************************************/

int ttf_outline_evenodd_base(const ttf_outline_t *outline, const float point[2], int contour, float *dist)
{
    int counter = 0;
    float closest_dx = 0;

    const ttf_point_t *pt = outline->cont[contour].pt;
    int len = outline->cont[contour].length;
    const ttf_point_t *prev = pt + len - 1;
    
    for (int i = 0; i < len; i++)
    {
        const ttf_point_t *u, *b;
        
        /* Order points by y coordinate */
        if (pt->y > prev->y)
        {
            u = pt;
            b = prev;
        }
        else
        {
            u = prev;
            b = pt;
        }
        
        /* Check if ray intersects this edge */
        if (point[1] <= u->y && point[1] > b->y)
            if (point[0] >= u->x || point[0] >= b->x)
            {
                /*
                           u
                     edge /
                         / <-- dx --> .
                        /            point
                       b

                calculation of distance from edge to point:
                y(x) = b.y + (u.y - b.y) / (u.x - b.x) * (x - b.x)    - the edge line equation
                x(y) = (y - b.y) / (u.y - b.y) * (u.x - b.x) + b.x    - inverse equation of line
                dx = point.x - x(point.y)                             - final equation for distance
                */
                float dy = u->y - b->y;
                if (fabsf(dy) > EPSILON) /* horizontal edges are not handled */
                {
                    float dx = point[0] - (point[1] - b->y) / dy * (u->x - b->x) - b->x;
                    if (dx >= 0)
                    {
                        if (counter == 0 || dx < closest_dx)
                            closest_dx = dx;
                        counter++;
                    }
                }
            }
        prev = pt++;
    }
    
    if (dist != NULL)
        *dist = closest_dx;
    return counter;
}

bool ttf_outline_evenodd(const ttf_outline_t *outline, const float point[2], int subglyph_order)
{
    int count = 0;
    for (int i = 0; i < outline->ncontours; i++)
    {
        if (subglyph_order >= 0 && outline->cont[i].subglyph_order != subglyph_order) 
            continue;
        count += ttf_outline_evenodd_base(outline, point, i, NULL);
    }
    return (count & 1) == 1;
}

bool ttf_outline_contour_info(const ttf_outline_t *outline, int subglyph_order, int contour, int test_point, int *nested_to)
{
    int count = 0;
    int nto = -1;
    float closest = 0;
    
    for (int i = 0; i < outline->ncontours; i++)
    {
        if (i == contour) continue;
        if (subglyph_order >= 0 && outline->cont[i].subglyph_order != subglyph_order) 
            continue;
        
        float dist;
        int res = ttf_outline_evenodd_base(outline, &outline->cont[contour].pt[test_point].x, i, &dist);
        count += res;
        
        if ((res & 1) == 0) continue;
        if (nto == -1 || dist < closest)
        {
            closest = dist;
            nto = i;
        }
    }
    
    if (nested_to != NULL)
        *nested_to = nto;
    return (count & 1) == 0;
}

bool ttf_outline_contour_info_majority(const ttf_outline_t *outline, int subglyph_order, int contour, int *nested_to)
{
    bool cont[3];
    int nto[3];
    int step = outline->cont[contour].length / 3;
    
    /* Test at three points to get majority vote */
    cont[0] = ttf_outline_contour_info(outline, subglyph_order, contour, step * 0, nto + 0);
    cont[1] = ttf_outline_contour_info(outline, subglyph_order, contour, step * 1, nto + 1);
    cont[2] = ttf_outline_contour_info(outline, subglyph_order, contour, step * 2, nto + 2);
    
    /* Choose majority result */
    int index = -1;
    if (nto[0] == -1) index = 0;
    if (nto[1] == -1) index = 1;
    if (nto[2] == -1) index = 2;
    if (index == -1)
    {
        if (nto[0] == nto[1] || nto[0] == nto[2])
            index = 0; 
        else
            index = 1;
    }
    
    *nested_to = nto[index];
    return cont[index];
}

/******************************************************************************/
/********************************* SVG PATH GENERATION ***********************/
/******************************************************************************/

int ttf_glyph2svgpath_impl(ttf_outline_t *o, char *s, int len, float xscale, float yscale)
{
    char tmp;
    int res, n, i, j;

    #define FIX() if (len <= 0) { s = &tmp; len = 1; }
    #define APPLY() { s += n; len -= n; res += n; FIX(); }

    res = 0;

    FIX();
    n = snprintf(s, len, "<path style=\"fill-rule:nonzero\" d=\""); APPLY();

    for (i = 0; i < o->ncontours; i++)
    {
        int clen;
        ttf_point_t *p;

        clen = o->cont[i].length;
        p = o->cont[i].pt;
        j = 0;
        n = snprintf(s, len, "M %.3f %.3f ", p->x * xscale, p->y * yscale); APPLY();
        
        while (j < clen)
        {
            if (j == clen - 1) break;
            if (p[j + 1].onc)
            {
                j++;
                n = snprintf(s, len, "L %.3f %.3f ", p[j].x * xscale, p[j].y * yscale); APPLY();
                continue;
            }
            if (j == clen - 2)
            {
                j++;
                n = snprintf(s, len, "Q %.3f,%.3f %.3f,%.3f ", p[j].x * xscale, p[j].y * yscale, p[0].x * xscale, p[0].y * yscale); APPLY();
                break;
            }
            else
            {
                j++;
                n = snprintf(s, len, "Q %.3f,%.3f %.3f,%.3f ", p[j].x * xscale, p[j].y * yscale, p[j + 1].x * xscale, p[j + 1].y * yscale); APPLY();
                j++;
            }
        }
    }
    n = snprintf(s, len, "\"/>"); APPLY();
    #undef FIX
    #undef APPLY
    return res;
}

void ttf_free_outline(ttf_outline_t *outline)
{
    if (outline != NULL)
        free(outline);
}

char *ttf_glyph2svgpath(ttf_glyph_t *glyph, float xscale, float yscale)
{
    int len;
    char *res;
    ttf_outline_t *o = ttf_splitted_outline(glyph);
    if (o == NULL) return NULL;
    
    /* Calculate required buffer size */
    len = ttf_glyph2svgpath_impl(o, NULL, 0, xscale, yscale);
    if (len <= 0)
    {
        ttf_free_outline(o);
        return NULL;
    }
    
    /* Allocate and generate SVG path string */
    res = (char *)malloc(len + 1);
    ttf_glyph2svgpath_impl(o, res, len + 1, xscale, yscale);
    res[len] = 0;
    ttf_free_outline(o);
    return res;
}
