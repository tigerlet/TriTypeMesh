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

#include "TriTypeMesh.h"
#include "ttf_parser.h"
#include "ttf_mesher.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

int ttf_load_from_file(const char *filename, ttf_t **output, bool headers_only)
{
    FILE *f;
    int result;
    uint8_t *data;
    int size;
    uint32_t sfntVersion; /* 0x00010000 or 0x4F54544F ('OTTO') */

    data = NULL;
    *output = NULL;

    /* open file and get it size */
    f = fopen(filename, "rb");
    if (f == NULL) return TTF_ERR_OPEN;
    if (fread(&sfntVersion, 1, 4, f) != 4) {
        fclose(f);
        return TTF_ERR_FMT;
    }
    if (big32toh(sfntVersion) != 0x00010000) {
        fclose(f);
        return TTF_ERR_FMT;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return TTF_ERR_FMT;
    }
    size = ftell(f);
    if (size <= 0 || size >= (TTF_MAX_FILE * 1024 * 1024)) {
        fclose(f);
        return TTF_ERR_SIZE;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return TTF_ERR_FMT;
    }

    /* allocate memory to file content */
    data = (uint8_t *)malloc(size);
    if (data == NULL) {
        fclose(f);
        return TTF_ERR_NOMEM;
    }

    /* read file content */
    if (fread(data, 1, size, f) != (size_t)size) {
        free(data);
        fclose(f);
        return TTF_ERR_FMT;
    }

    fclose(f);
    result = ttf_load_from_mem(data, size, output, headers_only);
    free(data);

    if (*output != NULL)
        try_strdup(filename, (char **)&(*output)->filename);

    return result;
}

int ttf_find_glyph(const ttf_t *ttf, uint32_t utf32)
{
    if (ttf->nchars == 0) return -1;
    if (ttf->nchars == 1) return ttf->chars[0] == utf32 ? 0 : -1;

    /* range half division algorithm */
    /* searching with O(log2(N)) */

    int lsi = 0; /* left side index */
    int rsi = ttf->nchars - 1; /* right side index */

    /* trivial cases */
    if (ttf->chars[lsi] == utf32) return ttf->char2glyph[lsi];
    if (ttf->chars[rsi] == utf32) return ttf->char2glyph[rsi];

    /* loop */
    while (rsi - lsi > 1)
    {
        uint32_t mid = (lsi + rsi) / 2u;
        if (ttf->chars[mid] == utf32)
            return ttf->char2glyph[mid];
        if (ttf->chars[mid] > utf32)
            rsi = mid; else
            lsi = mid;
    }
    return -1;
}

int ttf_glyph2mesh(ttf_glyph_t *glyph, ttf_mesh_t **output, uint8_t quality, int features)
{
    ttf_outline_t *o;
    mesher_t *mesh;
    ttf_mesh_t *out;
    int res;

    *output = NULL;
    if (glyph->outline == NULL)
        return TTF_ERR_NO_OUTLINE;

    if (quality < 8) quality = 8;
    if (quality > 128) quality = 128;

    /* Create outline and mesher */
    o = ttf_linear_outline(glyph, quality);
    if (o == NULL) return TTF_ERR_NOMEM;
    if (o->total_points < 3)
    {
        ttf_free_outline(o);
        return TTF_ERR_NO_OUTLINE;
    }
    mesh = create_mesher(o);
    if (mesh == NULL)
    {
        ttf_free_outline(o);
        return TTF_ERR_NOMEM;
    }

    /* Start mesher */
    res = mesher(mesh, 128);
    if (res == MESHER_FAIL) goto failed;
    if (res == MESHER_WARN && (features & TTF_FEATURE_IGN_ERR) == 0) goto failed;

    /* Count number of triangles */
    int nt = 0;
    for (mts_t *t = mesh->tused.next; t != &mesh->tused; t = t->next)
        nt++;

    /* Create output object */
    out = (ttf_mesh_t *)calloc(
        /* this */  sizeof(ttf_mesh_t) +
        /* vert */  mesh->nv * 2 * sizeof(float) +
        /* faces */ nt * 3 * sizeof(int), 1);
    if (out == NULL)
    {
        ttf_free_outline(o);
        free_mesher(mesh);
        return TTF_ERR_NOMEM;
    }
    out->nvert = mesh->nv;
    out->nfaces = 0;
    out->outline = o;
    *(void **)&out->vert = out + 1;
    *(void **)&out->faces = &out->vert[out->nvert];

    /* Fill output object */
    for (int i = 0; i < mesh->nv; i++)
    {
        out->vert[i].x = mesh->v[i].x;
        out->vert[i].y = mesh->v[i].y;
    }
    for (mts_t *t = mesh->tused.next; t != &mesh->tused; t = t->next)
    {
        mvs_t *v1, *v2, *v3;
        float d1[2], d2[2];
        if (IS_CONTOUR_EDGE(t->edge[1]))
            SWAP(mes_t *, t->edge[0], t->edge[1])
        else
        if (IS_CONTOUR_EDGE(t->edge[2]))
            SWAP(mes_t *, t->edge[0], t->edge[2])
        v1 = EDGES_COMMON_VERT(t->edge[0], t->edge[1]);
        v2 = EDGES_COMMON_VERT(t->edge[0], t->edge[2]);
        v3 = EDGES_COMMON_VERT(t->edge[1], t->edge[2]);
        VECSUB(d1, &v1->x, &v2->x);
        VECSUB(d2, &v1->x, &v3->x);
        if (VECCROSS(d1, d2) < 0)
            SWAP(mvs_t *, v1, v2);
        out->faces[out->nfaces].v1 = v1 - mesh->v;
        out->faces[out->nfaces].v2 = v2 - mesh->v;
        out->faces[out->nfaces].v3 = v3 - mesh->v;
        out->nfaces++;
    }

    *output = out;
    free_mesher(mesh);
    return TTF_DONE;

failed:
    ttf_free_outline(o);
    free_mesher(mesh);
    return TTF_ERR_MESHER;
}

void ttf_free_mesh(ttf_mesh_t *mesh)
{
    if (mesh == NULL) return;
    free(mesh->outline);
    free(mesh);
}

void ttf_free_mesh3d(ttf_mesh3d_t *mesh)
{
    if (mesh == NULL) return;
    free(mesh->outline);
    free(mesh);
}

void ttf_free_list(ttf_t **list)
{
    if (list == NULL) return;
    for (int i = 0; list[i] != NULL; i++)
        ttf_free(list[i]);
    free(list);
}

void ttf_free(ttf_t *ttf)
{
    int i;
    if (ttf == NULL) return;
    free(ttf->chars);
    if (ttf->glyphs)
        for (i = 0; i < ttf->nglyphs; i++)
            ttf_free_outline(ttf->glyphs[i].outline);
    #define free_string(s) if (s != empty_string) free((char *)s)
    free_string(ttf->filename         );
    free_string(ttf->names.copyright   );
    free_string(ttf->names.family      );
    free_string(ttf->names.subfamily   );
    free_string(ttf->names.unique_id   );
    free_string(ttf->names.full_name   );
    free_string(ttf->names.version     );
    free_string(ttf->names.ps_name     );
    free_string(ttf->names.trademark   );
    free_string(ttf->names.manufacturer);
    free_string(ttf->names.designer    );
    free_string(ttf->names.description );
    free_string(ttf->names.url_vendor  );
    free_string(ttf->names.url_designer);
    free_string(ttf->names.license_desc);
    free_string(ttf->names.locense_url );
    free_string(ttf->names.sample_text );
    free(ttf);
}

int ttf_load_single_glyph(ttf_t *ttf, int glyph_index, const uint8_t *font_data, int font_size)
{
    pps_t s;
    int result;

    if (!ttf || glyph_index < 0 || glyph_index >= ttf->nglyphs)
        return TTF_ERR_FMT;

    /* Parse table directory to get table pointers */
    memset(&s, 0, sizeof(pps_t));
    result = ttf_extract_tables(font_data, font_size, &s);
    if (result != 0) return result;

    /* Check head table */
    if (s.shead == 0 || big32toh(s.phead->magicNumber) != 0x5F0F3CF5)
        return TTF_ERR_FMT;

    int ilf = big16toh(s.phead->indexToLocFormat);
    if (ilf > 1) return TTF_ERR_FMT;
    int upem = big16toh(s.phead->unitsPerEm);
    if (upem == 0) return TTF_ERR_FMT;
    float scale = 1.0f / upem;

    /* Get glyph offset from loca table */
    uint32_t offset, next_offset;
    if (ilf == 0) {
        if (s.sloca < (ttf->nglyphs + 1) * 2) return TTF_ERR_FMT;
        uint16_t *loca = (uint16_t *)s.ploca;
        offset = (uint32_t)big16toh(loca[glyph_index]) * 2;
        next_offset = (uint32_t)big16toh(loca[glyph_index + 1]) * 2;
    } else {
        if (s.sloca < (ttf->nglyphs + 1) * 4) return TTF_ERR_FMT;
        uint32_t *loca = (uint32_t *)s.ploca;
        offset = big32toh(loca[glyph_index]);
        next_offset = big32toh(loca[glyph_index + 1]);
    }

    if (offset >= (uint32_t)s.sglyf || next_offset > (uint32_t)s.sglyf)
        return TTF_ERR_FMT;
    if (offset == next_offset)
        return TTF_ERR_NO_OUTLINE;

    ttf_glyph_t *glyph = &ttf->glyphs[glyph_index];
    uint8_t *glyf_ptr = (uint8_t *)s.pglyf + offset;
    int glyf_size = (int)(next_offset - offset);

    /* Parse the glyph outline (sets outline, ncontours, npoints, xbounds, ybounds) */
    ttf_glyfh_t hdr;
    memcpy(&hdr, glyf_ptr, sizeof(ttf_glyfh_t));
    conv16(hdr.numberOfContours);

    if (hdr.numberOfContours > 0) {
        result = parse_simple_glyph(glyph, glyph_index, glyf_ptr, glyf_size);
    } else if (hdr.numberOfContours < 0) {
        result = parse_composite_glyph(ttf, glyph, glyf_ptr, glyf_size);
    } else {
        return TTF_ERR_NO_OUTLINE;
    }
    if (result != TTF_DONE) return result;

    /* Scale bounding box to EM units */
    glyph->xbounds[0] *= scale;
    glyph->xbounds[1] *= scale;
    glyph->ybounds[0] *= scale;
    glyph->ybounds[1] *= scale;

    /* Scale outline points */
    for (int j = 0; j < glyph->ncontours; j++)
        for (int k = 0; k < glyph->outline->cont[j].length; k++) {
            glyph->outline->cont[j].pt[k].x *= scale;
            glyph->outline->cont[j].pt[k].y *= scale;
        }

    /* Parse hmtx for advance width and side bearings */
    if (s.shmtx > 0) {
        int numberOfHMetrics = big16toh(s.phhea->numberOfHMetrics);
        int idx = glyph_index < numberOfHMetrics ? glyph_index : numberOfHMetrics - 1;
        uint8_t *hmtx = (uint8_t *)s.phmtx + idx * 4;
        uint16_t advance = big16toh(*(uint16_t *)hmtx);
        int16_t lsb = (int16_t)big16toh(*(uint16_t *)(hmtx + 2));
        glyph->advance = advance * scale;
        glyph->lbearing = lsb * scale;
        glyph->rbearing = glyph->advance - (glyph->lbearing +
                           glyph->xbounds[1] - glyph->xbounds[0]);
    }

    return TTF_DONE;
}

int ttf_glyph2mesh3d(ttf_glyph_t *glyph, ttf_mesh3d_t **output, uint8_t quality, int features, float depth)
{
    ttf_mesh_t *mesh2d;
    int res;

    *output = NULL;

    /* Step 1: generate 2D mesh */
    res = ttf_glyph2mesh(glyph, &mesh2d, quality, features);
    if (res != TTF_DONE) return res;
    if (mesh2d == NULL) return TTF_ERR_NOMEM;

    const int N = mesh2d->nvert;                /* front verts */
    const int F = mesh2d->nfaces;                /* front triangles */
    const ttf_outline_t *o = mesh2d->outline;     /* linear outline */

    /* Step 2: count side triangles (each contour edge → 1 quad → 2 tris) */
    int sideTris = 0;
    if (o) {
        for (int ci = 0; ci < o->ncontours; ci++)
            if (o->cont[ci].length >= 2)
                sideTris += o->cont[ci].length;   /* one quad per contour edge */
    }

    const int totalVerts = N * 2;
    const int totalFaces = F + F + sideTris * 2;  /* top + bottom + side */

    /* Step 3: build outline-point → mesh-vertex index mapping */
    int *outline2vert = NULL;
    if (o && sideTris > 0) {
        int totalOutlinePts = 0;
        for (int ci = 0; ci < o->ncontours; ci++)
            totalOutlinePts += o->cont[ci].length;

        outline2vert = (int *)malloc(totalOutlinePts * sizeof(int));
        if (outline2vert) {
            int outIdx = 0;
            for (int ci = 0; ci < o->ncontours; ci++) {
                for (int j = 0; j < o->cont[ci].length; j++, outIdx++) {
                    const float ox = o->cont[ci].pt[j].x;
                    const float oy = o->cont[ci].pt[j].y;
                    int best = -1;
                    float bestD = 1e10f;
                    for (int vi = 0; vi < N; vi++) {
                        float dx = mesh2d->vert[vi].x - ox;
                        float dy = mesh2d->vert[vi].y - oy;
                        float d = dx * dx + dy * dy;
                        if (d < bestD) { bestD = d; best = vi; }
                    }
                    outline2vert[outIdx] = (bestD < 1e-6f) ? best : -1;
                }
            }
        }
    }

    /* Step 4: allocate 3D mesh (single contiguous block) */
    const size_t vertBytes = totalVerts * 3 * sizeof(float);
    const size_t faceBytes = totalFaces * 3 * sizeof(int);
    const size_t normBytes = totalFaces * 3 * 3 * sizeof(float);

    ttf_mesh3d_t *mesh3d = (ttf_mesh3d_t *)calloc(
        sizeof(ttf_mesh3d_t) + vertBytes + faceBytes + normBytes, 1);
    if (mesh3d == NULL) {
        free(outline2vert);
        ttf_free_mesh(mesh2d);
        return TTF_ERR_NOMEM;
    }

    mesh3d->nvert  = totalVerts;
    mesh3d->nfaces = totalFaces;
    *(void **)&mesh3d->vert    = (char *)(mesh3d + 1);
    *(void **)&mesh3d->faces   = (char *)mesh3d->vert + vertBytes;
    *(void **)&mesh3d->normals = (char *)mesh3d->faces + faceBytes;

    const float halfDepth = depth * 0.5f;

    /* Step 5: fill front vertices [0 … N-1] at z = +halfDepth */
    for (int i = 0; i < N; i++) {
        mesh3d->vert[i].x = mesh2d->vert[i].x;
        mesh3d->vert[i].y = mesh2d->vert[i].y;
        mesh3d->vert[i].z = halfDepth;
    }

    /* Step 6: fill back vertices [N … 2N-1] at z = -halfDepth */
    for (int i = 0; i < N; i++) {
        mesh3d->vert[N + i].x = mesh2d->vert[i].x;
        mesh3d->vert[N + i].y = mesh2d->vert[i].y;
        mesh3d->vert[N + i].z = -halfDepth;
    }

    int fi = 0; /* face index */

    /* Step 7: top faces (same winding as 2D mesh) */
    for (int i = 0; i < F; i++, fi++) {
        mesh3d->faces[fi].v1 = mesh2d->faces[i].v1;
        mesh3d->faces[fi].v2 = mesh2d->faces[i].v2;
        mesh3d->faces[fi].v3 = mesh2d->faces[i].v3;
    }

    /* Step 8: bottom faces (reversed winding, offset by N) */
    for (int i = 0; i < F; i++, fi++) {
        mesh3d->faces[fi].v1 = mesh2d->faces[i].v1 + N;
        mesh3d->faces[fi].v3 = mesh2d->faces[i].v2 + N;  /* swap v2↔v3 */
        mesh3d->faces[fi].v2 = mesh2d->faces[i].v3 + N;
    }

    /* Step 9: side faces (two triangles per contour edge) */
    if (outline2vert && o) {
        int outIdx = 0;
        for (int ci = 0; ci < o->ncontours; ci++) {
            const int len = o->cont[ci].length;
            if (len < 2) continue;
            for (int j = 0; j < len; j++) {
                const int vi = outline2vert[outIdx + j];
                const int vj = outline2vert[outIdx + (j + 1) % len];
                if (vi < 0 || vj < 0 || vi >= N || vj >= N) continue;

                /* quad (vi, vj) × (front, back) → two triangles */
                mesh3d->faces[fi].v1 = vi;
                mesh3d->faces[fi].v2 = vj;
                mesh3d->faces[fi].v3 = vi + N;
                fi++;

                mesh3d->faces[fi].v1 = vj;
                mesh3d->faces[fi].v2 = vj + N;
                mesh3d->faces[fi].v3 = vi + N;
                fi++;
            }
            outIdx += len;
        }
    }
    mesh3d->nfaces = fi; /* actual face count after skipping bad edges */

    /* Step 10: compute face normals */
    for (int i = 0; i < mesh3d->nfaces; i++) {
        const int v1 = mesh3d->faces[i].v1;
        const int v2 = mesh3d->faces[i].v2;
        const int v3 = mesh3d->faces[i].v3;

        float ux = mesh3d->vert[v2].x - mesh3d->vert[v1].x;
        float uy = mesh3d->vert[v2].y - mesh3d->vert[v1].y;
        float uz = mesh3d->vert[v2].z - mesh3d->vert[v1].z;
        float vx = mesh3d->vert[v3].x - mesh3d->vert[v1].x;
        float vy = mesh3d->vert[v3].y - mesh3d->vert[v1].y;
        float vz = mesh3d->vert[v3].z - mesh3d->vert[v1].z;

        float nx = uy * vz - uz * vy;
        float ny = uz * vx - ux * vz;
        float nz = ux * vy - uy * vx;

        float len = sqrtf(nx * nx + ny * ny + nz * nz);
        if (len > 1e-7f) { nx /= len; ny /= len; nz /= len; }
        else             { nx = 0; ny = 0; nz = 1; }

        mesh3d->normals[i * 3 + 0].x = nx;
        mesh3d->normals[i * 3 + 0].y = ny;
        mesh3d->normals[i * 3 + 0].z = nz;
        mesh3d->normals[i * 3 + 1] = mesh3d->normals[i * 3 + 0];
        mesh3d->normals[i * 3 + 2] = mesh3d->normals[i * 3 + 0];
    }

    /* Transfer outline ownership */
    mesh3d->outline = mesh2d->outline;
    mesh2d->outline = NULL;
    ttf_free_mesh(mesh2d);
    free(outline2vert);

    *output = mesh3d;
    return TTF_DONE;
}

int ttf_export_to_obj(ttf_t *ttf, const char *file_name, uint8_t quality)
{
    FILE *f = fopen(file_name, "w");
    if (f == NULL) return TTF_ERR_OPEN;

    /* ---- Header ---- */
    if (fprintf(f, "# OBJ file generated by TriTypeMesh v" TRITYPEMESH_VERSION "\n") < 0)
        { fclose(f); return TTF_ERR_WRITING; }
    if (ttf->names.full_name && ttf->names.full_name[0])
        if (fprintf(f, "# Font: %s\n", ttf->names.full_name) < 0)
            { fclose(f); return TTF_ERR_WRITING; }
    fprintf(f, "\n");

    /* OBJ indices are 1-based and accumulate across the entire file.
     * We maintain separate counters for vertex and normal indices. */
    int vert_offset = 1;
    int norm_offset = 1;

    for (int gi = 0; gi < ttf->nglyphs; gi++)
    {
        ttf_glyph_t *g = &ttf->glyphs[gi];
        if (g->outline == NULL || g->ncontours <= 0) continue;

        ttf_mesh_t *mesh = NULL;
        int res = ttf_glyph2mesh(g, &mesh, quality, 0);
        if (res != TTF_DONE || mesh == NULL) continue;
        if (mesh->nvert < 3 || mesh->nfaces < 1) {
            ttf_free_mesh(mesh);
            continue;
        }

        /* ---- Object / Group ---- */
        if (g->symbol > 0)
            fprintf(f, "o glyph_%d_U+%04X\n", gi, g->symbol);
        else
            fprintf(f, "o glyph_%d\n", gi);
        /* Disable smoothing across glyphs */
        fprintf(f, "s off\n");

        /* ---- Geometric vertices: v x y z ---- */
        for (int j = 0; j < mesh->nvert; j++)
            if (fprintf(f, "v %.6f %.6f 0.0\n",
                        (double)mesh->vert[j].x,
                        (double)mesh->vert[j].y) < 0)
                { ttf_free_mesh(mesh); fclose(f); return TTF_ERR_WRITING; }

        /* ---- Vertex normals: vn i j k ----
         * The mesher produces CCW triangles; for a flat 2D glyph all
         * face normals point toward +Z.  We emit one vn per face and
         * track the running normal index across the whole file.       */
        for (int j = 0; j < mesh->nfaces; j++)
            if (fprintf(f, "vn 0.0 0.0 1.0\n") < 0)
                { ttf_free_mesh(mesh); fclose(f); return TTF_ERR_WRITING; }

        /* ---- Faces: f v1//vn1 v2//vn2 v3//vn3 ----
         * OBJ uses CCW winding.  All indices are 1-based and refer
         * to the global vertex / normal lists of the entire file.   */
        for (int j = 0; j < mesh->nfaces; j++)
        {
            int v1 = mesh->faces[j].v1 + vert_offset;
            int v2 = mesh->faces[j].v2 + vert_offset;
            int v3 = mesh->faces[j].v3 + vert_offset;
            int n_idx = norm_offset + j;

            if (fprintf(f, "f %d//%d %d//%d %d//%d\n",
                        v1, n_idx, v2, n_idx, v3, n_idx) < 0)
                { ttf_free_mesh(mesh); fclose(f); return TTF_ERR_WRITING; }
        }

        fprintf(f, "\n");
        vert_offset += mesh->nvert;
        norm_offset += mesh->nfaces;
        ttf_free_mesh(mesh);
    }

    fclose(f);
    return TTF_DONE;
}
