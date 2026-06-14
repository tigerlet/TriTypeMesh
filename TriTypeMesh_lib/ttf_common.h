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

#ifndef TTF_COMMON_H
#define TTF_COMMON_H

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
/******************************* PLATFORM DETECTION *************************/
/******************************************************************************/

/**
 * Platform Detection and Configuration
 * 
 * This section detects the target platform and configures appropriate
 * system-specific definitions. The library supports three main platforms:
 * - Android: Uses POSIX APIs with Android-specific font paths
 * - Linux: Standard Linux with multiple font directory support
 * - Windows: Win32 APIs with Windows font directory structure
 */

/* Android Platform Configuration */
#if defined(ANDROID)
#   define TTF_ANDROID
#   define _DEFAULT_SOURCE 1      /* Enable POSIX and GNU extensions */
#   define PATH_SEP '/'           /* Unix-style path separator */
#   include <dirent.h>            /* Directory traversal functions */

/* Linux Platform Configuration */  
#elif defined(__linux) || defined(__linux__)
#   define TTF_LINUX
#   define _DEFAULT_SOURCE 1      /* Enable POSIX and GNU extensions */
#   define PATH_SEP '/'           /* Unix-style path separator */
#   include <dirent.h>            /* Directory traversal functions */

/* Windows Platform Configuration */
#elif defined(__WINNT__) || defined(_WIN32) || defined(_WIN64)
#   define TTF_WINDOWS
#   define _CRT_SECURE_NO_WARNINGS  /* Disable MSVC security warnings */
#   define PATH_SEP '\\'            /* Windows-style path separator */
#   define PATH_MAX MAX_PATH         /* Use Windows MAX_PATH constant */
#   include <windows.h>              /* Win32 API functions */
#endif

/* Debugging and breakpoint support */
#if defined(TTF_NO_SIGNAL_H)
#   define TTF_BREAKPOINT
#else
#   include <signal.h>
#   define TTF_BREAKPOINT raise(SIGINT)
#endif

/* Big/little endian definitions */
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__)
#   if (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
#       define HOST_IS_LITTLE_ENDIAN
#   endif
#elif defined(REG_DWORD)
#   if (REG_DWORD == REG_DWORD_LITTLE_ENDIAN)
#       define HOST_IS_LITTLE_ENDIAN
#   endif
#else
#   error NO __BYTE_ORDER__ DEFINITION
#endif

/* Platform-specific font paths */
#define ANDROID_FONTS_PATH    \
    "/system/fonts"

#define LINUX_FONTS_PATH      \
    "/usr/share/fonts",       \
    "/usr/local/share/fonts", \
    "~/.fonts"

#define WINDOWS_FONTS_PATH    \
    "C:\\Windows\\Fonts"

/******************************************************************************/
/************************ MATHEMATICAL CONSTANTS AND PRECISION ***************/
/******************************************************************************/

/**
 * Mathematical Constants and Precision
 * 
 * These definitions establish the numerical precision and mathematical
 * constants used throughout the library for geometric calculations.
 */

/* Minimal single precision floating-point value for geometric comparisons */
/* Used to determine when two values are "close enough" to be considered equal */
#define EPSILON 1e-7f

/* Mathematical constant Pi with high precision */
/* Specified with more decimal places than necessary for single precision */
/* to let the preprocessor handle truncation accurately */
#ifdef M_PI
#   define pi M_PI
#else
#   define pi 3.14159265358979323846
#endif

/* Generic macro for swapping two values of any type */
#define SWAP(type, A, B) { type tmp = A; A = B; B = tmp; }

/******************************************************************************/
/****************************** 2D VECTOR OPERATIONS ***********************/
/******************************************************************************/

/**
 * 2D Vector Operations
 * 
 * This section provides a complete set of 2D vector operations optimized
 * for font geometry processing. All operations work with float arrays
 * where [0] = x coordinate and [1] = y coordinate.
 */

/* Calculate squared length of vector (avoids expensive sqrt when only comparison is needed) */
#define VECLEN2(a)     ((a)[0] * (a)[0] + (a)[1] * (a)[1])

/* Calculate actual length of vector using Euclidean distance formula */
#define VECLEN(a)      (sqrtf(VECLEN2(a)))

/* Dot product of two 2D vectors - returns scalar projection */
#define VECDOT(a, b)   (a[0] * b[0] + a[1] * b[1])

/* 2D cross product - returns Z component of 3D cross product */
/* Positive result indicates counter-clockwise rotation from a to b */
#define VECCROSS(a, b) (a[0] * b[1] - a[1] * b[0])

/* Vector subtraction: res = a - b */
#define VECSUB(res, a, b) { \
    (res)[0] = (a)[0] - (b)[0]; \
    (res)[1] = (a)[1] - (b)[1]; \
}

/* Vector addition: res = a + b */
#define VECADD(res, a, b) { \
    (res)[0] = (a)[0] + (b)[0]; \
    (res)[1] = (a)[1] + (b)[1]; \
}

/* Vector scaling: res = v * scale */
#define VECSCALE(res, v, scale) { \
    float S = (scale); \
    (res)[0] = (v)[0] * S; \
    (res)[1] = (v)[1] * S; \
}

/* Project vector onto orthogonal basis vectors e1 and e2 */
/* Used for coordinate system transformations */
#define VECPROJ(res, vec, e1, e2) { \
    float t; \
    t = VECDOT(vec, e1); \
    res[1] = VECDOT(vec, e2); \
    res[0] = t; \
}

/* Solve 2x2 linear system using Cramer's rule */
/* Solves: a11*x + a12*y = c1, a21*x + a22*y = c2 */
#define CRAMER2x2(x, y, a11, a12, c1, a21, a22, c2) { \
    float det = (a11) * (a22) - (a12) * (a21); \
    x = ((c1) * (a22) - (c2) * (a12)) / det; \
    y = ((c2) * (a11) - (c1) * (a21)) / det; \
}

/******************************************************************************/
/**************************** DOUBLY LINKED LIST OPERATIONS *****************/
/******************************************************************************/

/* Macro operations for working with intrusive doubly-linked lists */
/* These provide O(1) list operations commonly needed in the mesher */

#define LIST_DETACH(element) { \
    (element)->prev->next = (element)->next; \
    (element)->next->prev = (element)->prev; }

#define LIST_INS_AFTER(what, where) { \
    (what)->prev = (where); \
    (what)->next = (where)->next; \
    (what)->prev->next = (what); \
    (what)->next->prev = (what); } \

#define LIST_ATTACH(root, element) { \
    (element)->prev = (root); \
    (element)->next = (root)->next; \
    (root)->next->prev = (element); \
    (root)->next = (element); }

#define LIST_REATTACH(new_root, element) { LIST_DETACH(element); LIST_ATTACH(new_root, element); }

#define LIST_INS_LAST(root, element) LIST_INS_AFTER(element, (root)->prev)

#define LIST_EMPTY(root) ((root)->next == (root))
#define LIST_FIRST(root) ((root)->next)
#define LIST_INIT(root)  { (root)->next = (root); (root)->prev = (root); }

/******************************************************************************/
/********************************* ERROR HANDLING ****************************/
/******************************************************************************/

/**
 * Error checking macro for parser functions
 * 
 * This macro provides a consistent way to validate conditions throughout
 * the parser and jump to error cleanup code when validation fails.
 * 
 * @param cond Condition to check (should evaluate to true for success)
 * @param code Error code to return if condition fails
 */
#define check(cond, code) \
    if (!(cond)) { result = code; goto error; }

#ifdef __cplusplus
}
#endif

#endif /* TTF_COMMON_H */
