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

#ifndef TTF_MESHER_H
#define TTF_MESHER_H

#include "ttf_common.h"
#include "ttf_format.h"
#include "ttf_outline.h"

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
/********************************* MESHER CONSTANTS ***************************/
/******************************************************************************/

/* Mesher result codes */
#define MESHER_DONE 0 /* Mesher completed successfully */
#define MESHER_WARN 1 /* Not all edges on the contour fit into triangles */
#define MESHER_FAIL 2 /* Critical error (in data or algorithm) */
#define MESHER_TRAP 3 /* Mesher finished work by debug request */

/* Triangle relationship macros for efficient navigation */
#define EDGE_HAS_VERT(e, v)        ((e)->v1 == (v) || (e)->v2 == (v))
#define EDGE_SECOND_VERT(e, v)     ((e)->v1 == v ? (e)->v2 : (e)->v1)
#define EDGES_CONNECTED(e1, e2)    (EDGE_HAS_VERT(e1, (e2)->v1) || EDGE_HAS_VERT(e1, (e2)->v2))
#define EDGES_COMMON_VERT(e1, e2)  ((e1)->v1 == (e2)->v1 || (e1)->v1 == (e2)->v2 ? (e1)->v1 : (e1)->v2)
#define TRI_HAS_EDGE(t, e)         ((t)->edge[0] == e || (t)->edge[1] == e || (t)->edge[2] == e)
#define TRI_SECOND_EDGE(t, first)  ((t)->edge[0] == (first) ? (t)->edge[1] : (t)->edge[0])
#define TRI_THIRD_EDGE(t, first)   ((t)->edge[2] == (first) ? (t)->edge[1] : (t)->edge[2])
#define TRI_FIRST_VERT(t)          (EDGES_COMMON_VERT((t)->edge[0], (t)->edge[1]))
#define TRI_SECOND_VERT(t)         (EDGES_COMMON_VERT((t)->edge[1], (t)->edge[2]))
#define TRI_THIRD_VERT(t)          (EDGES_COMMON_VERT((t)->edge[2], (t)->edge[0]))
#define OPPOSITE_EDGE(t, v)        (EDGE_HAS_VERT((t)->edge[0], v) ? (EDGE_HAS_VERT((t)->edge[1], v) ? (t)->edge[2] : (t)->edge[1]) : (t)->edge[0])
#define OPPOSITE_VERT(t, e)        (EDGES_COMMON_VERT(TRI_SECOND_EDGE(t, e), TRI_THIRD_EDGE(t, e)))
#define EDGE1_OF_VERT(t, v)        TRI_SECOND_EDGE(t, OPPOSITE_EDGE(t, v))
#define EDGE2_OF_VERT(t, v)        TRI_THIRD_EDGE(t, OPPOSITE_EDGE(t, v))
#define IS_CONTOUR_EDGE(e)         ((e)->v1->prev_in_contour == (e)->v2 || (e)->v2->prev_in_contour == (e)->v1)

/* Memory sizing macros for efficient allocation */
#define MAXV_TO_MAXT(maxv)  ((maxv - 3) * 2 + 1)  /* Max triangles from max vertices */
#define MAXT_TO_MAXE(maxt)  (maxt * 2 + 1)        /* Max edges from max triangles */

/******************************************************************************/
/********************************* MESHER DATA STRUCTURES ********************/
/******************************************************************************/

/* Forward declarations */
typedef struct mesher_vert_to_edge_link v2e_t;
typedef struct mesher_vertex_struct     mvs_t;
typedef struct mesher_circumcircle      mcc_t;
typedef struct mesher_edge_struct       mes_t;
typedef struct mesher_triangle_struct   mts_t;
typedef struct mesher_struct            mesher_t;

/**
 * @brief Vertex-to-edge link for efficient edge traversal
 * 
 * Each vertex maintains a list of all edges connected to it using
 * these link structures. This allows O(1) edge insertion/removal
 * and efficient traversal of all edges incident to a vertex.
 */
struct mesher_vert_to_edge_link
{
    v2e_t *next;    /* Next link in vertex's edge list */
    v2e_t *prev;    /* Previous link in vertex's edge list */
    mes_t *edge;    /* Referenced edge */
};

/**
 * @brief Mesher vertex with complete topology information
 * 
 * Extended vertex structure that maintains both geometric coordinates
 * and complete topological relationships for triangulation algorithms.
 */
struct mesher_vertex_struct
{
    float x;                    /* X coordinate */
    float y;                    /* Y coordinate */
    bool shd_flag;              /* Shading flag for normal computation */
    int contour;                /* Contour index this vertex belongs to */
    int subglyph;               /* Subglyph order for composite glyphs */
    bool is_hole;               /* True if vertex is part of a hole contour */
    int nested_to;              /* Parent contour index for holes */
    int object;                 /* Triangulation object ID */
    v2e_t edges;                /* Intrusive list of connected edges */
    mvs_t *next_in_contour;     /* Next vertex in contour topology */
    mvs_t *prev_in_contour;     /* Previous vertex in contour topology */
    int index;                  /* Unique vertex index */
};

/**
 * @brief Circumcircle data for Delaunay optimization
 * 
 * Stores circumcircle information used in Delaunay triangulation
 * optimization and edge flipping decisions.
 */
struct mesher_circumcircle
{
    float radius;       /* Circumcircle radius */
    float center[2];    /* Circumcircle center coordinates [x, y] */
};

/**
 * @brief Mesher edge with dual triangle references
 * 
 * Each edge can be shared by at most two triangles. The edge also
 * stores alternative circumcircle data for optimization decisions.
 */
struct mesher_edge_struct
{
    mes_t *next;            /* Next edge in intrusive list */
    mes_t *prev;            /* Previous edge in intrusive list */
    mvs_t *v1;              /* First endpoint vertex */
    mvs_t *v2;              /* Second endpoint vertex */
    mts_t *tr[2];           /* Up to two adjacent triangles */
    mcc_t alt_cc[2];        /* Alternative circumcircles for optimization */
    int index;              /* Unique edge index for debugging */
};

/**
 * @brief Mesher triangle with three forming edges
 * 
 * Triangle structure that references its three forming edges rather
 * than directly storing vertex references. This indirection enables
 * efficient topological operations.
 */
struct mesher_triangle_struct
{
    mts_t *next;        /* Next triangle in intrusive list */
    mts_t *prev;        /* Previous triangle in intrusive list */
    mes_t *edge[3];     /* Three forming edges */
    mcc_t cc;           /* Triangle's circumcircle */
    int helper;         /* Multi-purpose field for algorithms */
};

/**
 * @brief Complete mesher structure with memory pools
 * 
 * The mesher uses pre-allocated memory pools for all dynamic structures
 * to avoid memory fragmentation and enable O(1) allocation/deallocation.
 */
struct mesher_struct
{
    /* Memory pool dimensions */
    int maxv;           /* Maximum number of vertices */
    int maxe;           /* Maximum number of edges */
    int maxt;           /* Maximum number of triangles */
    int nv;             /* Actual number of vertices */
    
    /* Memory pools */
    mvs_t *v;           /* Vertex pool */
    mes_t *e;           /* Edge pool */
    mts_t *t;           /* Triangle pool */
    v2e_t *l;           /* Vertex-edge link pool */
    
    /* Intrusive lists for memory management */
    mes_t efree;        /* Free edge list head */
    mes_t eused;        /* Used edge list head */
    mts_t tfree;        /* Free triangle list head */
    mts_t tused;        /* Used triangle list head */
    v2e_t lfree;        /* Free link list head */
    
    /* Algorithm-specific data */
    mes_t convx;        /* Convex hull edge list for sweeping */
    mvs_t vinit[2];     /* Initialization points below glyph */
    mvs_t **s;          /* Vertex array sorted by Y coordinate */
    
    /* Debug and diagnostics */
    struct {
        int curr_step;      /* Current algorithm step */
        char message[64];   /* Error/debug message */
        int stop_at_step;   /* Step to stop at for debugging */
        bool breakpoint;    /* Whether to trigger breakpoint */
    } debug;
};

/******************************************************************************/
/********************************* MESHER LIFECYCLE ***************************/
/******************************************************************************/

/**
 * @brief Create and initialize a Delaunay triangulation mesher
 * 
 * Sets up a comprehensive triangulation engine for font glyph outlines
 * using a modified Delaunay triangulation algorithm optimized for font
 * rendering. The mesher uses several advanced techniques:
 * 
 * - Linear sweeping algorithm for initial triangulation
 * - Constrained Delaunay triangulation to preserve outline edges
 * - Edge flipping optimization for better triangle quality
 * - Hole detection and proper inside/outside determination
 * - Degenerate case handling for robust font processing
 * 
 * Memory allocation strategy:
 * - Single allocation with careful pointer arithmetic
 * - Pre-calculated memory pools based on theoretical limits
 * - Intrusive doubly-linked lists for O(1) operations
 * 
 * @param outline The linearized outline to triangulate
 * @return Initialized mesher structure or NULL on allocation failure
 */
mesher_t *create_mesher(const ttf_outline_t *outline);

/**
 * @brief Free mesher and all associated memory
 * @param mesher Mesher to free (can be NULL)
 */
void free_mesher(mesher_t *mesher);

/******************************************************************************/
/********************************* GEOMETRIC UTILITIES ***********************/
/******************************************************************************/

/**
 * @brief Test if two line segments have at least one common point
 * 
 * Uses geometric analysis with finite precision considerations.
 * Handles degenerate cases including point-to-point and point-to-line.
 * The result corresponds to geometric intersection at drawing scale.
 * 
 * @param l1p1 First endpoint of first line segment
 * @param l1p2 Second endpoint of first line segment  
 * @param l2p1 First endpoint of second line segment
 * @param l2p2 Second endpoint of second line segment
 * @return true if segments intersect or touch
 */
bool lines_has_common_point(const float *l1p1, const float *l1p2, 
                           const float *l2p1, const float *l2p2);

/**
 * @brief Calculate intersection parameters for two line segments
 * 
 * Solves the intersection of two lines defined by vertex pairs and
 * returns the parametric coordinates of intersection along each line.
 * 
 * @param a1 First vertex of first line
 * @param a2 Second vertex of first line
 * @param b1 First vertex of second line
 * @param b2 Second vertex of second line
 * @param aarg Output parameter for intersection location on first line [0,1]
 * @param barg Output parameter for intersection location on second line [0,1]
 * @return true if lines intersect (not parallel)
 */
bool lines_cross_args(const mvs_t *a1, const mvs_t *a2, const mvs_t *b1, const mvs_t *b2, 
                     float *aarg, float *barg);

/**
 * @brief Test if a quadrilateral is convex
 * 
 * Uses cross product analysis to determine convexity by checking
 * that all internal angles have consistent orientation.
 * 
 * @param A First vertex of quadrilateral
 * @param B Second vertex of quadrilateral  
 * @param C Third vertex of quadrilateral
 * @param D Fourth vertex of quadrilateral
 * @return 1 if quadrilateral is convex, 0 otherwise
 */
int is_convex_quad(const mvs_t *A, const mvs_t *B, const mvs_t *C, const mvs_t *D);

/**
 * @brief Calculate circumcircle of triangle
 * 
 * Computes the circumscribed circle of a triangle using analytic geometry.
 * Used for Delaunay optimization and edge flipping decisions.
 * 
 * @param A First vertex coordinates [x, y]
 * @param B Second vertex coordinates [x, y] 
 * @param C Third vertex coordinates [x, y]
 * @param cc Output circumcircle data
 * @return true if circumcircle could be calculated (non-degenerate triangle)
 */
bool calc_circumcircle(const float A[2], const float B[2], const float C[2], mcc_t *cc);

/******************************************************************************/
/********************************* EDGE AND TRIANGLE MANAGEMENT **************/
/******************************************************************************/

/**
 * @brief Create vertex-to-edge link
 * @param mesher Mesher context
 * @param vertex Vertex to link from
 * @param edge Edge to link to
 * @return New link structure or NULL if no memory available
 */
v2e_t *create_v2e_link(mesher_t *mesher, mvs_t *vertex, mes_t *edge);

/**
 * @brief Create new edge between two vertices
 * 
 * Allocates edge from memory pool and establishes bidirectional
 * vertex-to-edge links for efficient topological navigation.
 * 
 * @param mesher Mesher context
 * @param v1 First endpoint vertex
 * @param v2 Second endpoint vertex
 * @return New edge or NULL if allocation failed
 */
mes_t *create_edge(mesher_t *mesher, mvs_t *v1, mvs_t *v2);

/**
 * @brief Create triangle from three edges
 * 
 * Forms a triangle from three edges and updates triangle references
 * in each edge. Validates edge connectivity before creation.
 * 
 * @param mesher Mesher context
 * @param e1 First edge
 * @param e2 Second edge  
 * @param e3 Third edge
 * @return New triangle or NULL if creation failed
 */
mts_t *create_triangle(mesher_t *mesher, mes_t *e1, mes_t *e2, mes_t *e3);

/**
 * @brief Free edge and remove from topology
 * 
 * Returns edge to free pool and removes all vertex-to-edge links.
 * Only succeeds if edge has no adjacent triangles.
 * 
 * @param mesher Mesher context
 * @param edge Edge to free
 * @return true if edge was successfully freed
 */
bool free_edge(mesher_t *mesher, mes_t *edge);

/**
 * @brief Free triangle and optionally its bare edges
 * 
 * Returns triangle to free pool and updates edge triangle references.
 * Optionally frees edges that become isolated after triangle removal.
 * 
 * @param mesher Mesher context
 * @param triangle Triangle to free
 * @param and_bare_edges Whether to free edges with no remaining triangles
 */
void free_triangle(mesher_t *mesher, mts_t *triangle, bool and_bare_edges);

/**
 * @brief Find existing edge between two vertices
 * @param v1 First vertex
 * @param v2 Second vertex
 * @return Existing edge or NULL if not found
 */
mes_t *find_edge(mvs_t *v1, mvs_t *v2);

/******************************************************************************/
/********************************* TRIANGULATION ALGORITHMS ******************/
/******************************************************************************/

/**
 * @brief Linear sweep triangulation algorithm
 * 
 * Modified linear point sweeping algorithm that creates a convex
 * triangulation without constraints. Points are processed in Y-sorted
 * order with a sweeping polyline approach.
 * 
 * Algorithm phases:
 * 1. Non-convex triangulation with point insertion
 * 2. Convex hull completion
 * 3. Local optimization for needle-like triangles
 * 
 * Complexity approaches linear due to spatial coherence in font data.
 * 
 * @param mesher Mesher context
 * @param object Triangulation object ID to process
 * @return MESHER_DONE on success, error code otherwise
 */
int sweep_points(mesher_t *mesher, int object);

/**
 * @brief Remove excess triangles from convex triangulation
 * 
 * Uses even-odd traversal starting from auxiliary triangles below the
 * glyph to identify and remove triangles outside the font outline.
 * Achieves linear complexity through neighbor-to-neighbor traversal.
 * 
 * @param mesher Mesher context
 * @return MESHER_DONE on success, error code otherwise
 */
int remove_excess_triangles(mesher_t *mesher);

/**
 * @brief Handle structural constraints (contour edges)
 * 
 * Inserts all missing contour edges into the triangulation using
 * the insert_fixed_edge algorithm. This converts the unconstrained
 * triangulation into a constrained one that respects font boundaries.
 * 
 * @param mesher Mesher context
 * @param object Triangulation object ID
 * @return MESHER_DONE on success, error code otherwise
 */
int handle_constraints(mesher_t *mesher, int object);

/**
 * @brief Insert a single structural edge
 * 
 * Complex algorithm that inserts a constrained edge into existing
 * triangulation by:
 * 1. Finding intersected triangles along edge path
 * 2. Removing interfering triangles to create hole
 * 3. Triangulating the hole with the new edge as base
 * 
 * This is one of the most complex functions and critical for stability.
 * 
 * @param mesher Mesher context
 * @param v1 First endpoint vertex
 * @param v2 Second endpoint vertex
 * @return MESHER_DONE on success, error code otherwise
 */
int insert_fixed_edge(mesher_t *mesher, mvs_t *v1, mvs_t *v2);

/**
 * @brief Triangulate hole using recursive algorithm
 * 
 * Constructive algorithm that triangulates a polygonal hole by:
 * 1. Finding closest vertex to base edge
 * 2. Creating triangle with base edge and closest vertex
 * 3. Recursively triangulating resulting sub-holes
 * 
 * @param mesher Mesher context
 * @param contour Circular list of hole boundary edges
 * @param base Base edge for triangulation
 * @return MESHER_DONE on success, error code otherwise
 */
int triangulate_hole(mesher_t *mesher, mes_t *contour, mes_t *base);

/******************************************************************************/
/********************************* OPTIMIZATION ******************************/
/******************************************************************************/

/**
 * @brief Optimize single edge using Delaunay criteria
 * 
 * Analyzes edge and its adjacent triangles for Delaunay optimality.
 * Performs edge flip if it improves triangle quality based on
 * circumcircle criteria. Recursively optimizes affected edges.
 * 
 * @param mesher Mesher context
 * @param edge Edge to optimize
 * @param depth Maximum recursion depth for cascading optimizations
 * @return MESHER_DONE on success, error code otherwise
 */
int optimize(mesher_t *mesher, mes_t *edge, int depth);

/**
 * @brief Flip edge to improve triangulation quality
 * 
 * Performs invariant edge flip transformation:
 * - Removes two triangles sharing the edge
 * - Creates two new triangles with flipped edge
 * - Preserves circumcircle data for continued optimization
 * 
 * @param mesher Mesher context
 * @param edge Edge to flip
 * @return MESHER_DONE on success, error code otherwise
 */
int flip_edge(mesher_t *mesher, mes_t *edge);

/**
 * @brief Optimize entire triangulation mesh
 * 
 * Applies Delaunay optimization to all edges in the triangulation.
 * Uses specified optimization depth to balance quality vs performance.
 * 
 * @param mesher Mesher context
 * @param depth Optimization depth (100+ for maximum quality)
 * @param object Triangulation object ID to optimize
 * @return MESHER_DONE on success, error code otherwise
 */
int optimize_all(mesher_t *mesher, int depth, int object);

/******************************************************************************/
/********************************* PREPROCESSING *****************************/
/******************************************************************************/

/**
 * @brief Prepare independent triangulation objects
 * 
 * Analyzes contour nesting relationships to group vertices into
 * independent triangulation objects. This prevents errors from
 * duplicate points and intersections between unrelated contours.
 * 
 * @param mesher Mesher context
 * @return Number of triangulation objects, or -1 on error
 */
int prepare_triangulation_objects(mesher_t *mesher);

/**
 * @brief Fix common contour problems
 * 
 * Attempts to repair two types of font design errors:
 * 1. Duplicate coordinate points
 * 2. Self-intersecting contour twists
 * 
 * These errors don't affect rasterizers but cause triangulation failure.
 * 
 * @param mesher Mesher context
 * @return MESHER_DONE on success, error code otherwise
 */
int fix_contours_bugs(mesher_t *mesher);

/******************************************************************************/
/********************************* MAIN MESHER ENTRY POINT ******************/
/******************************************************************************/

/**
 * @brief Complete triangulation pipeline
 * 
 * Executes the full triangulation algorithm:
 * 1. Fix contour bugs
 * 2. Prepare triangulation objects
 * 3. For each object:
 *    a. Unconstrained triangulation (sweep)
 *    b. Initial optimization
 *    c. Constraint insertion
 *    d. Excess triangle removal
 *    e. Final optimization
 * 4. Ensure counter-clockwise triangle orientation
 * 
 * @param mesher Mesher context
 * @param depth Optimization depth (recommended: 128)
 * @return MESHER_DONE on success, error code otherwise
 */
int mesher(mesher_t *mesher, int depth);

/******************************************************************************/
/********************************* UTILITY FUNCTIONS *************************/
/******************************************************************************/

/**
 * @brief Find triangles intersected by line segment
 * 
 * Traces path through triangulation along line segment from v1 to v2,
 * collecting all intersected edges. Used by constraint insertion.
 * 
 * @param mesher Mesher context
 * @param v1 Start vertex
 * @param v2 End vertex
 * @param root Output list to collect intersected edges
 * @return MESHER_DONE on success, error code otherwise
 */
int find_triangles_track(mesher_t *mesher, mvs_t *v1, mvs_t *v2, mes_t *root);

/**
 * @brief Create convex triangle from two edges
 * @param mesher Mesher context
 * @param e1 First edge
 * @param e2 Second edge
 * @param ret_default Default return value if no triangle created
 * @return New edge completing triangle, or ret_default
 */
mes_t *make_convex(mesher_t *mesher, mes_t *e1, mes_t *e2, mes_t *ret_default);

/**
 * @brief Create convex triangle with angle constraint
 * @param mesher Mesher context
 * @param e1 First edge
 * @param e2 Second edge
 * @param ret_default Default return value if no triangle created
 * @return New edge completing triangle, or ret_default
 */
mes_t *make_convex90(mesher_t *mesher, mes_t *e1, mes_t *e2, mes_t *ret_default);

/**
 * @brief Ensure all triangles have counter-clockwise orientation
 * @param mesher Mesher context
 */
void make_triangles_ccw(mesher_t *mesher);

/**
 * @brief Debug function to check for corrupted intrusive lists
 * @param mesher Mesher context
 * @return MESHER_DONE if lists are valid, error code otherwise
 */
int debug_check_for_corrupt_lists(mesher_t *mesher);

#ifdef __cplusplus
}
#endif

#endif /* TTF_MESHER_H */
