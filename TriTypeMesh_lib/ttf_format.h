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

#ifndef TTF_FORMAT_H
#define TTF_FORMAT_H

#include "ttf_common.h"
#include "TriTypeMesh.h"

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
/******************************* TRUETYPE FORMAT ****************************/
/******************************** SPECIFICATION *******************************/
/******************************************************************************/

/**
 * TrueType Font File Format Structures
 * 
 * This section defines the binary structures that correspond to the TrueType
 * font file format specification. All multi-byte values are stored in
 * big-endian format and must be converted for little-endian systems.
 * 
 * The structures are packed to match the exact binary layout in font files.
 */

#pragma pack(push, 1)

/**
 * TrueType Font File Header
 * 
 * Located at the beginning of every TrueType font file, this header provides
 * basic information about the font structure and enables fast table lookup.
 */
typedef struct ttf_header
{
    uint32_t sfntVersion;   /* Font format version: 0x00010000 for TrueType, 0x4F54544F ('OTTO') for OpenType */
    uint16_t numTables;     /* Number of tables in this font file */
    uint16_t searchRange;   /* (Maximum power of 2 <= numTables) x 16 - for binary search optimization */
    uint16_t entrySelector; /* Log2(maximum power of 2 <= numTables) - binary search parameter */
    uint16_t rangeShift;    /* NumTables x 16 - searchRange - completes binary search setup */
} ttf_file_hdr_t;

/**
 * Character to Glyph Mapping Table (cmap)
 * 
 * The cmap table maps Unicode character codes to glyph indices.
 * It supports multiple platform/encoding combinations to ensure
 * broad compatibility across different systems and applications.
 * https://docs.microsoft.com/typography/opentype/spec/cmap
 */
typedef struct ttf_cmap_table
{
    uint16_t version;    /* Table version number (always 0) */
    uint16_t numTables;  /* Number of encoding subtables that follow */
    struct
    {
        uint16_t platformID;  /* Platform identifier (0=Unicode, 1=Macintosh, 3=Microsoft) */
        uint16_t encodingID;  /* Platform-specific encoding identifier */
        uint32_t offset;      /* Byte offset from cmap table start to encoding subtable */
    } encRecs[1];            /* Variable-length array of encoding records */
} ttf_cmap_t;

/**
 * Character Map Format 4 Subtable
 * 
 * Format 4 is the most common cmap subtable format, supporting Unicode BMP
 * (Basic Multilingual Plane) characters (U+0000 to U+FFFF). It uses
 * segmented mapping for efficient storage of sparse character ranges.
 */
typedef struct ttf_cmap_format4_table
{
    uint16_t format;        /* Format identifier (always 4) */
    uint16_t length;        /* Subtable length in bytes */
    uint16_t language;      /* Language code (0 for Unicode, see spec for others) */
    uint16_t segCountX2;    /* 2 × segCount (number of segments × 2) */
    uint16_t searchRange;   /* 2 × (2^floor(log2(segCount))) - for binary search */
    uint16_t entrySelector; /* log2(searchRange/2) - binary search parameter */
    uint16_t rangeShift;    /* 2 × segCount - searchRange - binary search parameter */
    /* Followed by four variable-length arrays:
     * - endCode[segCount]        : ending character code for each segment
     * - reservedPad              : padding word (must be 0)
     * - startCode[segCount]      : starting character code for each segment  
     * - idDelta[segCount]        : delta for character codes in segment
     * - idRangeOffset[segCount]  : offset to glyphIdArray or 0
     * - glyphIdArray[]           : glyph index array (variable length)
     */
} ttf_fmt4_t;

/**
 * Character Map Format 12 Subtable
 * 
 * Format 12 supports the full Unicode range (up to U+10FFFF) using
 * 32-bit character codes. It uses sequential mapping groups for
 * efficient representation of contiguous character ranges.
 */
typedef struct ttf_cmap_format12_table
{
    uint16_t format;     /* Format identifier (always 12) */
    uint16_t reserved;   /* Reserved field (must be 0) */
    uint32_t length;     /* Subtable length in bytes */
    uint32_t language;   /* Language code (0 for Unicode) */
    uint32_t numGroups;  /* Number of sequential mapping groups that follow */
    /* Followed by numGroups sequential mapping group records */
} ttf_fmt12_t;

/**
 * Format 12 Sequential Mapping Group
 * 
 * Each group defines a contiguous range of character codes that map
 * to a contiguous range of glyph indices with a constant offset.
 */
typedef struct ttf_cmap_format12_sequential_map_group {
    uint32_t startCharCode;  /* First character code in this group */
    uint32_t endCharCode;    /* Last character code in this group */
    uint32_t startGlyphID;   /* Glyph index for startCharCode */
    /* Character code c maps to glyph (startGlyphID + c - startCharCode) */
} ttf_fmt12_smg_t;

/**
 * Glyph Data Table Header (glyf)
 * 
 * Each glyph in the glyf table begins with this header, which provides
 * basic information about the glyph's structure and bounding box.
 */
typedef struct ttf_glyf_table_header
{
    int16_t numberOfContours; /* >= 0 for simple glyphs, < 0 for composite glyphs */
    int16_t xMin;            /* Minimum x coordinate for all glyph data */
    int16_t yMin;            /* Minimum y coordinate for all glyph data */
    int16_t xMax;            /* Maximum x coordinate for all glyph data */
    int16_t yMax;            /* Maximum y coordinate for all glyph data */
    /* For simple glyphs: followed by contour data, instructions, and coordinates
     * For composite glyphs: followed by component glyph records and instructions */
} ttf_glyfh_t;

/**
 * TrueType Table Directory Record
 * 
 * Each table in a TrueType font has a corresponding directory record
 * that specifies its location, size, and checksum validation.
 */
typedef struct ttf_table_record
{
    char tableTag[4];    /* Table identifier (4-character tag like 'head', 'cmap') */
    uint32_t checkSum;   /* Checksum for this table (for data integrity) */
    uint32_t offset;     /* Byte offset from beginning of TrueType font file */
    uint32_t length;     /* Length of this table in bytes */
} ttf_tab_rec_t;

/**
 * Font Header Table (head)
 * 
 * The head table contains global information about the font that applies
 * to all glyphs. This includes version information, creation/modification
 * dates, bounding box data, and various flags and settings.
 * https://docs.microsoft.com/typography/opentype/spec/head
 */
typedef struct ttf_head_table
{
    uint16_t majorVersion;       /* Major version number (always 1) */
    uint16_t minorVersion;       /* Minor version number (always 0) */
    int16_t  fontRevisionI;      /* Font revision integer part */
    uint16_t fontRevisionF;      /* Font revision fractional part */
    uint32_t checkSumAdjustment; /* Used to compute font-wide checksum */
    uint32_t magicNumber;        /* Magic number (must be 0x5F0F3CF5) */
    uint16_t flags;              /* Font behavior flags (see spec for details) */
    uint16_t unitsPerEm;         /* Units per em square (typically 1000 or 2048) */
    uint64_t created;            /* Creation date (seconds since Jan 1, 1904) */
    uint64_t modified;           /* Last modification date */
    int16_t  xMin;               /* Global minimum x for all glyph bounding boxes */
    int16_t  yMin;               /* Global minimum y for all glyph bounding boxes */
    int16_t  xMax;               /* Global maximum x for all glyph bounding boxes */
    int16_t  yMax;               /* Global maximum y for all glyph bounding boxes */
    uint16_t macStyle;           /* Mac style bits (bold, italic, underline, etc.) */
    uint16_t lowestRecPPEM;      /* Smallest readable size in pixels */
    int16_t fontDirectionHint;   /* Deprecated hint for font direction (set to 2) */
    int16_t indexToLocFormat;    /* Format of 'loca' table (0=short, 1=long offsets) */
    int16_t glyphDataFormat;     /* Format of glyph data (always 0) */
} ttf_head_t;

/**
 * Maximum Profile Table (maxp)
 * 
 * The maxp table establishes memory requirements for this font.
 * It provides maximum values for various font metrics that help
 * implementations allocate appropriate memory.
 * https://docs.microsoft.com/ru-ru/typography/opentype/spec/maxp
 */
typedef struct ttf_maxp_table
{
    uint16_t verMaj;                  /* Version major (0x0001 for version 1.0) */
    uint16_t verMin;                  /* Version minor */
    uint16_t numGlyphs;               /* Total number of glyphs in the font */
    
    /* Fields below are only present in version 1.0 or greater */
    uint16_t maxPoints;               /* Maximum points in a non-composite glyph */
    uint16_t maxContours;             /* Maximum contours in a non-composite glyph */
    uint16_t maxCompositePoints;      /* Maximum points in a composite glyph */
    uint16_t maxCompositeContours;    /* Maximum contours in a composite glyph */
    uint16_t maxZones;                /* Maximum zones used (1 or 2) */
    uint16_t maxTwilightPoints;       /* Maximum points used in twilight zone */
    uint16_t maxStorage;              /* Number of storage area locations */
    uint16_t maxFunctionDefs;         /* Number of function definitions */
    uint16_t maxInstructionDefs;      /* Number of instruction definitions */
    uint16_t maxStackElements;        /* Maximum stack depth */
    uint16_t maxSizeOfInstructions;   /* Maximum byte count for glyph instructions */
    uint16_t maxComponentElements;    /* Maximum number of components at top level */
    uint16_t maxComponentDepth;       /* Maximum levels of recursion for composites */
} ttf_maxp_t;

/**
 * Naming Table Name Record
 * 
 * Each name in the font has a corresponding name record that specifies
 * the platform, encoding, language, and location of the string data.
 * https://docs.microsoft.com/ru-ru/typography/opentype/spec/name
 */
typedef struct ttf_namerecord
{
    uint16_t platformID;  /* Platform identifier (0=Unicode, 1=Mac, 3=Microsoft) */
    uint16_t encodingID;  /* Platform-specific encoding ID */
    uint16_t languageID;  /* Language ID for this string */
    uint16_t nameID;      /* Name ID (0=copyright, 1=family, 2=subfamily, etc.) */
    uint16_t length;      /* String length in bytes */
    uint16_t offset;      /* String offset from start of storage area */
} ttf_namerec_t;

/**
 * Naming Table (name)
 * 
 * The name table contains human-readable names for the font in various
 * languages and encodings. This includes family name, style name,
 * full name, copyright notice, and other descriptive strings.
 * https://docs.microsoft.com/ru-ru/typography/opentype/spec/name
 */
typedef struct ttf_name_table
{
    uint16_t format;                  /* Format selector (0 or 1) */
    uint16_t count;                   /* Number of name records that follow */
    uint16_t stringOffset;            /* Offset to start of string storage area */
    ttf_namerec_t nameRecord[1];      /* Variable-length array of name records */
    /*
     * For format 1, additional fields follow:
     * uint16_t langTagCount;           Number of language-tag records
     * LangTagRecord langTagRecord[];   Language-tag records
     */
} ttf_name_t;

/**
 * Horizontal Header Table (hhea)
 * 
 * The hhea table contains information for horizontal layout of text.
 * It includes metrics like ascender, descender, line gap, and caret
 * positioning information.
 * https://docs.microsoft.com/ru-ru/typography/opentype/spec/hhea
 */
typedef struct ttf_hhea_table
{
    uint16_t majorVersion;        /* Major version (always 1) */
    uint16_t minorVersion;        /* Minor version (always 0) */
    int16_t  ascender;            /* Typographic ascent (distance from baseline) */
    int16_t  descender;           /* Typographic descent (distance from baseline) */
    int16_t  lineGap;             /* Typographic line gap */
    uint16_t advanceWidthMax;     /* Maximum advance width in hmtx table */
    int16_t  minLeftSideBearing;  /* Minimum left sidebearing in hmtx table */
    int16_t  minRightSideBearing; /* Minimum right sidebearing */
    int16_t  xMaxExtent;          /* Maximum horizontal extent */
    int16_t  caretSlopeRise;      /* Caret slope rise (for italic fonts) */
    int16_t  caretSlopeRun;       /* Caret slope run (0 for vertical) */
    int16_t  caretOffset;         /* Caret offset for slanted highlight */
    int16_t  reserved1;           /* Reserved field (must be 0) */
    int16_t  reserved2;           /* Reserved field (must be 0) */
    int16_t  reserved3;           /* Reserved field (must be 0) */
    int16_t  reserved4;           /* Reserved field (must be 0) */
    int16_t  metricDataFormat;    /* Metric data format (always 0) */
    uint16_t numberOfHMetrics;    /* Number of horizontal metrics in hmtx table */
} ttf_hhea_t;

/**
 * OS/2 and Windows Specific Metrics Table
 * 
 * This table contains metrics and other data specific to Microsoft
 * platforms. It includes weight class, width class, style selection,
 * character set information, and various typographic metrics.
 * https://docs.microsoft.com/en-us/typography/opentype/spec/os2
 */
typedef struct ttf_os2_table
{
    uint16_t version;              /* Table version number */
    int16_t  xAvgCharWidth;        /* Average character width */
    uint16_t usWeightClass;        /* Weight class (100=thin, 400=normal, 700=bold) */
    uint16_t usWidthClass;         /* Width class (1-9, 5=normal) */
    uint16_t fsType;               /* Type flags (embedding permissions) */
    int16_t  ySubscriptXSize;      /* Subscript horizontal size */
    int16_t  ySubscriptYSize;      /* Subscript vertical size */
    int16_t  ySubscriptXOffset;    /* Subscript horizontal offset */
    int16_t  ySubscriptYOffset;    /* Subscript vertical offset */
    int16_t  ySuperscriptXSize;    /* Superscript horizontal size */
    int16_t  ySuperscriptYSize;    /* Superscript vertical size */
    int16_t  ySuperscriptXOffset;  /* Superscript horizontal offset */
    int16_t  ySuperscriptYOffset;  /* Superscript vertical offset */
    int16_t  yStrikeoutSize;       /* Strikeout stroke thickness */
    int16_t  yStrikeoutPosition;   /* Strikeout stroke position */
    int16_t  sFamilyClass;         /* Font family class and subclass */
    uint8_t  panose[10];           /* PANOSE classification bytes */
    uint8_t  ulUnicodeRange[16];   /* Unicode character range support */
    char     achVendID[4];         /* Font vendor identification */
    uint16_t fsSelection;          /* Font selection flags */
    uint16_t usFirstCharIndex;     /* First Unicode character index */
    uint16_t usLastCharIndex;      /* Last Unicode character index */
    int16_t  sTypoAscender;        /* Typographic ascender */
    int16_t  sTypoDescender;       /* Typographic descender */
    int16_t  sTypoLineGap;         /* Typographic line gap */
    uint16_t usWinAscent;          /* Windows ascent value */
    uint16_t usWinDescent;         /* Windows descent value */
} ttf_os2_t;

#pragma pack(pop)

/**
 * Parser private structure for managing font tables and data during parsing
 */
typedef struct ttf_parser_private_struct
{
    ttf_file_hdr_t *hdr;
    ttf_head_t *phead;
    ttf_os2_t *pos2;
    ttf_maxp_t *pmaxp;
    ttf_cmap_t *pcmap;
    ttf_fmt4_t *pfmt4;
    ttf_fmt12_t *pfmt12;
    ttf_name_t *pname;
    ttf_hhea_t *phhea;
    uint16_t *phmtx;
    uint8_t *pglyf;
    uint8_t *ploca;
    uint16_t *ploca16;
    uint32_t *ploca32;
    int shead;
    int sos2;
    int smaxp;
    int sloca;
    int scmap;
    int sfmt4;
    int sfmt12;
    int sname;
    int shhea;
    int shmtx;
    int sglyf;
    uint32_t glyf_csum;
} pps_t;

/******************************************************************************/
/******************************* UNICODE RANGES *****************************/
/******************************************************************************/

/**
 * Unicode Character Range Definitions
 * 
 * This array defines all Unicode blocks used for font character set analysis.
 * Each entry contains the first and last character codes for a Unicode block
 * along with its descriptive name. This is used to determine which character
 * sets a font supports.
 */
extern const ubrange_t ubranges[163];

#ifdef __cplusplus
}
#endif

#endif /* TTF_FORMAT_H */
