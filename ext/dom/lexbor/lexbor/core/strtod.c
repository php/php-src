/*
 * Copyright (C) 2015-2019 NGINX, Inc.
 * Copyright (C) 2019-2025 F5, Inc.
 * Copyright (C) 2015-2021 Igor Sysoev
 * Copyright (C) 2017-2025 Dmitry Volyntsev
 * Copyright (C) 2019-2022 Alexander Borisov
 * Copyright (C) 2022-2025 Vadim Zhestikov
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

/*
 * Copyright (C) Alexander Borisov
 */

#include <stdint.h>
#include <float.h>
#include <math.h>

#include "lexbor/core/diyfp.h"
#include "lexbor/core/strtod.h"


/*
 * Max double: 1.7976931348623157 x 10^308
 * Min non-zero double: 4.9406564584124654 x 10^-324
 * Any x >= 10^309 is interpreted as +infinity.
 * Any x <= 10^-324 is interpreted as 0.
 * Note that 2.5e-324 (despite being smaller than the min double)
 * will be read as non-zero (equal to the min non-zero double).
 */

#define LEXBOR_DECIMAL_POWER_MAX 309
#define LEXBOR_DECIMAL_POWER_MIN (-324)

#define LEXBOR_UINT64_MAX lexbor_uint64_hl(0xFFFFFFFF, 0xFFFFFFFF)
#define LEXBOR_UINT64_DECIMAL_DIGITS_MAX 19

#define LEXBOR_STRTOD_DIGITS_MAX LEXBOR_STRTOD_SIGNIFICANT_MAX

#define LEXBOR_STRTOD_BIGNUM_LIMBS 128

#define LEXBOR_STRTOD_LEFT_MAX ((size_t) INT_MAX * 2)

#define LEXBOR_DENOM_LOG   3
#define LEXBOR_DENOM       (1 << LEXBOR_DENOM_LOG)

#define LEXBOR_EXACT_DIGITS_MAX 15
#define LEXBOR_EXACT_POWER_MAX  22

#if defined(FLT_EVAL_METHOD) && FLT_EVAL_METHOD == 0
#define LEXBOR_STRTOD_EXACT 1
#endif


typedef struct {
    uint32_t limbs[LEXBOR_STRTOD_BIGNUM_LIMBS];
    size_t   length;
    bool     overflow;
}
lexbor_strtod_bignum_t;


static lexbor_diyfp_t
lexbor_strtod_diyfp_read(const lxb_char_t *start, size_t length,
                         int *remaining);

static double
lexbor_strtod_diyfp_strtod(const lxb_char_t *start, size_t length, int exp,
                           bool *certain);

static double
lexbor_strtod_bignum_strtod(const lxb_char_t *start, size_t length, int exp,
                            bool above, double guess);

#ifdef LEXBOR_STRTOD_EXACT
static const double lexbor_strtod_pow10[LEXBOR_EXACT_POWER_MAX + 1] = {
    1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
    1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
};
#endif


/*
 * Reads digits from the buffer and converts them to a uint64.
 * Reads in as many digits as fit into a uint64.
 * When the string starts with "1844674407370955161" no further digit is read.
 * Since 2^64 = 18446744073709551616 it would still be possible read another
 * digit if it was less or equal than 6, but this would complicate the code.
 */
lxb_inline uint64_t
lexbor_strtod_read_uint64(const lxb_char_t *start, size_t length,
                          size_t *ndigits)
{
    lxb_char_t d;
    uint64_t value;
    const lxb_char_t *p, *e;

    value = 0;

    p = start;
    e = p + length;

    while (p < e && value <= (UINT64_MAX / 10 - 1)) {
        d = *p++ - '0';
        value = 10 * value + d;
    }

    *ndigits = p - start;

    return value;
}

/*
 * Reads a nxt_diyfp_t from the buffer.
 * The returned nxt_diyfp_t is not necessarily normalized.
 * If remaining is zero then the returned nxt_diyfp_t is accurate.
 * Otherwise it has been rounded and has error of at most 1/2 ulp.
 */
static lexbor_diyfp_t
lexbor_strtod_diyfp_read(const lxb_char_t *start, size_t length, int *remaining)
{
    size_t read;
    uint64_t significand;

    significand = lexbor_strtod_read_uint64(start, length, &read);

    /* Round the significand. */

    if (length != read) {
        if (start[read] >= '5') {
            significand++;
        }
    }

    *remaining = (int) (length - read);

    return lexbor_diyfp(significand, 0);
}

/*
 * Returns 10^exp as an exact nxt_diyfp_t.
 * The given exp must be in the range [1; NXT_DECIMAL_EXPONENT_DIST[.
 */
lxb_inline lexbor_diyfp_t
lexbor_strtod_adjust_pow10(int exp)
{
    switch (exp) {
    case 1:
        return lexbor_diyfp(lexbor_uint64_hl(0xa0000000, 00000000), -60);
    case 2:
        return lexbor_diyfp(lexbor_uint64_hl(0xc8000000, 00000000), -57);
    case 3:
        return lexbor_diyfp(lexbor_uint64_hl(0xfa000000, 00000000), -54);
    case 4:
        return lexbor_diyfp(lexbor_uint64_hl(0x9c400000, 00000000), -50);
    case 5:
        return lexbor_diyfp(lexbor_uint64_hl(0xc3500000, 00000000), -47);
    case 6:
        return lexbor_diyfp(lexbor_uint64_hl(0xf4240000, 00000000), -44);
    case 7:
        return lexbor_diyfp(lexbor_uint64_hl(0x98968000, 00000000), -40);
    default:
        return lexbor_diyfp(0, 0);
    }
}

/*
 * Returns the significand size for a given order of magnitude.
 * If v = f*2^e with 2^p-1 <= f <= 2^p then p+e is v's order of magnitude.
 * This function returns the number of significant binary digits v will have
 * once its encoded into a double. In almost all cases this is equal to
 * NXT_SIGNIFICAND_SIZE. The only exception are denormals. They start with
 * leading zeroes and their effective significand-size is hence smaller.
 */
lxb_inline int
lexbor_strtod_diyfp_sgnd_size(int order)
{
    if (order >= (LEXBOR_DBL_EXPONENT_DENORMAL + LEXBOR_SIGNIFICAND_SIZE)) {
        return LEXBOR_SIGNIFICAND_SIZE;
    }

    if (order <= LEXBOR_DBL_EXPONENT_DENORMAL) {
        return 0;
    }

    return order - LEXBOR_DBL_EXPONENT_DENORMAL;
}

static double
lexbor_strtod_diyfp_strtod(const lxb_char_t *start, size_t length, int exp,
                           bool *certain)
{
    int magnitude, prec_digits;
    int remaining, dec_exp, adj_exp, orig_e, shift;
    int64_t error;
    uint64_t prec_bits, half_way;
    lexbor_diyfp_t value, pow, adj_pow, rounded;

    value = lexbor_strtod_diyfp_read(start, length, &remaining);

    exp += remaining;

    /*
     * Since some digits may have been dropped the value is not accurate.
     * If remaining is different than 0 than the error is at most .5 ulp
     * (unit in the last place).
     * Using a common denominator to avoid dealing with fractions.
     */

    error = (remaining == 0 ? 0 : LEXBOR_DENOM / 2);

    orig_e = value.exp;
    value = lexbor_diyfp_normalize(value);
    error <<= orig_e - value.exp;

    if (exp < LEXBOR_DECIMAL_EXPONENT_MIN) {
        *certain = true;
        return 0.0;
    }

    pow = lexbor_cached_power_dec(exp, &dec_exp);

    if (dec_exp != exp) {
        adj_exp = exp - dec_exp;
        adj_pow = lexbor_strtod_adjust_pow10(exp - dec_exp);
        value = lexbor_diyfp_mul(value, adj_pow);

        if (LEXBOR_UINT64_DECIMAL_DIGITS_MAX - (int) length < adj_exp) {
            /*
             * The adjustment power is exact. There is hence only
             * an error of 0.5.
             */
            error += LEXBOR_DENOM / 2;
        }
    }

    value = lexbor_diyfp_mul(value, pow);

    /*
     * The error introduced by a multiplication of a * b equals
     *  error_a + error_b + error_a * error_b / 2^64 + 0.5
     *  Substituting a with 'value' and b with 'pow':
     *  error_b = 0.5  (all cached powers have an error of less than 0.5 ulp),
     *  error_ab = 0 or 1 / NXT_DENOM > error_a * error_b / 2^64.
     */

    error += LEXBOR_DENOM + (error != 0 ? 1 : 0);

    orig_e = value.exp;
    value = lexbor_diyfp_normalize(value);
    error <<= orig_e - value.exp;

    /*
     * Check whether the double's significand changes when the error is added
     * or subtracted.
     */

    magnitude = LEXBOR_DIYFP_SIGNIFICAND_SIZE + value.exp;
    prec_digits = LEXBOR_DIYFP_SIGNIFICAND_SIZE
        - lexbor_strtod_diyfp_sgnd_size(magnitude);

    if (prec_digits + LEXBOR_DENOM_LOG >= LEXBOR_DIYFP_SIGNIFICAND_SIZE) {
        /*
         * This can only happen for very small denormals. In this case the
         * half-way multiplied by the denominator exceeds the range of uint64.
         * Simply shift everything to the right.
         */
        shift = prec_digits + LEXBOR_DENOM_LOG
            - LEXBOR_DIYFP_SIGNIFICAND_SIZE + 1;

        value = lexbor_diyfp_shift_right(value, shift);

        /*
         * Add 1 for the lost precision of error, and NXT_DENOM
         * for the lost precision of value.significand.
         */
        error = (error >> shift) + 1 + LEXBOR_DENOM;
        prec_digits -= shift;
    }

    prec_bits = value.significand & (((uint64_t) 1 << prec_digits) - 1);
    prec_bits *= LEXBOR_DENOM;

    half_way = (uint64_t) 1 << (prec_digits - 1);
    half_way *= LEXBOR_DENOM;

    rounded = lexbor_diyfp_shift_right(value, prec_digits);

    if (prec_bits >= half_way + error) {
        rounded.significand++;
        *certain = true;
    }
    else {
        *certain = half_way >= (uint64_t) error
                   && prec_bits <= half_way - (uint64_t) error;
    }

    return lexbor_diyfp_2d(rounded);
}

static void
lexbor_strtod_bignum_mul_add(lexbor_strtod_bignum_t *num, uint32_t mul,
                             uint32_t add)
{
    size_t i;
    uint64_t carry;

    carry = add;

    for (i = 0; i < num->length; i++) {
        carry += (uint64_t) num->limbs[i] * mul;
        num->limbs[i] = (uint32_t) carry;
        carry >>= 32;
    }

    if (carry != 0) {
        if (num->length == LEXBOR_STRTOD_BIGNUM_LIMBS) {
            num->overflow = true;
            return;
        }

        num->limbs[num->length++] = (uint32_t) carry;
    }
}

static void
lexbor_strtod_bignum_digits(lexbor_strtod_bignum_t *num,
                            const lxb_char_t *start, size_t length)
{
    size_t i, n;
    uint32_t chunk, mul;

    num->length = 0;
    num->overflow = false;

    while (length != 0) {
        n = (length < 9) ? length : 9;

        chunk = 0;
        mul = 1;

        for (i = 0; i < n; i++) {
            chunk = chunk * 10 + (uint32_t) (start[i] - '0');
            mul *= 10;
        }

        lexbor_strtod_bignum_mul_add(num, mul, chunk);

        start += n;
        length -= n;
    }
}

static void
lexbor_strtod_bignum_pow5(lexbor_strtod_bignum_t *num, unsigned exp)
{
    static const uint32_t pow5[14] = {
        1, 5, 25, 125, 625, 3125, 15625, 78125, 390625, 1953125, 9765625,
        48828125, 244140625, 1220703125
    };

    while (exp >= 13) {
        lexbor_strtod_bignum_mul_add(num, pow5[13], 0);
        exp -= 13;
    }

    if (exp != 0) {
        lexbor_strtod_bignum_mul_add(num, pow5[exp], 0);
    }
}

static void
lexbor_strtod_bignum_shift(lexbor_strtod_bignum_t *num, unsigned shift)
{
    size_t i, words;
    unsigned bits;
    uint32_t top;

    if (num->length == 0) {
        return;
    }

    words = shift / 32;
    bits = shift % 32;

    top = (bits != 0) ? num->limbs[num->length - 1] >> (32 - bits) : 0;

    if (num->length + words + (top != 0) > LEXBOR_STRTOD_BIGNUM_LIMBS) {
        num->overflow = true;
        return;
    }

    if (top != 0) {
        num->limbs[num->length + words] = top;
    }

    for (i = num->length; i > 0; i--) {
        num->limbs[i - 1 + words] = num->limbs[i - 1] << bits;

        if (bits != 0 && i > 1) {
            num->limbs[i - 1 + words] |= num->limbs[i - 2] >> (32 - bits);
        }
    }

    for (i = 0; i < words; i++) {
        num->limbs[i] = 0;
    }

    num->length += words + (top != 0);
}

static int
lexbor_strtod_bignum_compare(const lexbor_strtod_bignum_t *a,
                             const lexbor_strtod_bignum_t *b)
{
    size_t i;

    if (a->length != b->length) {
        return (a->length < b->length) ? -1 : 1;
    }

    for (i = a->length; i > 0; i--) {
        if (a->limbs[i - 1] != b->limbs[i - 1]) {
            return (a->limbs[i - 1] < b->limbs[i - 1]) ? -1 : 1;
        }
    }

    return 0;
}

static double
lexbor_strtod_bignum_strtod(const lxb_char_t *start, size_t length, int exp,
                            bool above, double guess)
{
    int cmp, e2;
    long long pow2_value, pow2_half;
    uint64_t bits, m;
    double next;
    lexbor_strtod_bignum_t value, half;

    union {
        double   d;
        uint64_t u64;
    }
    u;

    u.d = guess;
    bits = u.u64;

    if ((bits & LEXBOR_DBL_EXPONENT_MASK) == LEXBOR_DBL_EXPONENT_MASK) {
        return guess;
    }

    if ((bits & LEXBOR_DBL_EXPONENT_MASK) == 0) {
        m = bits & LEXBOR_DBL_SIGNIFICAND_MASK;
        e2 = LEXBOR_DBL_EXPONENT_DENORMAL;
    }
    else {
        m = (bits & LEXBOR_DBL_SIGNIFICAND_MASK) | LEXBOR_DBL_HIDDEN_BIT;
        e2 = (int) ((bits & LEXBOR_DBL_EXPONENT_MASK)
                    >> LEXBOR_DBL_SIGNIFICAND_SIZE)
             - LEXBOR_DBL_EXPONENT_BIAS;
    }

    u.u64 = bits + 1;
    next = u.d;

    lexbor_strtod_bignum_digits(&value, start, length);

    half.limbs[0] = (uint32_t) (2 * m + 1);
    half.limbs[1] = (uint32_t) ((2 * m + 1) >> 32);
    half.length = (half.limbs[1] != 0) ? 2 : 1;
    half.overflow = false;

    pow2_half = (long long) e2 - 1;

    if (exp >= 0) {
        lexbor_strtod_bignum_pow5(&value, (unsigned) exp);
        pow2_value = exp;
    }
    else {
        lexbor_strtod_bignum_pow5(&half, (unsigned) -exp);
        pow2_value = 0;
        pow2_half -= exp;
    }

    if (pow2_value > pow2_half) {
        lexbor_strtod_bignum_shift(&value, (unsigned) (pow2_value - pow2_half));
    }
    else {
        lexbor_strtod_bignum_shift(&half, (unsigned) (pow2_half - pow2_value));
    }

    if (value.overflow || half.overflow) {
        return guess;
    }

    cmp = lexbor_strtod_bignum_compare(&value, &half);

    if (cmp == 0 && above) {
        cmp = 1;
    }

    if (cmp < 0) {
        return guess;
    }

    if (cmp > 0) {
        return next;
    }

    return ((m & 1) == 0) ? guess : next;
}

double
lexbor_strtod_internal(const lxb_char_t *start, size_t length, int exp)
{
    bool above, certain;
    size_t left, right;
    double guess;
    long long order;
    const lxb_char_t *p, *e;

    /* Trim leading zeroes. */

    p = start;
    e = p + length;

    while (p < e && *p == '0') {
        p++;
    }

    if (p == e) {
        return 0.0;
    }

    start = p;
    left = e - p;

    p = e - 1;

    while (*p == '0') {
        p--;
    }

    right = p - start + 1;

    if (left > LEXBOR_STRTOD_LEFT_MAX) {
        left = LEXBOR_STRTOD_LEFT_MAX;
    }

    order = (long long) exp + (long long) left;

    if (order - 1 >= LEXBOR_DECIMAL_POWER_MAX) {
        return INFINITY;
    }

    if (order <= LEXBOR_DECIMAL_POWER_MIN) {
        return 0.0;
    }

    above = false;

    if (right > LEXBOR_STRTOD_DIGITS_MAX) {
        right = LEXBOR_STRTOD_DIGITS_MAX;
        above = true;
    }

    length = right;
    exp = (int) (order - (long long) right);

#ifdef LEXBOR_STRTOD_EXACT
    if (length <= LEXBOR_EXACT_DIGITS_MAX
        && exp >= -LEXBOR_EXACT_POWER_MAX && exp <= LEXBOR_EXACT_POWER_MAX)
    {
        uint64_t significand;

        significand = 0;
        e = start + length;

        for (p = start; p < e; p++) {
            significand = significand * 10 + (*p - '0');
        }

        if (exp >= 0) {
            return (double) significand * lexbor_strtod_pow10[exp];
        }

        return (double) significand / lexbor_strtod_pow10[-exp];
    }
#endif

    guess = lexbor_strtod_diyfp_strtod(start, length, exp, &certain);

    if (certain) {
        return guess;
    }

    return lexbor_strtod_bignum_strtod(start, length, exp, above, guess);
}

#undef LEXBOR_DECIMAL_POWER_MAX
#undef LEXBOR_DECIMAL_POWER_MIN

#undef LEXBOR_UINT64_MAX
#undef LEXBOR_UINT64_DECIMAL_DIGITS_MAX
#undef LEXBOR_STRTOD_DIGITS_MAX
#undef LEXBOR_STRTOD_BIGNUM_LIMBS
#undef LEXBOR_STRTOD_LEFT_MAX

#undef LEXBOR_EXACT_DIGITS_MAX
#undef LEXBOR_EXACT_POWER_MAX
#undef LEXBOR_STRTOD_EXACT

#undef LEXBOR_DENOM_LOG
#undef LEXBOR_DENOM
