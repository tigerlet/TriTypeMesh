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

#ifndef TTF_ENDIAN_H
#define TTF_ENDIAN_H

#include "ttf_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
/************************** ENDIANNESS CONVERSION ****************************/
/******************************************************************************/

/**
 * Endianness Conversion Functions
 * 
 * TrueType font files store all multi-byte values in big-endian format
 * (most significant byte first). On little-endian systems (like x86/x64),
 * these values must be converted before use.
 * 
 * These functions handle the conversion efficiently, with compile-time
 * optimization for big-endian systems where no conversion is needed.
 */

#if defined(HOST_IS_LITTLE_ENDIAN)

/**
 * Convert 16-bit big-endian value to host byte order
 * @param x Big-endian 16-bit value
 * @return Host byte order 16-bit value
 */
static inline uint16_t big16toh(uint16_t x)
{
    return ((unsigned short int) ((((x) >> 8) & 0xff) | (((x) & 0xff) << 8)));
}

/**
 * Convert 32-bit big-endian value to host byte order
 * @param x Big-endian 32-bit value  
 * @return Host byte order 32-bit value
 */
static inline uint32_t big32toh(uint32_t x)
{
    return ((((x) & 0xff000000) >> 24) | (((x) & 0x00ff0000) >>  8) |
           (((x) & 0x0000ff00) <<  8) | (((x) & 0x000000ff) << 24));
}

/**
 * Convert 64-bit big-endian value to host byte order
 * @param x Big-endian 64-bit value
 * @return Host byte order 64-bit value
 */
static inline uint64_t big64toh(uint64_t x)
{
    return ((uint64_t)big32toh((uint32_t)x) << 32) | big32toh(x >> 32);
}

/* Convenience macros for in-place conversion */
#   define conv16(v) v = big16toh(v)  /* Convert 16-bit value in place */
#   define conv32(v) v = big32toh(v)  /* Convert 32-bit value in place */
#   define conv64(v) v = big64toh(v)  /* Convert 64-bit value in place */

#else

/* On big-endian systems, no conversion is needed */
static inline uint16_t big16toh(uint16_t x) { return x; }
static inline uint32_t big32toh(uint32_t x) { return x; }
static inline uint64_t big64toh(uint64_t x) { return x; }

/* No-op macros for big-endian systems */
#   define conv16(v)  /* No conversion needed */
#   define conv32(v)  /* No conversion needed */
#   define conv64(v)  /* No conversion needed */

#endif

/**
 * Calculate TrueType checksum for data integrity verification
 * 
 * TrueType fonts use a simple checksum algorithm where data is treated
 * as an array of 32-bit big-endian values that are summed together.
 * This is used to verify table integrity during font loading.
 * 
 * @param data Pointer to data to checksum (must be 4-byte aligned)
 * @param size Size of data in bytes (should be multiple of 4)
 * @return Calculated checksum value
 */
uint32_t ttf_checksum(const void *data, int size);

#ifdef __cplusplus
}
#endif

#endif /* TTF_ENDIAN_H */
