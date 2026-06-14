TriTypeMesh - TrueType Font to 3D Mesh Converter
============================================

OVERVIEW
--------
TriTypeMesh is a comprehensive C/C++ library that converts TrueType font (.ttf) files into 
2D and 3D meshes suitable for rendering. The library provides a complete pipeline 
from font parsing to mesh generation with sophisticated triangulation algorithms, 
along with a Qt-based GUI application.
![example.png](example.png)
PROJECT STRUCTURE
-----------------

```
TriTypeMesh/
├── TriTypeMesh_lib/              # Core C library
│   ├── ttf_common.h           # Platform detection, math utilities
│   ├── ttf_format.h/c         # TrueType format structures & Unicode ranges
│   ├── ttf_endian.h/c         # Byte order conversion & checksum
│   ├── ttf_parser.h/c         # TTF font parsing & table extraction
│   ├── ttf_outline.h/c        # Outline processing & Bezier linearization
│   ├── ttf_mesher.h/c         # Delaunay triangulation engine
│   ├── ttf_api.c              # Public API implementation
│   └── TriTypeMesh.h             # Library public header
├── TriTypeMesh_gui/              # Qt-based GUI application
│   ├── include/               # GUI header files
│   │   ├── mainwindow.h       # Main window UI
│   │   ├── glwidget.h         # OpenGL rendering widget
│   │   ├── fontmanager.h      # Font management
│   │   ├── MeshViewer3D.h     # 3D mesh viewer
│   │   ├── exportobj.h        # OBJ format exporter
│   │   ├── geombase.h         # Geometry base (CRTP pattern)
│   │   ├── geometry.h         # Mesh geometry data
│   │   ├── vectornd.h         # N-dimensional vector template
│   │   └── visitor.h          # Visitor pattern base
│   ├── main.cpp               # Application entry point
│   ├── mainwindow.cpp         # Main window logic
│   ├── glwidget.cpp           # OpenGL rendering
│   ├── fontmanager.cpp        # Font enumeration
│   ├── MeshViewer3D.cpp       # 3D mesh display
│   └── exportobj.cpp          # OBJ export logic
├── build/                     # Build output directory
├── CMakeLists.txt             # CMake build configuration
├── build_and_run.bat          # One-click build & run (Windows)
├── build_temp.bat             # Temporary build helper
└── run_gui.bat                # Launch pre-built GUI (Windows)
```

ARCHITECTURE
------------

The library is structured in several major components:

1. **TrueType Format Parser** - Parses TTF file structures
2. **Glyph Outline Processor** - Handles Bezier curve linearization
3. **Triangulation Mesher** - Advanced Delaunay-based mesh generation
4. **Font Discovery System** - Cross-platform font enumeration
5. **Output Generators** - SVG, OBJ, and mesh export capabilities
6. **Qt GUI** - Cross-platform desktop interface for font browsing & 3D preview

KEY FEATURES
------------
- Complete TrueType format parser supporting all major tables
- Robust triangulation engine handling complex glyph shapes with holes
- Cross-platform font loading (Windows, Linux, Android)
- Multiple output formats (SVG paths, 2D/3D meshes, OBJ export)
- Qt-based GUI with real-time 3D preview
- Unicode support with proper glyph mapping
- Error handling and validation for malformed fonts
- Self-contained library with no external dependencies except standard C library

MAJOR DATA STRUCTURES
---------------------

### TTF Font Structure (ttf_t)
```c
typedef struct ttf_struct {
    const char *filename;        // Font file path
    ttf_names_t names;          // Font name information
    ttf_head_t head;            // Font header metrics
    ttf_hhea_t hhea;            // Horizontal header metrics
    ttf_os2_t os2;              // OS/2 table data
    int nglyphs;                // Number of glyphs
    ttf_glyph_t *glyphs;        // Glyph array
    int nchars;                 // Number of mapped characters
    uint32_t *chars;            // Character codes
    uint32_t *char2glyph;       // Character to glyph mapping
    uint32_t ubranges[6];       // Unicode range coverage
    uint32_t glyf_csum;         // Glyph table checksum
} ttf_t;
```

### Glyph Structure (ttf_glyph_t)
```c
typedef struct ttf_glyph_struct {
    int index;                  // Glyph index
    uint32_t symbol;            // Unicode symbol
    int ncontours;              // Number of contours
    int npoints;                // Total points in outline
    float xbounds[2];           // X bounding box
    float ybounds[2];           // Y bounding box
    float advance;              // Horizontal advance width
    float lbearing;             // Left side bearing
    float rbearing;             // Right side bearing
    ttf_outline_t *outline;     // Glyph outline data
    bool composite;             // Is composite glyph
} ttf_glyph_t;
```

### Outline Structure (ttf_outline_t)
```c
typedef struct ttf_outline_struct {
    int ncontours;              // Number of contours
    int total_points;           // Total points across all contours
    ttf_contour_t cont[1];      // Contour array (flexible)
} ttf_outline_t;

typedef struct ttf_contour_struct {
    int length;                 // Number of points in contour
    ttf_point_t *pt;            // Points array
    int subglyph_id;            // Source glyph ID for composite glyphs
    int subglyph_order;         // Order in composite glyph
} ttf_contour_t;

typedef struct ttf_point_struct {
    float x, y;                 // Coordinates
    bool onc;                   // On-curve flag
    bool shd;                   // Shading flag for smooth normals
    bool spl;                   // Split point flag
    uint8_t res;                // Reserved/flags
} ttf_point_t;
```

TRUETYPE FORMAT PARSER
----------------------

The parser handles the complete TrueType specification including:

### File Header Structure
- Magic number validation (0x00010000)
- Table directory parsing
- Checksum verification

### Required Tables
- **cmap**: Character to glyph mapping (formats 4 and 12 supported)
- **head**: Font header with global metrics
- **hhea**: Horizontal header metrics
- **hmtx**: Horizontal metrics for each glyph
- **maxp**: Maximum profile limits
- **name**: Naming table with font metadata
- **OS/2**: OS/2 and Windows specific metrics
- **glyf**: Glyph data with simple and composite glyphs
- **loca**: Index to location table

### Glyph Processing
The parser handles both simple and composite glyphs:

#### Simple Glyphs
- Contour endpoint arrays
- Instruction parsing (skipped)
- Flag compression
- Coordinate delta encoding
- On-curve/off-curve point classification

#### Composite Glyphs
- Component glyph references
- Transformation matrices (scale, rotate, translate)
- Recursive component resolution
- Proper coordinate transformation

OUTLINE PROCESSING
------------------

### Bezier Curve Linearization
TrueType fonts use quadratic Bezier curves. The linearization process:

1. **Curve Analysis**: Calculate tangent vectors at endpoints
2. **Angle Calculation**: Determine curve curvature
3. **Point Placement**: Insert intermediate points based on quality setting
4. **Optimization**: Remove degenerate segments and overlapping points

```c
// Quadratic Bezier evaluation
float qbezier(float p0, float p1, float p2, float t) {
    float tt = 1.0f - t;
    return tt * tt * p0 + 2.0f * t * tt * p1 + t * t * p2;
}
```

### Contour Processing
- **Bug Fixing**: Removes degenerate triangles and overlapping points
- **Shading Flags**: Marks vertices for smooth normal generation
- **Contour Validation**: Ensures proper winding order

TRIANGULATION MESHER
--------------------

The mesher implements a sophisticated Delaunay-based triangulation algorithm:

### Mesher Data Structures

#### Vertex Structure (mvs_t)
```c
struct mesher_vertex_struct {
    float x, y;                 // Coordinates
    bool shd_flag;              // Shading flag
    int contour;                // Source contour ID
    int subglyph;               // Source subglyph ID
    bool is_hole;               // Is this vertex part of a hole
    int nested_to;              // Parent contour for holes
    int object;                 // Triangulation object ID
    v2e_t edges;                // Linked list of connected edges
    mvs_t *next_in_contour;     // Next vertex in contour
    mvs_t *prev_in_contour;     // Previous vertex in contour
    int index;                  // Vertex index
};
```

#### Edge Structure (mes_t)
```c
struct mesher_edge_struct {
    mes_t *next, *prev;         // Doubly linked list
    mvs_t *v1, *v2;             // Endpoint vertices
    mts_t *tr[2];               // Adjacent triangles (max 2)
    mcc_t alt_cc[2];            // Alternative circumcircles
    int index;                  // Edge index
};
```

#### Triangle Structure (mts_t)
```c
struct mesher_triangle_struct {
    mts_t *next, *prev;         // Doubly linked list
    mes_t *edge[3];             // Three forming edges
    mcc_t cc;                   // Circumcircle
    int helper;                 // Multi-purpose field
};
```

### Triangulation Algorithm

The mesher uses a multi-phase approach:

#### Phase 1: Sweep Line Triangulation
1. **Initialization**: Create initial convex hull with sentinel points
2. **Point Sorting**: Sort vertices by Y coordinate
3. **Sweep Process**: 
   - For each point, find intersecting edge in sweep line
   - Create triangle with intersecting edge
   - Update convex hull
   - Apply convexity constraints locally

#### Phase 2: Constraint Insertion
1. **Missing Edge Detection**: Find contour edges not in triangulation
2. **Edge Insertion**: Use "insert and build" algorithm
3. **Hole Triangulation**: Recursively triangulate cavities

#### Phase 3: Excess Triangle Removal
1. **Even-Odd Algorithm**: Mark triangles inside/outside using contour edges
2. **Triangle Classification**: Remove exterior triangles
3. **Cleanup**: Remove orphaned edges

#### Phase 4: Delaunay Optimization
1. **Edge Flipping**: Improve triangle quality using circumcircle test
2. **Recursive Optimization**: Propagate improvements to neighbors

### Key Algorithms

#### Convex Hull Maintenance
```c
static mes_t *make_convex(mesher_t *m, mes_t *e1, mes_t *e2, mes_t *ret_default) {
    float d[2][2];
    VECSUB(d[0], &e1->v2->x, &e1->v1->x);
    VECSUB(d[1], &e2->v2->x, &e2->v1->x);
    float cross = VECCROSS(d[0], d[1]);
    if (cross <= 0) return ret_default;  // Already convex
    
    // Create triangle to maintain convexity
    mes_t *N = create_edge(m, e1->v1, e2->v2);
    create_triangle(m, e1, e2, N);
    return N;
}
```

#### Edge Flipping for Delaunay Property
```c
int flip_edge(mesher_t *m, mes_t *e) {
    // Check if edge should be flipped based on circumcircle test
    if (better_triangulation_after_flip(e)) {
        // Perform topological edge flip
        reconfigure_triangles(e);
        return MESHER_DONE;
    }
    return MESHER_DONE;
}
```

CROSS-PLATFORM FONT DISCOVERY
------------------------------

The library provides font enumeration across different platforms:

### Windows Implementation
- Uses `FindFirstFile`/`FindNextFile` APIs
- Searches standard font directories
- Supports recursive directory traversal

### Linux/Android Implementation  
- Uses POSIX `opendir`/`readdir` APIs
- Searches multiple font paths:
  - `/usr/share/fonts`
  - `/usr/local/share/fonts`
  - `~/.fonts`
- Home directory expansion support

### Font Matching System
Sophisticated font matching based on multiple criteria:
- **Family Name**: Exact and partial matching
- **Weight**: Numerical weight comparison (100-900)
- **Style**: Bold, italic, oblique flags
- **Unicode Coverage**: Character range support
- **Priority System**: Weighted scoring for best match

MESH OUTPUT FORMATS
-------------------

### 2D Mesh (ttf_mesh_t)
```c
typedef struct ttf_mesh_struct {
    int nvert;                  // Number of vertices
    int nfaces;                 // Number of triangular faces
    ttf_outline_t *outline;     // Source outline
    ttf_point_t *vert;          // Vertex array
    ttf_face_t *faces;          // Face index array
} ttf_mesh_t;
```

### 3D Mesh (ttf_mesh3d_t)  
```c
typedef struct ttf_mesh3d_struct {
    int nvert;                  // Number of vertices
    int nfaces;                 // Number of triangular faces
    ttf_outline_t *outline;     // Source outline
    ttf_point3d_t *vert;        // 3D vertex array
    ttf_point3d_t *normals;     // Normal vectors
    ttf_face_t *faces;          // Face index array
} ttf_mesh3d_t;
```

### 3D Extrusion Process
1. **Front/Back Faces**: Duplicate 2D triangulation at +/- depth
2. **Side Faces**: Generate quads for contour edges
3. **Normal Calculation**: Compute smooth normals for shading
4. **Vertex Welding**: Merge duplicate vertices

ERROR HANDLING AND ROBUSTNESS
------------------------------

The library implements comprehensive error handling:

### Error Codes
- `TTF_DONE`: Successful completion
- `TTF_ERR_FMT`: Malformed font file
- `TTF_ERR_NOMEM`: Out of memory
- `TTF_ERR_CSUM`: Checksum mismatch
- `TTF_ERR_MESHER`: Triangulation failure

### Robustness Features
- **Duplicate Point Handling**: Automatic separation of coincident points
- **Self-Intersection Repair**: Untangling of twisted contours
- **Degenerate Triangle Removal**: Elimination of zero-area triangles
- **Memory Pool Management**: Efficient allocation/deallocation

PERFORMANCE CHARACTERISTICS
---------------------------

### Time Complexity
- **Font Parsing**: O(n) where n is file size
- **Triangulation**: O(n log n) average case, O(n²) worst case
- **Optimization**: O(n) for edge flipping

### Space Complexity
- **Memory Usage**: ~10-20x input outline points for working data
- **Output Size**: Typically 2-5x input points for final mesh

### Optimization Strategies
- **Sorted Point Processing**: Maintains locality for sweep line
- **Memory Pools**: Reduces allocation overhead
- **Incremental Construction**: Builds mesh progressively

USAGE PATTERNS
--------------

### Basic Font Loading
```c
ttf_t *font;
int result = ttf_load_from_file("arial.ttf", &font, false);
if (result != TTF_DONE) {
    // Handle error
    return;
}
```

### Glyph Meshing  
```c
int glyph_index = ttf_find_glyph(font, 'A');
if (glyph_index >= 0) {
    ttf_mesh_t *mesh;
    ttf_glyph2mesh(&font->glyphs[glyph_index], &mesh, 64, 0);
    // Use mesh...
    ttf_free_mesh(mesh);
}
```

### Font Discovery
```c
ttf_t **fonts = ttf_list_system_fonts("arial*");
ttf_t *best = ttf_list_match(fonts, NULL, "fArial w400");
// Use best match...
ttf_free_list(fonts);
```

LIMITATIONS AND CONSIDERATIONS
------------------------------

### Current Limitations
- No support for variable fonts
- Limited composite glyph recursion depth
- No hinting support (intentional for mesh generation)
- TrueType only (no OpenType CFF support)

### Memory Requirements
- Temporary memory usage can be 10-20x the outline size during triangulation
- Consider processing glyphs individually for large fonts

### Thread Safety
- Library is not thread-safe
- Each thread should maintain separate font instances

ARCHITECTURE
------------

#### Core Modules (in `TriTypeMesh_lib/`)
- **ttf_common.h** - Platform detection, math utilities, vector operations
- **ttf_format.h/c** - TrueType format structures and Unicode ranges  
- **ttf_endian.h/c** - Byte order conversion and checksum functions
- **ttf_parser.h/c** - TrueType font parsing and table extraction
- **ttf_outline.h/c** - Outline processing and Bezier curve linearization
- **ttf_mesher.h/c** - Advanced Delaunay triangulation engine
- **ttf_api.c** - Public API wrapper
- **TriTypeMesh.h** - Library public header

#### GUI Modules (in `TriTypeMesh_gui/`)
- **mainwindow.h/cpp** - Main application window, menus, toolbars
- **glwidget.h/cpp** - OpenGL widget for 2D/3D glyph preview
- **fontmanager.h/cpp** - System font enumeration and selection
- **MeshViewer3D.h/cpp** - 3D mesh rendering and navigation
- **exportobj.h/cpp** - OBJ file export functionality

### Modular Architecture Benefits
1. **Separation of Concerns**: Each module handles a specific aspect of font processing
2. **Maintainability**: Easier debugging and feature addition
3. **Testability**: Individual components can be unit tested
4. **Extensibility**: New output formats and algorithms can be added cleanly
5. **Documentation**: Each module is self-documenting with clear interfaces

### Key Modular Components

#### TrueType Format Parser (ttf_parser.h)
```c
// Comprehensive TrueType format definitions
typedef struct ttf_table_record {
    char tableTag[4];        // Table identifier ('head', 'cmap', etc.)
    uint32_t checkSum;       // Table checksum for validation
    uint32_t offset;         // Byte offset in font file
    uint32_t length;         // Table size in bytes
} ttf_tab_rec_t;

typedef struct ttf_head_table {
    uint16_t majorVersion;   // Always 1
    uint16_t minorVersion;   // Always 0
    int16_t fontRevisionI;   // Font revision integer part
    uint16_t fontRevisionF;  // Font revision fractional part
    uint32_t magicNumber;    // Must be 0x5F0F3CF5
    uint16_t unitsPerEm;     // Units per EM square
    // ... additional fields
} ttf_head_t;
```

#### Mesher Module (ttf_mesher.h)
```c
// Advanced triangulation engine
typedef struct mesher_struct {
    mvs_t v_pool[MESHER_MAX_VERTICES];    // Vertex pool
    mes_t e_pool[MESHER_MAX_EDGES];       // Edge pool  
    mts_t t_pool[MESHER_MAX_TRIANGLES];   // Triangle pool
    
    mvs_t vused, vfree;                   // Vertex lists
    mes_t eused, efree;                   // Edge lists
    mts_t tused, tfree;                   // Triangle lists
    
    int nv, ne, nt;                      // Counts
    const ttf_outline_t *outline;        // Source outline
} mesher_t;

// Core mesher functions
mesher_t *create_mesher(const ttf_outline_t *outline);
int mesher(mesher_t *m, int max_iterations);
void free_mesher(mesher_t *m);
```

#### Outline Processor (ttf_outline.h)
```c
// Bezier curve linearization and processing
ttf_outline_t *ttf_linear_outline_impl(const ttf_glyph_t *glyph, uint8_t quality);
ttf_outline_t *ttf_splitted_outline_impl(const ttf_glyph_t *glyph);
bool ttf_outline_evenodd_impl(const ttf_outline_t *outline, 
                              const float point[2], int subglyph_order);
char *ttf_glyph2svgpath_impl(ttf_outline_t *o, char *s, int len, 
                             float xscale, float yscale);
```
FUTURE ENHANCEMENTS
-------------------

### Potential Improvements
- **Variable Font Support**: Support for variation axes
- **Improved Optimization**: Better Delaunay optimization strategies  
- **Parallel Processing**: Multi-threaded triangulation
- **Additional Formats**: OpenType CFF support
- **Quality Metrics**: Mesh quality analysis and reporting

TECHNICAL REFERENCES
--------------------

### Standards and Specifications
- Microsoft TrueType Specification
- Unicode Standard for character encoding
- Delaunay Triangulation algorithms (Shewchuk, Fortune)

### Mathematical Foundations
- Computational Geometry (de Berg et al.)
- Bezier curve mathematics
- Even-odd polygon fill algorithms

This documentation provides a comprehensive overview of the TriTypeMesh library's 
architecture, algorithms, and usage patterns. The code demonstrates sophisticated
font processing and mesh generation techniques suitable for high-quality text
rendering applications.

QUICK START
-----------

### Prerequisites
- CMake >= 3.16
- C11 compiler (GCC, Clang, MSVC)
- C++17 compiler (for GUI)
- Qt 5.15+ or Qt 6 (Widgets + OpenGL modules, for GUI)

### Build & Run (Windows)
```bat
build_and_run.bat
```

### Build Library Only
```bat
cmake -B build -G "MSYS Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --target TriTypeMesh -j8
```

### Build GUI
```bat
cmake -B build -G "MSYS Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --target TriTypeMesh_gui -j8
```
