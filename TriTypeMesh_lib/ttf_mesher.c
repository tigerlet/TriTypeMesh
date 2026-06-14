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

#include "ttf_mesher.h"
#include <stdio.h>

/******************************************************************************/
/********************************* DEBUG MACROS ******************************/
/******************************************************************************/

#define DEBUG_POINT(msg) \
{ \
    if (m->debug.curr_step == m->debug.stop_at_step) \
    { \
        sprintf(m->debug.message, "%s", msg); \
        if (m->debug.breakpoint) \
            TTF_BREAKPOINT; else \
            return MESHER_TRAP; \
    } \
    m->debug.curr_step++; \
}

#define DEBUG_POINTF2(fmt, arg1, arg2) \
{ \
    if (m->debug.curr_step == m->debug.stop_at_step) \
    { \
        sprintf(m->debug.message, fmt, arg1, arg2); \
        if (m->debug.breakpoint) \
            TTF_BREAKPOINT; else \
            return MESHER_TRAP; \
    } \
    m->debug.curr_step++; \
}

#define DEBUG_POINTF(fmt, arg) DEBUG_POINTF2(fmt "%c", arg, 0)

#ifdef FAILED
#undef FAILED
#endif

#define FAILED(msg) \
{ \
    sprintf(m->debug.message, "%s", msg); \
    return MESHER_FAIL; \
}

/******************************************************************************/
/********************************* UTILITY FUNCTIONS *************************/
/******************************************************************************/

static int mvs_sorting_fn(const void *p1, const void *p2)
{
    mvs_t *v1 = *(mvs_t **)p1;
    mvs_t *v2 = *(mvs_t **)p2;
    if (v1->y == v2->y)
    {
        if (v1->x == v2->x) return 0;
        return v1->x > v2->x ? 1 : -1;
    }
    return v1->y > v2->y ? 1 : -1;
}

static bool compare_contours(const ttf_outline_t *o, int i1, int i2)
{
    if (o->cont[i1].length != o->cont[i2].length) return false;
    for (int i = 0; i < o->cont[i1].length; i++)
    {
        float dx = o->cont[i1].pt[i].x - o->cont[i2].pt[i].x;
        float dy = o->cont[i1].pt[i].y - o->cont[i2].pt[i].y;
        if (fabsf(dx) > EPSILON || fabsf(dy) > EPSILON) return false;
    }
    return true;
}

/* ttf_outline_contour_info_majority is now implemented in ttf_outline.c to avoid duplication */

/******************************************************************************/
/********************************* MESHER LIFECYCLE ***************************/
/******************************************************************************/

mesher_t *create_mesher(const ttf_outline_t *o)
{
    int maxv, maxt, maxe, maxv2e;
    mesher_t *m;

    /* Calculate required memory pools based on theoretical limits */
    maxv = o->total_points;
    maxt = MAXV_TO_MAXT(maxv + 2); /* Two vertices are for initialization */
    maxe = MAXT_TO_MAXE(maxt);
    maxv2e = maxe * 2;
    int size =
        sizeof(mesher_t) +
        sizeof(mvs_t) * maxv +   /* v: vertex pool */
        sizeof(mes_t) * maxe +   /* e: edge pool */
        sizeof(v2e_t) * maxv2e + /* l: vertex-to-edge link pool */
        sizeof(mts_t) * maxt +   /* t: triangle pool */
        sizeof(mvs_t *) * maxv;  /* s: sorted vertex pointer array */
    m = (mesher_t *)calloc(size, 1);
    if (m == NULL) return NULL;
    
    /* Set up memory layout: single allocation with careful pointer arithmetic */
    m->v = (mvs_t *)(m + 1);
    m->e = (mes_t *)(m->v + maxv);
    m->t = (mts_t *)(m->e + maxe);
    m->s = (mvs_t **)(m->t + maxt);
    m->l = (v2e_t *)(m->s + maxv);
    m->maxv = maxv;
    m->maxe = maxe;
    m->maxt = maxt;

    /* Populate vertices from outline points */
    mvs_t *v = m->v;
    mvs_t **s = m->s;
    for (int i = 0; i < o->ncontours; i++)
    {
        const ttf_point_t *pt = o->cont[i].pt;
        int len = o->cont[i].length;
        if (len < 3) continue;
        
        /* Byte-wise comparison of contours to eliminate duplicates */
        bool duplicated = false;
        for (int j = 0; j < i && !duplicated; j++)
            duplicated = compare_contours(o, i, j);
        if (duplicated) continue;

        /* Determine contour type (normal or hole) and find parent if it's a hole */
        int nested_to;
        bool hole = !ttf_outline_contour_info_majority(o, o->cont[i].subglyph_order, i, &nested_to);

        /* Convert each outline point to a mesher vertex with full topology */
        for (int j = 0; j < len; j++)
        {
            LIST_INIT(&v->edges);
            v->x = pt[j].x;
            v->y = pt[j].y;
            v->shd_flag = pt[j].shd;
            v->contour = i;
            v->subglyph = o->cont[i].subglyph_order;
            v->is_hole = hole;
            v->nested_to = nested_to;
            
            /* Set up circular doubly-linked contour topology */
            v->prev_in_contour = j == 0 ? v + len - 1 : v - 1;
            v->next_in_contour = j == len - 1 ? v - j : v + 1;
            v->index = v - m->v;
            *s = v;  /* Add to sorted array */
            s++;
            v++;
        }
    }
    m->nv = v - m->v;

    /* Sort vertex array by Y coordinate for sweep line algorithm */
    qsort(m->s, m->nv, sizeof(mvs_t *), mvs_sorting_fn);

    /* Initialize memory management lists */
    LIST_INIT(&m->efree);  /* Free edge pool */
    LIST_INIT(&m->eused);  /* Active edges in triangulation */
    LIST_INIT(&m->tfree);  /* Free triangle pool */
    LIST_INIT(&m->tused);  /* Active triangles in triangulation */
    LIST_INIT(&m->lfree);  /* Free vertex-edge link pool */
    LIST_INIT(&m->convx);  /* Convex hull edge list for sweeping */
    
    /* Populate free lists with all available objects */
    for (int i = 0; i < m->maxe; i++)
    {
        m->e[i].index = i;
        LIST_INS_AFTER(m->e + i, m->efree.prev);
        LIST_INS_AFTER(m->l + i * 2 + 0, m->lfree.prev);
        LIST_INS_AFTER(m->l + i * 2 + 1, m->lfree.prev);
    }
    for (int i = 0; i < m->maxt; i++)
        LIST_INS_AFTER(m->t + i, m->tfree.prev);

    /* Initialize the base edge for triangulation */
    /* Find bounding box of all points and create base edge on lower boundary */
    float bbox_min[2];
    float bbox_max[2];
    bbox_min[0] = m->v->x; bbox_min[1] = m->v->y;
    bbox_max[0] = m->v->x; bbox_max[1] = m->v->y;
    for (int i = 0; i < m->nv; i++)
    {
        if (m->v[i].x < bbox_min[0]) bbox_min[0] = m->v[i].x;
        if (m->v[i].x > bbox_max[0]) bbox_max[0] = m->v[i].x;
        if (m->v[i].y < bbox_min[1]) bbox_min[1] = m->v[i].y;
        if (m->v[i].y > bbox_max[1]) bbox_max[1] = m->v[i].y;
    }
    
    /* Create two initialization points below the glyph with sufficient margin */
    m->vinit[0].x = bbox_min[0] - (bbox_max[0] - bbox_min[0]) * 0.12f;
    m->vinit[1].x = bbox_max[0] + (bbox_max[0] - bbox_min[0]) * 0.12f;
    m->vinit[0].y = bbox_min[1] - (bbox_max[1] - bbox_min[1]) * 0.21f;
    m->vinit[1].y = m->vinit[0].y;
    LIST_INIT(&m->vinit[0].edges);
    LIST_INIT(&m->vinit[1].edges);

    /* Initialize debugging fields */
    m->debug.stop_at_step = -1;
    m->debug.curr_step = 0;
    m->debug.message[0] = 0;
    m->debug.breakpoint = false;

    return m;
}

void free_mesher(mesher_t *m)
{
    if (m != NULL)
        free(m);
}

/******************************************************************************/
/********************************* MEMORY POOL MANAGEMENT ********************/
/******************************************************************************/

static const mcc_t null_cc = { 0.0f, {0.0f, 0.0f} };

v2e_t *create_v2e_link(mesher_t *m, mvs_t *v, mes_t *e)
{
    if (LIST_EMPTY(&m->lfree)) return NULL;
    v2e_t *res = LIST_FIRST(&m->lfree);
    LIST_DETACH(res);
    LIST_ATTACH(&v->edges, res);
    res->edge = e;
    return res;
}

mes_t *create_edge(mesher_t *m, mvs_t *v1, mvs_t *v2)
{
    if (LIST_EMPTY(&m->efree) || LIST_EMPTY(&m->lfree)) return NULL;
    mes_t *res = LIST_FIRST(&m->efree);
    LIST_DETACH(res);
    LIST_ATTACH(&m->eused, res);
    res->v1 = v1;
    res->v2 = v2;
    res->alt_cc[0] = null_cc;
    res->alt_cc[1] = null_cc;
    res->tr[0] = NULL;
    res->tr[1] = NULL;
    create_v2e_link(m, v1, res);
    create_v2e_link(m, v2, res);
    return res;
}

mts_t *create_triangle(mesher_t *m, mes_t *e1, mes_t *e2, mes_t *e3)
{
    if (e1->tr[1] != NULL || e2->tr[1] != NULL || e2->tr[1] != NULL) return NULL;
    if (LIST_EMPTY(&m->tfree)) return NULL;
    mts_t *t = LIST_FIRST(&m->tfree);
    LIST_DETACH(t);
    LIST_ATTACH(&m->tused, t);
    t->helper = -1;
    t->cc = null_cc;
    e1->tr[1] = e1->tr[0]; e1->tr[0] = t;
    e2->tr[1] = e2->tr[0]; e2->tr[0] = t;
    e3->tr[1] = e3->tr[0]; e3->tr[0] = t;
    t->edge[0] = e1;
    t->edge[1] = e2;
    t->edge[2] = e3;
    return t;
}

bool free_edge(mesher_t *m, mes_t *e)
{
    if (e->tr[0] != NULL) return false;
    for (v2e_t *l = e->v1->edges.next; l != &e->v1->edges; l = l->next)
        if (l->edge == e)
        {
            LIST_DETACH(l);
            LIST_ATTACH(&m->lfree, l);
            break;
        }
    for (v2e_t *l = e->v2->edges.next; l != &e->v2->edges; l = l->next)
        if (l->edge == e)
        {
            LIST_DETACH(l);
            LIST_ATTACH(&m->lfree, l);
            break;
        }
    LIST_DETACH(e);
    LIST_ATTACH(&m->efree, e);
    return true;
}

static void change_edge(mesher_t *m, mes_t *e, mvs_t *v1, mvs_t *v2)
{
    mes_t *prev = e->prev;
    free_edge(m, e);
    create_edge(m, v1, v2);
    LIST_DETACH(e);
    LIST_INS_AFTER(e, prev);
}

void free_triangle(mesher_t *m, mts_t *t, bool and_bare_edges)
{
    if (t->edge[0]->tr[0] == t) t->edge[0]->tr[0] = t->edge[0]->tr[1];
    if (t->edge[1]->tr[0] == t) t->edge[1]->tr[0] = t->edge[1]->tr[1];
    if (t->edge[2]->tr[0] == t) t->edge[2]->tr[0] = t->edge[2]->tr[1];
    t->edge[0]->tr[1] = NULL;
    t->edge[1]->tr[1] = NULL;
    t->edge[2]->tr[1] = NULL;
    t->edge[0]->alt_cc[0] = null_cc; t->edge[0]->alt_cc[1] = null_cc;
    t->edge[1]->alt_cc[0] = null_cc; t->edge[1]->alt_cc[1] = null_cc;
    t->edge[2]->alt_cc[0] = null_cc; t->edge[2]->alt_cc[1] = null_cc;
    if (and_bare_edges && t->edge[0]->tr[0] == NULL) free_edge(m, t->edge[0]);
    if (and_bare_edges && t->edge[1]->tr[0] == NULL) free_edge(m, t->edge[1]);
    if (and_bare_edges && t->edge[2]->tr[0] == NULL) free_edge(m, t->edge[2]);
    LIST_DETACH(t);
    LIST_ATTACH(&m->tfree, t);
}

mes_t *find_edge(mvs_t *v1, mvs_t *v2)
{
    for (v2e_t *v2l = v1->edges.next; v2l != &v1->edges; v2l = v2l->next)
        if (EDGE_HAS_VERT(v2l->edge, v1) && EDGE_HAS_VERT(v2l->edge, v2))
            return v2l->edge;
    return NULL;
}

/******************************************************************************/
/********************************* GEOMETRIC UTILITIES ***********************/
/******************************************************************************/

bool lines_has_common_point(const float *l1p1, const float *l1p2, const float *l2p1, const float *l2p2)
{
    float e1[2], e2[2], l2[2][2];
    float len, k, b, x0;

    VECSUB(e1, l1p2, l1p1);
    len = VECLEN2(e1);

    /* Is l1 a point? */
    if (len < EPSILON)
    {
        VECSUB(e1, l1p1, l2p1);
        VECSUB(e2, l2p2, l1p1);
        if (fabsf(VECCROSS(e1, e2)) > EPSILON) return false;
        return VECDOT(e1, e2) >= -EPSILON;
    }

    /* Prepare basis <e1,e2> such that the projection */
    /* of vector (l1p2-l1p1) will give unity */
    len = 1.0f / len;
    e1[0] *= len;
    e1[1] *= len;
    e2[0] = e1[1];
    e2[1] = -e1[0];

    /* Project l2 into this basis */
    VECSUB(l2[0], l2p1, l1p1);
    VECSUB(l2[1], l2p2, l1p1);
    VECPROJ(l2[0], l2[0], e1, e2);
    VECPROJ(l2[1], l2[1], e1, e2);

    /* Check if l2 has common points with unit segment on OX axis */

    /* Is l2 a point? */
    VECSUB(e1, l2[1], l2[0]);
    len = VECLEN2(e1);
    if (len < EPSILON)
        return (l2[0][0] >= -EPSILON) && (l2[0][0] <= 1.0f + EPSILON) && (fabsf(l2[0][1]) <= EPSILON);

    /* Is l2 a horizontal line? */
    if (fabsf(l2[0][1] - l2[1][1]) <= EPSILON)
    {
        if (fabsf(l2[0][1]) > EPSILON) return false; /* Not on OX axis */
        if (l2[0][0] >= -EPSILON && l2[0][0] <= 1.0f + EPSILON) return true;
        if (l2[1][0] >= -EPSILON && l2[1][0] <= 1.0f + EPSILON) return true;
        if (l2[0][0] * l2[1][0] <= EPSILON) return true;
        return false;
    }

    /* Is l2 a vertical line? */
    if (fabsf(l2[0][0] - l2[1][0]) <= EPSILON)
        return (l2[0][0] >= -EPSILON) && (l2[0][0] <= 1.0f + EPSILON) &&
               (l2[0][1] * l2[1][1] <= EPSILON);

    /* l2 is an inclined line, check it in y range */
    if (l2[0][1] * l2[1][1] > EPSILON) return false;

    /* Check intersection with OX by solving equation kx + b = 0 */
    CRAMER2x2(k, b,
              l2[0][0], 1.0f, l2[0][1],
              l2[1][0], 1.0f, l2[1][1]);
    x0 = -b / k;

    return x0 > -EPSILON && x0 <= 1.0f + EPSILON;
}

bool lines_cross_args(const mvs_t *a1, const mvs_t *a2, const mvs_t *b1, const mvs_t *b2, float *aarg, float *barg)
{
    float A1 = a2->x - a1->x;
    float B1 = b1->x - b2->x;
    float A2 = a2->y - a1->y;
    float B2 = b1->y - b2->y;
    float C1 = b1->x - a1->x;
    float C2 = b1->y - a1->y;

    float t = A1 * B2 - B1 * A2;
    if (fabs(t) < EPSILON) return false;
    t = 1.0f / t;
    *aarg = (C1 * B2 - B1 * C2) * t;
    *barg = (A1 * C2 - C1 * A2) * t;
    return true;
}

int is_convex_quad(const mvs_t *A, const mvs_t *B, const mvs_t *C, const mvs_t *D)
{
    float v[4][2];
    float z[4];
    VECSUB(v[0], &B->x, &A->x);
    VECSUB(v[1], &C->x, &B->x);
    VECSUB(v[2], &D->x, &C->x);
    VECSUB(v[3], &A->x, &D->x);
    z[0] = VECCROSS(v[0], v[1]);
    z[1] = VECCROSS(v[1], v[2]);
    z[2] = VECCROSS(v[2], v[3]);
    z[3] = VECCROSS(v[3], v[0]);
    if (z[0] * z[1] <= 0.0f) return 0;
    if (z[1] * z[2] <= 0.0f) return 0;
    if (z[2] * z[3] <= 0.0f) return 0;
    if (z[3] * z[0] <= 0.0f) return 0;
    return 1;
}

bool calc_circumcircle(const float A[2], const float B[2], const float C[2], mcc_t *cc)
{
    float a[4], b[2];
    a[0] = (A[0] - B[0]) * 2.0f; a[1] = (A[1] - B[1]) * 2.0f;
    a[2] = (B[0] - C[0]) * 2.0f; a[3] = (B[1] - C[1]) * 2.0f;
    b[0] = A[0]*A[0] + A[1]*A[1] - B[0]*B[0] - B[1]*B[1];
    b[1] = B[0]*B[0] + B[1]*B[1] - C[0]*C[0] - C[1]*C[1];

    /* linsolver of: a * XY = c */
    float det = a[0] * a[3] - a[1] * a[2];
    if (fabsf(det) <= EPSILON) return false;
    cc->center[0] = (b[0] * a[3] - a[1] * b[1]) / det;
    cc->center[1] = (a[0] * b[1] - b[0] * a[2]) / det;

    /* calc r */
    float dx = A[0] - cc->center[0];
    float dy = A[1] - cc->center[1];
    cc->radius = sqrtf(dx * dx + dy * dy);
    return true;
}

/******************************************************************************/
/********************************* TRIANGULATION ALGORITHMS ******************/
/******************************************************************************/

int sweep_points(mesher_t *m, int object)
{
    /* STAGE 1. Non-convex triangulation */

    /* Initialization */
    mes_t *curr = create_edge(m, m->vinit + 0, m->vinit + 1);
    if (curr == NULL) FAILED("sweep_contour");
    LIST_INIT(&m->convx);
    LIST_REATTACH(&m->convx, curr);

    /* Loop through all vertices of selected contour */
    for (int i = 0; i < m->nv; i++)
    {
        mvs_t *v = m->s[i];

        if (v->object != object) continue;

        DEBUG_POINTF("sweeping point %i", v->index);

        /* Find edge directly below current point */
        if (curr->v1->x > v->x)
        {
            /* Move left along the hull */
            while (1)
            {
                curr = curr->prev;
                float dx1 = curr->v1->x - v->x;
                float dx2 = curr->v2->x - v->x;
                if (dx1 * dx2 <= 0 && (dx1 != 0 || dx2 != 0)) break;
            }
        }
        else
        if (curr->v2->x < v->x)
        {
            /* Move right along the hull */
            while (1)
            {
                curr = curr->next;
                float dx1 = curr->v1->x - v->x;
                float dx2 = curr->v2->x - v->x;
                if (dx1 * dx2 <= 0 && (dx1 != 0 || dx2 != 0)) break;
            }
        }

        if (fabsf(curr->v1->x - v->x) <= EPSILON)
            if (fabsf(curr->v1->y - v->y) <= EPSILON)
                FAILED("sweep: dup points");

        if (fabsf(curr->v2->x - v->x) <= EPSILON)
            if (fabsf(curr->v2->y - v->y) <= EPSILON)
                FAILED("sweep: dup points");

        /* Create two new edges (left and right of current point) */
        mes_t *L = create_edge(m, curr->v1, v);
        mes_t *R = create_edge(m, v, curr->v2);
        if (L == NULL || R == NULL) FAILED("sweep: create_edge");

        /* Replace found edge in hull with two created ones */
        LIST_DETACH(L);
        LIST_DETACH(R);
        LIST_INS_AFTER(L, curr);
        LIST_INS_AFTER(R, L);
        LIST_REATTACH(&m->eused, curr);

        /* Register triangle on all three edges */
        if (create_triangle(m, L, R, curr) == NULL)
            FAILED("sweep: create_triangle");

        DEBUG_POINT("sweep: make_convex");

        /* If edge is vertical, it must be swept */
        if (fabsf(L->v1->x - L->v2->x) <= EPSILON)
        {
            L = make_convex(m, L->prev, L, L);
            if (L == NULL) FAILED("sweep: make_convex");
        }
        if (fabsf(R->v1->x - R->v2->x) <= EPSILON)
        {
            R = make_convex(m, R, R->next, R);
            if (L == NULL) FAILED("sweep: make_convex");
        }

        while (L->prev != &m->convx)
        {
            mes_t *tmp = make_convex90(m, L->prev, L, L);
            if (tmp == NULL) FAILED("sweep: make_convex90");
            if (tmp == L) break;
            L = tmp;
        }

        while (R->next != &m->convx)
        {
            mes_t *tmp = make_convex90(m, R, R->next, R);
            if (tmp == R) break;
            if (tmp == NULL) FAILED("sweep: make_convex90");
            R = tmp;
        }

        curr = R; /* Could be L too, no point guessing data characteristics */

        if (L == NULL || R == NULL)
            FAILED("sweep: make_convex");
    }

    /* STAGE 2. Complete triangulation to convex */

    bool done = true;
    while (done)
    {
        done = false;
        mes_t *e1 = m->convx.next;
        mes_t *e2 = e1->next;
        while (e1 != &m->convx && e2 != &m->convx)
        {
            DEBUG_POINT("sweep finishing");
            e1 = make_convex(m, e1, e2, e2);
            if (e1 == NULL) FAILED("sweep finishing: make_convex90");
            if (e1 != e2) done = true;
            e2 = e1->next;
        }
    }

    while (!LIST_EMPTY(&m->convx))
    {
        mes_t *e = m->convx.next;
        LIST_DETACH(e);
        LIST_ATTACH(&m->eused, e);
    }

    return MESHER_DONE;
}

int remove_excess_triangles(mesher_t *m)
{
    DEBUG_POINT("removing triangles");

    mts_t root; /* Root of the formed list */
    LIST_INIT(&root);

    /* Add the first triangle with negative sign (helper=0) */
    v2e_t *l = m->vinit[0].edges.next;
    if (l == &m->vinit[0].edges) FAILED("remove_excess_triangles");
    if (l->edge->tr[0] == NULL) FAILED("remove_excess_triangles");
    l->edge->tr[0]->helper = 0;
    LIST_REATTACH(&root, l->edge->tr[0]);

    mts_t *t = root.next;
    while (t != &root)
    {
        for (int i = 0; i < 3; i++)
        {
            mts_t *neighbor = t->edge[i]->tr[0] == t ? t->edge[i]->tr[1] : t->edge[i]->tr[0];
            if (neighbor == NULL) continue;
            if (neighbor->helper >= 0) continue;
            neighbor->helper = IS_CONTOUR_EDGE(t->edge[i]) ? t->helper ^ 1 : t->helper;
            LIST_DETACH(neighbor);
            LIST_INS_LAST(&root, neighbor);
        }
        mts_t *tmp = t;
        t = t->next;

        /* Delete, or return to the regular list */
        if (tmp->helper == 0)
            free_triangle(m, tmp, true); else
            LIST_REATTACH(&m->tused, tmp);
    }

    return MESHER_DONE;
}

mes_t *make_convex(mesher_t *m, mes_t *e1, mes_t *e2, mes_t *ret_default)
{
    float d[2][2];
    VECSUB(d[0], &e1->v2->x, &e1->v1->x);
    VECSUB(d[1], &e2->v2->x, &e2->v1->x);
    float cross = VECCROSS(d[0], d[1]);
    if (cross <= 0) return ret_default;

    mes_t *N = create_edge(m, e1->v1, e2->v2);
    if (N == NULL) return NULL;
    LIST_DETACH(N);
    LIST_INS_AFTER(N, e2);
    LIST_REATTACH(&m->eused, e1);
    LIST_REATTACH(&m->eused, e2);
    if (create_triangle(m, e1, e2, N) == NULL)
        return NULL;
    return N;
}

mes_t *make_convex90(mesher_t *m, mes_t *e1, mes_t *e2, mes_t *ret_default)
{
    float d[2][2];
    VECSUB(d[0], &e1->v2->x, &e1->v1->x);
    VECSUB(d[1], &e2->v2->x, &e2->v1->x);
    float l1 = VECLEN(d[0]);
    float l2 = VECLEN(d[1]);
    l1 = 1.0f / l1;
    l2 = 1.0f / l2;
    float as = VECCROSS(d[0], d[1]) * l1 * l2;
    float ac = VECDOT(d[0], d[1]) * l1 * l2;
    if (as < 0) return ret_default;
    if (ac > 0) return ret_default;

    mes_t *N = create_edge(m, e1->v1, e2->v2);
    if (N == NULL) return NULL;
    LIST_DETACH(N);
    LIST_INS_AFTER(N, e2);
    LIST_REATTACH(&m->eused, e1);
    LIST_REATTACH(&m->eused, e2);
    if (create_triangle(m, e1, e2, N) == NULL)
        return NULL;
    return N;
}

/******************************************************************************/
/********************************* CONSTRAINT HANDLING ***********************/
/******************************************************************************/

int find_triangles_track(mesher_t *m, mvs_t *v1, mvs_t *v2, mes_t *root)
{
    mts_t *tcurr = NULL;
    mes_t *ecurr = NULL;

    (void)m;

    DEBUG_POINTF2("find track p%i->p%i", v1->index, v2->index);

    /* Find triangle and its edge opposite to v1 that intersects segment v1-v2 */
    for (v2e_t *v2l = v1->edges.next; v2l != &v1->edges && tcurr == NULL; v2l = v2l->next)
    {
        /* Loop through triangles on current edge */
        for (int i = 0; i < 2 && tcurr == NULL; i++)
        {
            mts_t *t = v2l->edge->tr[i];
            if (t == NULL) continue;
            mes_t *e = OPPOSITE_EDGE(t, v1);
            if (!lines_has_common_point(&v1->x, &v2->x, &e->v1->x, &e->v2->x)) continue;
            tcurr = t;
            ecurr = e;
        }
    }

    if (tcurr == NULL) FAILED("find_triangles_track #1");
    tcurr->helper = -2;
    while (true)
    {
        if (ecurr->tr[1] == NULL) FAILED("find_triangles_track #2");
        if (ecurr->tr[1] == tcurr) SWAP(mts_t *, ecurr->tr[0], ecurr->tr[1]);
        LIST_DETACH(ecurr);
        LIST_INS_LAST(root, ecurr);
        tcurr = ecurr->tr[1];
        if (tcurr->helper == -2) FAILED("find_triangles_track #3");
        tcurr->helper = -2;
        if (OPPOSITE_VERT(tcurr, ecurr) == v2) break;
        mes_t *e1 = TRI_SECOND_EDGE(tcurr, ecurr);
        mes_t *e2 = TRI_THIRD_EDGE(tcurr, ecurr);
        if (lines_has_common_point(&v1->x, &v2->x, &e1->v1->x, &e1->v2->x))
            ecurr = e1;
        else
        if (lines_has_common_point(&v1->x, &v2->x, &e2->v1->x, &e2->v2->x))
            ecurr = e2;
        else
            FAILED("find_triangles_track #4");
    }

    return MESHER_DONE;
}

int triangulate_hole(mesher_t *m, mes_t *cntr, mes_t *base)
{
    if (cntr->next == cntr)
    {
        LIST_REATTACH(&m->eused, cntr);
        return MESHER_DONE;
    }

    /* If the contour has only 2 edges, form a triangle */
    if (cntr->next->next == cntr)
    {
        DEBUG_POINTF("make triangle on e%i", base->index);
        mts_t *t = create_triangle(m, cntr, cntr->next, base);
        if (t == NULL) FAILED("triangulate_holl #1");
        /* And return edges from the contour to the mesher */
        LIST_REATTACH(&m->eused, t->edge[0]);
        LIST_REATTACH(&m->eused, t->edge[1]);
        return MESHER_DONE;
    }

    /* Find the closest point from the contour to the base edge */
    DEBUG_POINTF("find closest point to e%i", base->index);

    mes_t *closest_edge = NULL;
    mvs_t *closest_vert = NULL;
    float closest_proj = 0; /* Unnormalized distance */

    float base_dir[2]; /* Direction vector */
    float orth[2]; /* Orthogonal vector to the base vector */
    VECSUB(base_dir, &base->v2->x, &base->v1->x);
    orth[0] = +base_dir[1];
    orth[1] = -base_dir[0];

    for (mes_t *e = cntr; e->next != cntr; e = e->next)
    {
        mvs_t *v = EDGES_COMMON_VERT(e, e->next);
        float vvec[2];
        VECSUB(vvec, &v->x, &base->v1->x);
        float proj = fabsf(VECDOT(orth, vvec));
        if (closest_edge == NULL || proj < closest_proj)
        {
            closest_proj = proj;
            closest_edge = e;
            closest_vert = v;
        }
    }

    if (closest_vert == base->v1 || closest_vert == base->v2)
        FAILED("triangulate_holl #2");

    /* Form a triangle on the base edge and the found point */
    mes_t *L = find_edge(base->v1, closest_vert);
    if (L == NULL)
        L = create_edge(m, base->v1, closest_vert);
    mes_t *R = find_edge(closest_vert, base->v2);
    if (R == NULL)
        R = create_edge(m, closest_vert, base->v2);
    if (L == NULL || R == NULL) FAILED("triangulate_holl #3");
    DEBUG_POINTF2("make triangle on e%i and p%i", base->index, closest_vert->index);
    mts_t *t = create_triangle(m, base, L, R);
    if (t == NULL) FAILED("triangulate_holl #4");

    /* Run the function recursively with base edges L and R */
    mes_t *new_cntr1_beg = cntr;
    mes_t *new_cntr1_end = closest_edge;
    mes_t *new_cntr2_beg = closest_edge->next;
    mes_t *new_cntr2_end = cntr->prev;
    new_cntr1_beg->prev = new_cntr1_end;
    new_cntr1_end->next = new_cntr1_beg;
    new_cntr2_beg->prev = new_cntr2_end;
    new_cntr2_end->next = new_cntr2_beg;

    int res = triangulate_hole(m, new_cntr1_beg, L);
    if (res != MESHER_DONE) return res;

    res = triangulate_hole(m, new_cntr2_beg, R);
    if (res != MESHER_DONE) return res;

    return MESHER_DONE;
}

int insert_fixed_edge(mesher_t *m, mvs_t *v1, mvs_t *v2)
{
    mes_t track;
    LIST_INIT(&track);
    int res = find_triangles_track(m, v1, v2, &track);
    if (res != MESHER_DONE) return res;

    /* Form two contours from edges describing the void */
    mes_t *cntr1 = find_edge(v1, track.next->v1);
    mes_t *cntr2 = find_edge(v1, track.next->v2);
    LIST_DETACH(cntr1); LIST_INIT(cntr1);
    LIST_DETACH(cntr2); LIST_INIT(cntr2);
    for (mes_t *e = track.next; e != &track; e = e->next)
    {
        mts_t *t = e->tr[1];
        mes_t *e2dn = TRI_SECOND_EDGE(t, e);
        mes_t *e3rd = TRI_THIRD_EDGE(t, e);
        mes_t *c2nd = e2dn == e->next ? NULL : (EDGES_CONNECTED(cntr1, e2dn) ? cntr1 : cntr2);
        mes_t *c3rd = e3rd == e->next ? NULL : (EDGES_CONNECTED(cntr1, e3rd) ? cntr1 : cntr2);
        if (c2nd != NULL) LIST_REATTACH(c2nd, e2dn);
        if (c3rd != NULL) LIST_REATTACH(c3rd, e3rd);
        if (c2nd == cntr1 || c3rd == cntr1) cntr1 = cntr1->next;
        if (c2nd == cntr2 || c3rd == cntr2) cntr2 = cntr2->next;
    }
    cntr1 = cntr1->next;
    cntr2 = cntr2->next;

    DEBUG_POINTF2("remove track v%i->v%i triangles", v1->index, v2->index);

    /* Remove interfering triangles */
    for (mes_t *e = track.next; e != &track; e = e->next)
    {
        if (e->tr[1] != NULL) free_triangle(m, e->tr[1], false);
        if (e->tr[0] != NULL) free_triangle(m, e->tr[0], false);
    }

    /* Remove track edges that are no longer needed */
    while (!LIST_EMPTY(&track))
    {
        if (IS_CONTOUR_EDGE(track.next))
            FAILED("Contours intersect");
        free_edge(m, track.next);
    }

    /* Check contours for integrity */
    mvs_t *v = v1;
    for (mes_t *e = cntr1; ; e = e->next)
    {
        if (!EDGE_HAS_VERT(e, v)) FAILED("insert_fixed_edge #1");
        v = EDGE_SECOND_VERT(e, v);
        if (e->next != cntr1) continue;
        if (v != v2) FAILED("insert_fixed_edge #2");
        break;
    }
    v = v1;
    for (mes_t *e = cntr2; ; e = e->next)
    {
        if (!EDGE_HAS_VERT(e, v)) FAILED("insert_fixed_edge #1");
        v = EDGE_SECOND_VERT(e, v);
        if (e->next != cntr2) continue;
        if (v != v2) FAILED("insert_fixed_edge #2");
        break;
    }

    /* Create the inserted edge */
    DEBUG_POINTF2("insert edge v%i->v%i triangles", v1->index, v2->index);
    mes_t *ins = create_edge(m, v1, v2);
    if (ins == NULL) FAILED("insertion");

    /* Triangulate the hole formed after removal */
    res = triangulate_hole(m, cntr1, ins);
    if (res != MESHER_DONE) return res;

    res = triangulate_hole(m, cntr2, ins);
    if (res != MESHER_DONE) return res;

    return MESHER_DONE;
}

int handle_constraints(mesher_t *m, int object)
{
    for (int i = 0; i < m->nv; i++)
    {
        if (m->v[i].object != object) continue;
        if (find_edge(&m->v[i], m->v[i].prev_in_contour) != NULL) continue;
        int res = insert_fixed_edge(m, &m->v[i], m->v[i].prev_in_contour);
        if (res != MESHER_DONE) return res;
    }
    return MESHER_DONE;
}

/******************************************************************************/
/********************************* OPTIMIZATION ******************************/
/******************************************************************************/

int flip_edge(mesher_t *m, mes_t *e)
{
    mts_t *t0 = e->tr[0];
    mts_t *t1 = e->tr[1];
    mes_t *a = TRI_SECOND_EDGE(t0, e);
    mes_t *b = TRI_THIRD_EDGE(t0, e);
    mes_t *c = TRI_SECOND_EDGE(t1, e);
    mes_t *d = TRI_THIRD_EDGE(t1, e);
    if (!EDGE_HAS_VERT(a, e->v1)) SWAP(mes_t *, a, b);
    if (!EDGE_HAS_VERT(c, e->v1)) SWAP(mes_t *, c, d);
    mvs_t *A = EDGES_COMMON_VERT(a, b);
    mvs_t *B = EDGES_COMMON_VERT(c, d);

    DEBUG_POINTF("flip edge %i", e->index);

    mts_t t0copy = *t0;
    mts_t t1copy = *t1;
    mes_t ecopy = *e;
    free_triangle(m, t0, false);
    free_triangle(m, t1, false);
    change_edge(m, e, A, B);
    t0 = create_triangle(m, a, c, e);
    t1 = create_triangle(m, b, d, e);
    if (t0 == NULL || t1 == NULL) FAILED("flip_edge");

    /* Restore fields after recreation */
    t0->helper = t0copy.helper;
    t1->helper = t1copy.helper;
    t0->cc = ecopy.alt_cc[0];
    t1->cc = ecopy.alt_cc[1];
    e->alt_cc[0] = t1copy.cc; /* flip copy! */
    e->alt_cc[1] = t0copy.cc;

    return MESHER_DONE;
}

int optimize(mesher_t *m, mes_t *e, int deep)
{
    if (deep <= 0 || e->tr[1] == NULL) return MESHER_DONE;
    if (IS_CONTOUR_EDGE(e)) return MESHER_DONE;
    mvs_t *o0 = OPPOSITE_VERT(e->tr[0], e);
    mvs_t *o1 = OPPOSITE_VERT(e->tr[1], e);

    /* Check quadrilateral for convexity (concave ones are already Delaunay optimal) */
    if (!is_convex_quad(e->v1, o0, e->v2, o1)) return MESHER_DONE;

    bool done1 = true;
    if (e->tr[0]->cc.radius == 0.0f) done1 &= calc_circumcircle(&e->v1->x, &o0->x, &e->v2->x, &e->tr[0]->cc);
    if (e->tr[1]->cc.radius == 0.0f) done1 &= calc_circumcircle(&e->v1->x, &o1->x, &e->v2->x, &e->tr[1]->cc);

    bool done2 = true;
    if (e->alt_cc[0].radius == 0.0f) done2 &= calc_circumcircle(&o0->x, &e->v1->x, &o1->x, &e->alt_cc[0]);
    if (e->alt_cc[1].radius == 0.0f) done2 &= calc_circumcircle(&o0->x, &e->v2->x, &o1->x, &e->alt_cc[1]);

    if (!done2)
        return MESHER_DONE;

    if (done1 && done2)
        if (e->alt_cc[0].radius + e->alt_cc[1].radius >= e->tr[0]->cc.radius + e->tr[1]->cc.radius)
            return MESHER_DONE;

    int res = flip_edge(m, e);
    if (res != MESHER_DONE) return res;

    deep--;
    if (deep == 0) return MESHER_DONE;
    optimize(m, TRI_SECOND_EDGE(e->tr[0], e), deep);
    optimize(m, TRI_SECOND_EDGE(e->tr[1], e), deep);
    optimize(m, TRI_THIRD_EDGE(e->tr[0], e), deep);
    optimize(m, TRI_THIRD_EDGE(e->tr[1], e), deep);
    return MESHER_DONE;
}

int optimize_all(mesher_t *m, int deep, int object)
{
    mes_t *e = m->eused.next;
    while (e != &m->eused)
    {
        mes_t *opt = e;
        e = e->next;
        if (opt->v1->object != object) continue;
        int res = optimize(m, opt, deep);
        if (res != MESHER_DONE) return res;
    }
    return MESHER_DONE;
}

/******************************************************************************/
/********************************* PREPROCESSING *****************************/
/******************************************************************************/

int prepare_triangulation_objects(mesher_t *m)
{
    int res = 0;
    int16_t cont2obj[256];
    for (int i = 0; i < 256; i++)
        cont2obj[i] = -1;
    for (int i = 0; i < m->nv; i++)
    {
        if (m->v[i].contour >= 256) return -1;
        if (m->v[i].is_hole) continue;
        int c = m->v[i].contour;
        if (cont2obj[c] == -1)
            cont2obj[c] = res++;
    }
    for (int i = 0; i < m->nv; i++)
        if (m->v[i].is_hole)
        {
            if (m->v[i].nested_to < 0 || m->v[i].nested_to >= 256) return -1;
            m->v[i].object = cont2obj[m->v[i].nested_to];
        }
        else
        {
            m->v[i].object = cont2obj[m->v[i].contour];
        }
    return res;
}

int fix_contours_bugs(mesher_t *m)
{
    /* Let's try to fight duplicate points */
    bool need_resorting = false;
    for (int i = 0; i < m->nv - 1; i++)
    {
        mvs_t *v1 = m->s[i];
        mvs_t *v2 = m->s[i + 1];
        float dx = v1->x - v2->x;
        float dy = v1->y - v2->y;
        if (fabsf(dx) > EPSILON || fabsf(dy) > EPSILON) continue;

        /* Found duplicates. Let's try to separate points */
        DEBUG_POINTF2("separate p%i and p%i", v1->index, v2->index);
        float v1dir[2][2]; /* Direction from point toward its neighbors in contour */
        float v2dir[2][2];
        float delta[2][2]; /* Movement vector for two points */
        VECSUB(v1dir[0], &v1->prev_in_contour->x, &v1->x); VECSCALE(v1dir[0], v1dir[0], 1e-4f * VECLEN(v1dir[0]));
        VECSUB(v1dir[1], &v1->next_in_contour->x, &v1->x); VECSCALE(v1dir[1], v1dir[1], 1e-4f * VECLEN(v1dir[1]));
        VECSUB(v2dir[0], &v2->prev_in_contour->x, &v2->x); VECSCALE(v2dir[0], v2dir[0], 1e-4f * VECLEN(v2dir[0]));
        VECSUB(v2dir[1], &v2->next_in_contour->x, &v2->x); VECSCALE(v2dir[1], v2dir[1], 1e-4f * VECLEN(v2dir[1]));
        VECADD(delta[0], v1dir[0], v1dir[1]);
        VECADD(delta[1], v2dir[0], v2dir[1]);
        VECADD(&v1->x, &v1->x, delta[0]);
        VECADD(&v2->x, &v2->x, delta[1]);
        need_resorting = true;
    }
    /* Sort vertex array by y coordinate */
    if (need_resorting)
        qsort(m->s, m->nv, sizeof(mvs_t *), mvs_sorting_fn);

    /* Try to fight contour twists */
    for (int i = 0; i < m->nv; i++)
    {
        mvs_t *A= m->v + i;
        mvs_t *B = A->next_in_contour;
        mvs_t *C = B->next_in_contour;
        mvs_t *D = C->next_in_contour;
        if (A == B || A == C || A == D) continue;
        float arg1, arg2;
        if (!lines_cross_args(A, B, C, D, &arg1, &arg2)) continue;
        if (!(arg1 > 0.0f && arg1 < 1.0f && arg2 > 0.0f && arg2 < 1.0f)) continue;
        DEBUG_POINTF2("untangle p%i and p%i", B->index, C->index);
        A->next_in_contour = C;
        C->next_in_contour = B;
        B->next_in_contour = D;
        C->prev_in_contour = A;
        B->prev_in_contour = C;
        D->prev_in_contour = B;
    }

    return MESHER_DONE;
}

void make_triangles_ccw(mesher_t *mesh)
{
    for (mts_t *t = mesh->tused.next; t != &mesh->tused; t = t->next)
    {
        mvs_t *v1, *v2, *v3;
        v1 = EDGES_COMMON_VERT(t->edge[1], t->edge[0]);
        v2 = EDGES_COMMON_VERT(t->edge[1], t->edge[2]);
        v3 = EDGES_COMMON_VERT(t->edge[0], t->edge[2]);
        float d1[2], d2[2];
        VECSUB(d1, &v2->x, &v3->x);
        VECSUB(d2, &v3->x, &v1->x);
        if (VECCROSS(d1, d2) < 0)
            SWAP(mes_t *, t->edge[0], t->edge[2]);
    }
}

/******************************************************************************/
/********************************* MAIN MESHER ENTRY POINT ******************/
/******************************************************************************/

int mesher(mesher_t *m, int deep)
{
    int res = fix_contours_bugs(m);
    if (res != MESHER_DONE) return res;

    int nobjects = prepare_triangulation_objects(m);
    if (nobjects <= 0) FAILED("get_triangulation_objects");

    for (int object = 0; object < nobjects; object++)
    {
        /* Unconstrained triangulation */
        res = sweep_points(m, object);
        if (res != MESHER_DONE) return res;

        /* Mesh optimization */
        res = optimize_all(m, deep, object);
        if (res != MESHER_DONE) return res;

        /* Structural segment insertion */
        res = handle_constraints(m, object);
        if (res != MESHER_DONE) return res;

        /* Removal of excess triangles */
        res = remove_excess_triangles(m);
        if (res != MESHER_DONE) return res;

        /* Mesh optimization */
        res = optimize_all(m, deep, object);
        if (res != MESHER_DONE) return res;
    }
    make_triangles_ccw(m);
    return MESHER_DONE;
}

/******************************************************************************/
/********************************* UTILITY FUNCTIONS *************************/
/******************************************************************************/

int debug_check_for_corrupt_lists(mesher_t *m)
{
    int limit = 1000000;
    for (mes_t *e = m->eused.next; e != &m->eused; e = e->next)
        if (limit-- <= 0)
        {
            TTF_BREAKPOINT;
            FAILED("CORRUPT eused");
        }
    for (mts_t *t = m->tused.next; t != &m->tused; t = t->next)
        if (limit-- <= 0)
        {
            TTF_BREAKPOINT;
            FAILED("CORRUPT tused");
        }
    return MESHER_DONE;
}
