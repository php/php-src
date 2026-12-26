/*
 * Copyright (C) 2026 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#ifndef LEXBOR_SIMD_H
#define LEXBOR_SIMD_H

#ifdef __cplusplus
extern "C" {
#endif

#include <string.h>

#include "lexbor/core/base.h"

/*
 * Vectors of 16 bytes.
 *
 * Only instructions that every processor of the architecture has: NEON on
 * AArch64 and SSE2 on x86-64.  On other platforms LEXBOR_SIMD is not defined
 * and plain C must be used.  To turn vectors off define LEXBOR_WITHOUT_SIMD.
 */
#if !defined(LEXBOR_WITHOUT_SIMD) && defined(__GNUC__)
    #if defined(__aarch64__) && defined(__ARM_NEON)                            \
        && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
        #include <arm_neon.h>
        #define LEXBOR_SIMD
        #define LEXBOR_SIMD_NEON
    #elif defined(__SSE2__)
        #include <emmintrin.h>
        #define LEXBOR_SIMD
        #define LEXBOR_SIMD_SSE2
    #endif
#endif

#if defined(LEXBOR_SIMD)

#define LEXBOR_SIMD_SIZE 16

#if defined(LEXBOR_SIMD_NEON)

typedef uint8x16_t lexbor_simd_t;

/* Count of mask bits for one byte of a vector, only the lowest one is used. */
#define LEXBOR_SIMD_STEP 4
#define LEXBOR_SIMD_ONES UINT64_C(0x1111111111111111)

#else

typedef __m128i lexbor_simd_t;

#define LEXBOR_SIMD_STEP 1
#define LEXBOR_SIMD_ONES UINT64_C(0xFFFF)

#endif


/*
 * Inline functions
 */
#if defined(LEXBOR_SIMD_NEON)

lxb_inline lexbor_simd_t
lexbor_simd_load(const lxb_char_t *data)
{
    return vld1q_u8(data);
}

lxb_inline void
lexbor_simd_store(lxb_char_t *data, lexbor_simd_t v)
{
    vst1q_u8(data, v);
}

lxb_inline lexbor_simd_t
lexbor_simd_make(uint64_t low, uint64_t high)
{
    return vcombine_u8(vcreate_u8(low), vcreate_u8(high));
}

lxb_inline lexbor_simd_t
lexbor_simd_set(lxb_char_t c)
{
    return vdupq_n_u8(c);
}

lxb_inline lexbor_simd_t
lexbor_simd_and(lexbor_simd_t a, lexbor_simd_t b)
{
    return vandq_u8(a, b);
}

lxb_inline lexbor_simd_t
lexbor_simd_or(lexbor_simd_t a, lexbor_simd_t b)
{
    return vorrq_u8(a, b);
}

lxb_inline lexbor_simd_t
lexbor_simd_not(lexbor_simd_t v)
{
    return vmvnq_u8(v);
}

lxb_inline lexbor_simd_t
lexbor_simd_min(lexbor_simd_t a, lexbor_simd_t b)
{
    return vminq_u8(a, b);
}

lxb_inline lexbor_simd_t
lexbor_simd_eq(lexbor_simd_t v, lxb_char_t c)
{
    return vceqq_u8(v, vdupq_n_u8(c));
}

/*
 * Bytes from first to last, inclusive.  0x00 goes after 0xFF, so the first may
 * be greater than the last.  A range of all 256 bytes is not allowed.
 */
lxb_inline lexbor_simd_t
lexbor_simd_range(lexbor_simd_t v, lxb_char_t first, lxb_char_t last)
{
    return vcleq_u8(vsubq_u8(v, vdupq_n_u8(first)), vdupq_n_u8(last - first));
}

/*
 * Bytes for which low[c & 0x0F] & high[c >> 4] is not zero.  Only for NEON:
 * SSE2 has no table lookup.
 */
lxb_inline lexbor_simd_t
lexbor_simd_class(lexbor_simd_t v, const lxb_char_t *low,
                  const lxb_char_t *high)
{
    uint8x16_t a, b;

    a = vqtbl1q_u8(vld1q_u8(low), vandq_u8(v, vdupq_n_u8(0x0F)));
    b = vqtbl1q_u8(vld1q_u8(high), vshrq_n_u8(v, 4));

    return vtstq_u8(a, b);
}

/* Mask of bytes that are 0xFF; all bytes must be 0x00 or 0xFF. */
lxb_inline uint64_t
lexbor_simd_mask(lexbor_simd_t v)
{
    uint8x8_t half = vshrn_n_u16(vreinterpretq_u16_u8(v), 4);

    return vget_lane_u64(vreinterpret_u64_u8(half), 0) & LEXBOR_SIMD_ONES;
}

#else

lxb_inline lexbor_simd_t
lexbor_simd_load(const lxb_char_t *data)
{
    return _mm_loadu_si128((const __m128i *) data);
}

lxb_inline void
lexbor_simd_store(lxb_char_t *data, lexbor_simd_t v)
{
    _mm_storeu_si128((__m128i *) data, v);
}

lxb_inline lexbor_simd_t
lexbor_simd_make(uint64_t low, uint64_t high)
{
    return _mm_set_epi64x((long long) high, (long long) low);
}

lxb_inline lexbor_simd_t
lexbor_simd_set(lxb_char_t c)
{
    return _mm_set1_epi8((char) c);
}

lxb_inline lexbor_simd_t
lexbor_simd_and(lexbor_simd_t a, lexbor_simd_t b)
{
    return _mm_and_si128(a, b);
}

lxb_inline lexbor_simd_t
lexbor_simd_or(lexbor_simd_t a, lexbor_simd_t b)
{
    return _mm_or_si128(a, b);
}

lxb_inline lexbor_simd_t
lexbor_simd_not(lexbor_simd_t v)
{
    return _mm_xor_si128(v, _mm_set1_epi8(-1));
}

lxb_inline lexbor_simd_t
lexbor_simd_min(lexbor_simd_t a, lexbor_simd_t b)
{
    return _mm_min_epu8(a, b);
}

lxb_inline lexbor_simd_t
lexbor_simd_eq(lexbor_simd_t v, lxb_char_t c)
{
    return _mm_cmpeq_epi8(v, _mm_set1_epi8((char) c));
}

lxb_inline lexbor_simd_t
lexbor_simd_range(lexbor_simd_t v, lxb_char_t first, lxb_char_t last)
{
    v = _mm_add_epi8(v, _mm_set1_epi8((char) (0x7F - last)));

    return _mm_cmpgt_epi8(v, _mm_set1_epi8((char) (0x7E - last + first)));
}

lxb_inline uint64_t
lexbor_simd_mask(lexbor_simd_t v)
{
    return (uint64_t) (unsigned) _mm_movemask_epi8(v);
}

#endif

/* Loads less than 16 bytes, the rest of the vector is zero. */
lxb_inline lexbor_simd_t
lexbor_simd_load_part(const lxb_char_t *data, size_t length)
{
    uint32_t a, b;
    uint64_t low, high;

    if (length >= 8) {
        memcpy(&low, data, 8);
        memcpy(&high, data + (length - 8), 8);

        high = (high >> 1) >> (63 - (length - 8) * 8);

        return lexbor_simd_make(low, high);
    }

    if (length >= 4) {
        memcpy(&a, data, 4);
        memcpy(&b, data + (length - 4), 4);

        low = (uint64_t) a | ((uint64_t) b << ((length - 4) * 8));

        return lexbor_simd_make(low, 0);
    }

    if (length != 0) {
        low = (uint64_t) data[0]
              | ((uint64_t) data[length / 2] << (length / 2 * 8))
              | ((uint64_t) data[length - 1] << ((length - 1) * 8));

        return lexbor_simd_make(low, 0);
    }

    return lexbor_simd_make(0, 0);
}

/*
 * The same as lexbor_simd_load_part(), but without branches.  At least 16 bytes
 * before the end must be readable.
 */
lxb_inline lexbor_simd_t
lexbor_simd_load_tail(const lxb_char_t *data, const lxb_char_t *end)
{
#if defined(LEXBOR_SIMD_NEON)
    static const lxb_char_t shift[32] =
    {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    };

    return vqtbl1q_u8(vld1q_u8(end - LEXBOR_SIMD_SIZE),
                      vld1q_u8(&shift[LEXBOR_SIMD_SIZE - (end - data)]));
#else
    uint64_t low, high;
    unsigned length, from, to;

    length = (unsigned) (end - data);
    from = (length < 8) ? 8 - length : 0;
    to = (length < 8) ? 8 : 16 - length;

    memcpy(&low, data - from, 8);
    memcpy(&high, end - 8, 8);

    low = (low >> (from * 4)) >> (from * 4);
    high = (high >> (to * 4)) >> (to * 4);

    return lexbor_simd_make(low, high);
#endif
}

/* Index of the first byte in the mask; the mask must not be zero. */
lxb_inline unsigned
lexbor_simd_first(uint64_t mask)
{
    return (unsigned) __builtin_ctzll(mask) / LEXBOR_SIMD_STEP;
}

/* Mask of bytes before the first byte in the mask. */
lxb_inline uint64_t
lexbor_simd_before(uint64_t mask)
{
    return (mask - 1) & ~mask;
}

/* Count of bytes in the mask. */
lxb_inline unsigned
lexbor_simd_count(uint64_t mask)
{
#if defined(LEXBOR_SIMD_NEON)
    mask = (mask + (mask >> 4)) & UINT64_C(0x0F0F0F0F0F0F0F0F);

    return (unsigned) ((mask * UINT64_C(0x0101010101010101)) >> 56);
#else
    mask = mask - ((mask >> 1) & 0x5555);
    mask = (mask & 0x3333) + ((mask >> 2) & 0x3333);
    mask = (mask + (mask >> 4)) & 0x0F0F;

    return (unsigned) ((mask + (mask >> 8)) & 0x1F);
#endif
}

#endif /* LEXBOR_SIMD */


#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LEXBOR_SIMD_H */
