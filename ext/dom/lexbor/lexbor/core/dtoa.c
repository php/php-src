/*
 * Copyright (C) 2019-2026 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include "lexbor/core/dtoa.h"
#include "lexbor/core/dtoa_res.h"


/*
 * Raffaello Giulietti, "The Schubfach way to render doubles", 2020-2021.
 */


#define LEXBOR_DTOA_SIGN_BIT       ((uint64_t) 1 << 63)
#define LEXBOR_DTOA_EXPONENT_MASK  ((uint64_t) 0x7FF << 52)
#define LEXBOR_DTOA_FRACTION_MASK  (((uint64_t) 1 << 52) - 1)
#define LEXBOR_DTOA_HIDDEN_BIT     ((uint64_t) 1 << 52)
#define LEXBOR_DTOA_ONE            ((uint64_t) 0x3FF << 52)
#define LEXBOR_DTOA_TWO_53         ((uint64_t) (1023 + 53) << 52)

#if defined(__SIZEOF_INT128__) && !defined(LEXBOR_DTOA_NO_INT128)
#define LEXBOR_DTOA_INT128
__extension__ typedef unsigned __int128 lexbor_dtoa_uint128_t;
#endif


static const lxb_char_t lexbor_dtoa_pairs[201] =
    "00010203040506070809"
    "10111213141516171819"
    "20212223242526272829"
    "30313233343536373839"
    "40414243444546474849"
    "50515253545556575859"
    "60616263646566676869"
    "70717273747576777879"
    "80818283848586878889"
    "90919293949596979899";


lxb_inline uint64_t
lexbor_dtoa_mul(uint64_t a, uint64_t b, uint64_t *high)
{
#ifdef LEXBOR_DTOA_INT128
    lexbor_dtoa_uint128_t p;

    p = (lexbor_dtoa_uint128_t) a * b;
    *high = (uint64_t) (p >> 64);

    return (uint64_t) p;
#else
    uint64_t a0, a1, b0, b1, p00, p01, p10, p11, mid;

    a0 = a & 0xFFFFFFFF;
    a1 = a >> 32;
    b0 = b & 0xFFFFFFFF;
    b1 = b >> 32;

    p00 = a0 * b0;
    p01 = a0 * b1;
    p10 = a1 * b0;
    p11 = a1 * b1;

    mid = (p00 >> 32) + (p01 & 0xFFFFFFFF) + (p10 & 0xFFFFFFFF);

    *high = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);

    return (mid << 32) | (p00 & 0xFFFFFFFF);
#endif
}

lxb_inline uint64_t
lexbor_dtoa_rop(const uint64_t *g, uint64_t y)
{
    uint64_t high, mid, low_high, low;

    mid = lexbor_dtoa_mul(g[0], y, &high);
    low = lexbor_dtoa_mul(g[1], y, &low_high);

    mid += low_high;
    high += mid < low_high;

    return high | ((mid | (low >> LEXBOR_DTOA_FRACTION_SHIFT)) != 0);
}

lxb_inline int
lexbor_dtoa_log10_pow2(int q)
{
    return (int) ((uint32_t) (q * LEXBOR_DTOA_LOG10_POW2_MUL
                              + LEXBOR_DTOA_LOG10_POW2_ADD)
                  >> LEXBOR_DTOA_LOG10_POW2_SHIFT)
           - LEXBOR_DTOA_LOG10_POW2_BIAS;
}

lxb_inline int
lexbor_dtoa_log10_3_4_pow2(int q)
{
    return (int) ((uint32_t) (q * LEXBOR_DTOA_LOG10_3_4_POW2_MUL
                              + LEXBOR_DTOA_LOG10_3_4_POW2_ADD)
                  >> LEXBOR_DTOA_LOG10_3_4_POW2_SHIFT)
           - LEXBOR_DTOA_LOG10_3_4_POW2_BIAS;
}

lxb_inline int
lexbor_dtoa_log2_pow10(int e)
{
    return (int) ((uint32_t) (e * LEXBOR_DTOA_LOG2_POW10_MUL
                              + LEXBOR_DTOA_LOG2_POW10_ADD)
                  >> LEXBOR_DTOA_LOG2_POW10_SHIFT)
           - LEXBOR_DTOA_LOG2_POW10_BIAS;
}

lxb_inline unsigned
lexbor_dtoa_length(uint64_t d)
{
    unsigned len;

    len = 1;

    if (d >= 100000000) {
        len += 8;
        d /= 100000000;

        if (d >= 100000000) {
            len += 8;
            d /= 100000000;
        }
    }

    if (d >= 10000) {
        len += 4;
        d /= 10000;
    }

    if (d >= 100) {
        len += 2;
        d /= 100;
    }

    return len + (d >= 10);
}

lxb_inline uint64_t
lexbor_dtoa_trim(uint64_t d, int *e)
{
    uint64_t t;

    if (d % 10 != 0) {
        return d;
    }

    t = d / 100000000;

    if (t * 100000000 == d) {
        d = t;
        *e += 8;

        t = d / 100000000;

        if (t * 100000000 == d) {
            d = t;
            *e += 8;
        }
    }

    t = d / 10000;

    if (t * 10000 == d) {
        d = t;
        *e += 4;
    }

    t = d / 100;

    if (t * 100 == d) {
        d = t;
        *e += 2;
    }

    t = d / 10;

    if (t * 10 == d) {
        d = t;
        *e += 1;
    }

    return d;
}

lxb_inline void
lexbor_dtoa_put(lxb_char_t *end, uint64_t d)
{
    unsigned i;
    uint32_t low;
    uint64_t t;

    while (d >= 100000000) {
        t = d / 100000000;
        low = (uint32_t) (d - t * 100000000);
        d = t;

        for (i = 0; i < 4; i++) {
            end -= 2;
            memcpy(end, &lexbor_dtoa_pairs[(low % 100) * 2], 2);
            low /= 100;
        }
    }

    low = (uint32_t) d;

    while (low >= 100) {
        end -= 2;
        memcpy(end, &lexbor_dtoa_pairs[(low % 100) * 2], 2);
        low /= 100;
    }

    if (low >= 10) {
        memcpy(end - 2, &lexbor_dtoa_pairs[low * 2], 2);
    }
    else {
        end[-1] = (lxb_char_t) ('0' + low);
    }
}

lxb_inline uint64_t
lexbor_dtoa_decimal(uint64_t bits, int *e)
{
    int q, k, h;
    unsigned be, odd, low, high;
    uint64_t f, c, cb, cbl, cbr, vb, vbl, vbr, s, sp;
    const uint64_t *g;

    f = bits & LEXBOR_DTOA_FRACTION_MASK;
    be = (unsigned) (bits >> 52);

    if (be != 0) {
        c = f | LEXBOR_DTOA_HIDDEN_BIT;
        q = (int) be - 1075;
    }
    else {
        c = f;
        q = -1074;
    }

    if (q <= 0 && q >= -52 && (c & (((uint64_t) 1 << -q) - 1)) == 0) {
        *e = 0;
        return c >> -q;
    }

    odd = (unsigned) (c & 1);

    cb = c << 2;
    cbr = cb + 2;

    if (f == 0 && be > 1) {
        cbl = cb - 1;
        k = lexbor_dtoa_log10_3_4_pow2(q);
    }
    else {
        cbl = cb - 2;
        k = lexbor_dtoa_log10_pow2(q);
    }

    h = q + lexbor_dtoa_log2_pow10(-k) + 1;
    g = lexbor_dtoa_pow10[-k - LEXBOR_DTOA_POW10_MIN];

    vbl = lexbor_dtoa_rop(g, cbl << h) + odd;
    vb = lexbor_dtoa_rop(g, cb << h);
    vbr = lexbor_dtoa_rop(g, cbr << h) - odd;

    s = vb >> 2;
    sp = s / 10;

    low = vbl <= sp * 40;
    high = sp * 40 + 40 <= vbr;

    if (low != high) {
        *e = k + 1;
        return sp + high;
    }

    *e = k;

    low = vbl <= s * 4;
    high = s * 4 + 4 <= vbr;

    if (low != high) {
        return s + high;
    }

    return s + (vb > s * 4 + 2 || (vb == s * 4 + 2 && (s & 1) != 0));
}

size_t
lexbor_dtoa_shortest(double value, lxb_char_t *digits, int *exp)
{
    int e;
    unsigned k;
    uint64_t bits, d;

    memcpy(&bits, &value, sizeof(double));

    if (bits == 0 || bits >= LEXBOR_DTOA_EXPONENT_MASK) {
        return 0;
    }

    d = lexbor_dtoa_decimal(bits, &e);
    d = lexbor_dtoa_trim(d, &e);

    k = lexbor_dtoa_length(d);
    lexbor_dtoa_put(digits + k, d);

    *exp = e + (int) k;

    return k;
}

static size_t
lexbor_dtoa_string(double value, lxb_char_t *begin)
{
    int n, e, i;
    unsigned k;
    uint64_t bits, d;
    lxb_char_t *p;

    memcpy(&bits, &value, sizeof(double));

    p = begin;

    if ((bits & LEXBOR_DTOA_EXPONENT_MASK) == LEXBOR_DTOA_EXPONENT_MASK) {
        if ((bits & LEXBOR_DTOA_FRACTION_MASK) != 0) {
            memcpy(p, "NaN", 3);
            return 3;
        }

        if ((bits & LEXBOR_DTOA_SIGN_BIT) != 0) {
            *p++ = '-';
        }

        memcpy(p, "Infinity", 8);

        return (p - begin) + 8;
    }

    if ((bits & ~LEXBOR_DTOA_SIGN_BIT) == 0) {
        *p = '0';
        return 1;
    }

    if ((bits & LEXBOR_DTOA_SIGN_BIT) != 0) {
        *p++ = '-';
        bits &= ~LEXBOR_DTOA_SIGN_BIT;
    }

    if (bits >= LEXBOR_DTOA_ONE && bits < LEXBOR_DTOA_TWO_53) {
        e = (int) (bits >> 52) - 1075;
        d = (bits & LEXBOR_DTOA_FRACTION_MASK) | LEXBOR_DTOA_HIDDEN_BIT;

        if ((d & (((uint64_t) 1 << -e) - 1)) == 0) {
            d >>= -e;
            k = lexbor_dtoa_length(d);
            lexbor_dtoa_put(p + k, d);

            return (p - begin) + k;
        }
    }

    d = lexbor_dtoa_decimal(bits, &e);
    d = lexbor_dtoa_trim(d, &e);

    k = lexbor_dtoa_length(d);
    n = e + (int) k;

    if ((int) k <= n && n <= 21) {
        lexbor_dtoa_put(p + k, d);
        p += k;

        for (i = (int) k; i < n; i++) {
            *p++ = '0';
        }
    }
    else if (0 < n && n <= 21) {
        lexbor_dtoa_put(p + k + 1, d);

        for (i = 0; i < n; i++) {
            p[i] = p[i + 1];
        }

        p[n] = '.';
        p += k + 1;
    }
    else if (-6 < n && n <= 0) {
        *p++ = '0';
        *p++ = '.';

        for (i = n; i < 0; i++) {
            *p++ = '0';
        }

        lexbor_dtoa_put(p + k, d);
        p += k;
    }
    else {
        lexbor_dtoa_put(p + k + 1, d);

        p[0] = p[1];

        if (k > 1) {
            p[1] = '.';
            p += k + 1;
        }
        else {
            p += 1;
        }

        *p++ = 'e';

        e = n - 1;

        if (e < 0) {
            *p++ = '-';
            e = -e;
        }
        else {
            *p++ = '+';
        }

        if (e >= 100) {
            *p++ = (lxb_char_t) ('0' + e / 100);
            e %= 100;

            memcpy(p, &lexbor_dtoa_pairs[e * 2], 2);
            p += 2;
        }
        else if (e >= 10) {
            memcpy(p, &lexbor_dtoa_pairs[e * 2], 2);
            p += 2;
        }
        else {
            *p++ = (lxb_char_t) ('0' + e);
        }
    }

    return p - begin;
}

size_t
lexbor_dtoa(double value, lxb_char_t *begin, size_t len)
{
    size_t length;
    lxb_char_t buf[LEXBOR_DTOA_LENGTH_MAX];

    if (len >= LEXBOR_DTOA_LENGTH_MAX) {
        return lexbor_dtoa_string(value, begin);
    }

    if (len == 0) {
        return 0;
    }

    length = lexbor_dtoa_string(value, buf);

    if (length > len) {
        length = len;
    }

    memcpy(begin, buf, length);

    return length;
}

/*
 * The longest exact decimal of a double has the 767 digits of
 * (2^53 - 1) * 5^1074, which is below 2^2547 and fits in 80 limbs.
 */
#define LEXBOR_DTOA_EXACT_LIMBS       80
#define LEXBOR_DTOA_EXACT_DIGITS_MAX  767


typedef struct {
    uint32_t limbs[LEXBOR_DTOA_EXACT_LIMBS];
    size_t   length;
}
lexbor_dtoa_big_t;

typedef struct {
    lxb_char_t *pos;
    lxb_char_t *end;
}
lexbor_dtoa_out_t;


lxb_inline void
lexbor_dtoa_out_char(lexbor_dtoa_out_t *out, lxb_char_t c)
{
    if (out->pos < out->end) {
        *out->pos++ = c;
    }
}

lxb_inline void
lexbor_dtoa_out_data(lexbor_dtoa_out_t *out, const lxb_char_t *data,
                     size_t length)
{
    if (length > (size_t) (out->end - out->pos)) {
        length = out->end - out->pos;
    }

    if (length != 0) {
        memcpy(out->pos, data, length);
        out->pos += length;
    }
}

lxb_inline void
lexbor_dtoa_out_zeros(lexbor_dtoa_out_t *out, size_t count)
{
    if (count > (size_t) (out->end - out->pos)) {
        count = out->end - out->pos;
    }

    if (count != 0) {
        memset(out->pos, '0', count);
        out->pos += count;
    }
}

static bool
lexbor_dtoa_out_sign(lexbor_dtoa_out_t *out, uint64_t bits)
{
    if ((bits & LEXBOR_DTOA_EXPONENT_MASK) == LEXBOR_DTOA_EXPONENT_MASK) {
        if ((bits & LEXBOR_DTOA_FRACTION_MASK) != 0) {
            lexbor_dtoa_out_data(out, (const lxb_char_t *) "nan", 3);
            return true;
        }

        if ((bits & LEXBOR_DTOA_SIGN_BIT) != 0) {
            lexbor_dtoa_out_char(out, '-');
        }

        lexbor_dtoa_out_data(out, (const lxb_char_t *) "inf", 3);

        return true;
    }

    if ((bits & LEXBOR_DTOA_SIGN_BIT) != 0) {
        lexbor_dtoa_out_char(out, '-');
    }

    return false;
}

static void
lexbor_dtoa_big_mul(lexbor_dtoa_big_t *big, uint32_t mul)
{
    size_t i;
    uint64_t carry;

    carry = 0;

    for (i = 0; i < big->length; i++) {
        carry += (uint64_t) big->limbs[i] * mul;
        big->limbs[i] = (uint32_t) carry;
        carry >>= 32;
    }

    if (carry != 0) {
        big->limbs[big->length++] = (uint32_t) carry;
    }
}

static uint32_t
lexbor_dtoa_big_div(lexbor_dtoa_big_t *big)
{
    size_t i;
    uint64_t rem;

    rem = 0;
    i = big->length;

    while (i != 0) {
        i--;

        rem = (rem << 32) | big->limbs[i];
        big->limbs[i] = (uint32_t) (rem / 1000000000);
        rem %= 1000000000;
    }

    while (big->length != 0 && big->limbs[big->length - 1] == 0) {
        big->length--;
    }

    return (uint32_t) rem;
}

static lxb_char_t *
lexbor_dtoa_exact(uint64_t bits, lxb_char_t *buf, size_t *length, int *exp)
{
    int e2;
    unsigned i, k, shift;
    uint32_t chunk;
    uint64_t m, d;
    lxb_char_t *end, *p;
    lexbor_dtoa_big_t big;

    static const uint32_t pow5[14] = {
        1, 5, 25, 125, 625, 3125, 15625, 78125, 390625, 1953125, 9765625,
        48828125, 244140625, 1220703125
    };

    m = bits & LEXBOR_DTOA_FRACTION_MASK;

    if ((bits & LEXBOR_DTOA_EXPONENT_MASK) != 0) {
        m |= LEXBOR_DTOA_HIDDEN_BIT;
        e2 = (int) (bits >> 52) - 1075;
    }
    else {
        e2 = -1074;
    }

    while ((m & 1) == 0) {
        m >>= 1;
        e2++;
    }

    end = buf + LEXBOR_DTOA_EXACT_DIGITS_MAX;
    p = end;
    *exp = 0;

    if (e2 >= 0 && e2 < 64 && (m >> (63 - e2)) == 0) {
        d = m << e2;
        goto digits64;
    }

    if (e2 < 0 && e2 >= -26) {
        k = (unsigned) -e2;
        d = (k > 13) ? (uint64_t) pow5[13] * pow5[k - 13] : pow5[k];

        if (m <= UINT64_MAX / d) {
            d *= m;
            *exp = e2;
            goto digits64;
        }
    }

    if (e2 >= 0) {
        memset(big.limbs, 0, sizeof(uint32_t) * (e2 / 32 + 3));

        shift = (unsigned) e2 % 32;
        i = (unsigned) e2 / 32;

        big.limbs[i] = (uint32_t) (m << shift);
        big.limbs[i + 1] = (uint32_t) ((m << shift) >> 32);
        big.limbs[i + 2] = (shift != 0) ? (uint32_t) (m >> (64 - shift)) : 0;
        big.length = i + 3;
    }
    else {
        big.limbs[0] = (uint32_t) m;
        big.limbs[1] = (uint32_t) (m >> 32);
        big.length = 2;

        k = (unsigned) -e2;

        while (k >= 13) {
            lexbor_dtoa_big_mul(&big, pow5[13]);
            k -= 13;
        }

        lexbor_dtoa_big_mul(&big, pow5[k]);

        *exp = e2;
    }

    while (big.length != 0 && big.limbs[big.length - 1] == 0) {
        big.length--;
    }

    while (big.length > 2) {
        chunk = lexbor_dtoa_big_div(&big);

        for (i = 0; i < 9; i++) {
            *--p = (lxb_char_t) ('0' + chunk % 10);
            chunk /= 10;
        }
    }

    d = big.limbs[0];

    if (big.length == 2) {
        d |= (uint64_t) big.limbs[1] << 32;
    }

digits64:

    while (d != 0) {
        *--p = (lxb_char_t) ('0' + d % 10);
        d /= 10;
    }

    while (end[-1] == '0') {
        end--;
        *exp += 1;
    }

    *length = end - p;

    return p;
}

static size_t
lexbor_dtoa_round(lxb_char_t *digits, size_t length, size_t keep)
{
    size_t i;
    lxb_char_t d;

    d = digits[keep];

    if (d < '5'
        || (d == '5' && keep + 1 == length
            && (keep == 0 || ((digits[keep - 1] - '0') & 1) == 0)))
    {
        return keep;
    }

    i = keep;

    while (i != 0 && digits[i - 1] == '9') {
        i--;
        digits[i] = '0';
    }

    if (i != 0) {
        digits[i - 1]++;
        return keep;
    }

    digits[0] = '1';
    memset(&digits[1], '0', keep);

    return keep + 1;
}

size_t
lexbor_dtoa_fixed(double value, size_t fraction, lxb_char_t *begin,
                  size_t len)
{
    int exp;
    size_t length, drop, integer, zeros;
    long long place;
    uint64_t bits;
    lxb_char_t *digits;
    lexbor_dtoa_out_t out;
    lxb_char_t buf[LEXBOR_DTOA_EXACT_DIGITS_MAX];

    memcpy(&bits, &value, sizeof(uint64_t));

    out.pos = begin;
    out.end = begin + len;

    if (lexbor_dtoa_out_sign(&out, bits)) {
        return out.pos - begin;
    }

    if ((bits & ~LEXBOR_DTOA_SIGN_BIT) == 0) {
        lexbor_dtoa_out_char(&out, '0');

        if (fraction != 0) {
            lexbor_dtoa_out_char(&out, '.');
            lexbor_dtoa_out_zeros(&out, fraction);
        }

        return out.pos - begin;
    }

    digits = lexbor_dtoa_exact(bits & ~LEXBOR_DTOA_SIGN_BIT, buf, &length,
                               &exp);

    place = (long long) exp;

    if (place < 0 && (size_t) -place > fraction) {
        drop = (size_t) -place - fraction;

        if (drop > length) {
            length = 0;
        }
        else {
            length = lexbor_dtoa_round(digits, length, length - drop);
        }

        place = -(long long) fraction;
    }

    if ((long long) length + place <= 0) {
        lexbor_dtoa_out_char(&out, '0');
        integer = 0;
    }
    else if (place >= 0) {
        lexbor_dtoa_out_data(&out, digits, length);
        lexbor_dtoa_out_zeros(&out, (size_t) place);
        integer = length;
    }
    else {
        integer = (size_t) ((long long) length + place);
        lexbor_dtoa_out_data(&out, digits, integer);
    }

    if (fraction == 0) {
        return out.pos - begin;
    }

    lexbor_dtoa_out_char(&out, '.');

    if (place >= 0) {
        lexbor_dtoa_out_zeros(&out, fraction);
        return out.pos - begin;
    }

    if ((long long) length + place < 0) {
        zeros = (size_t) (-((long long) length + place));
        lexbor_dtoa_out_zeros(&out, zeros);
    }
    else {
        zeros = 0;
    }

    lexbor_dtoa_out_data(&out, &digits[integer], length - integer);
    lexbor_dtoa_out_zeros(&out, fraction - zeros - (length - integer));

    return out.pos - begin;
}

size_t
lexbor_dtoa_general(double value, size_t precision, lxb_char_t *begin,
                    size_t len)
{
    int exp, x;
    size_t length, ilen;
    uint64_t bits;
    lxb_char_t *digits;
    lexbor_dtoa_out_t out;
    lxb_char_t buf[LEXBOR_DTOA_EXACT_DIGITS_MAX];
    lxb_char_t num[4];

    memcpy(&bits, &value, sizeof(uint64_t));

    out.pos = begin;
    out.end = begin + len;

    if (lexbor_dtoa_out_sign(&out, bits)) {
        return out.pos - begin;
    }

    if ((bits & ~LEXBOR_DTOA_SIGN_BIT) == 0) {
        lexbor_dtoa_out_char(&out, '0');
        return out.pos - begin;
    }

    if (precision == 0) {
        precision = 1;
    }

    digits = lexbor_dtoa_exact(bits & ~LEXBOR_DTOA_SIGN_BIT, buf, &length,
                               &exp);

    if (length > precision) {
        exp += (int) (length - precision);
        length = lexbor_dtoa_round(digits, length, precision);
    }

    while (digits[length - 1] == '0') {
        length--;
        exp++;
    }

    x = (int) length - 1 + exp;

    if (x < -4 || (x >= 0 && (size_t) x >= precision)) {
        lexbor_dtoa_out_char(&out, digits[0]);

        if (length > 1) {
            lexbor_dtoa_out_char(&out, '.');
            lexbor_dtoa_out_data(&out, &digits[1], length - 1);
        }

        lexbor_dtoa_out_char(&out, 'e');
        lexbor_dtoa_out_char(&out, (x < 0) ? '-' : '+');

        if (x < 0) {
            x = -x;
        }

        ilen = 0;

        do {
            num[3 - ilen++] = (lxb_char_t) ('0' + x % 10);
            x /= 10;
        }
        while (x != 0);

        if (ilen == 1) {
            num[3 - ilen++] = '0';
        }

        lexbor_dtoa_out_data(&out, &num[4 - ilen], ilen);

        return out.pos - begin;
    }

    if (x < 0) {
        lexbor_dtoa_out_data(&out, (const lxb_char_t *) "0.", 2);
        lexbor_dtoa_out_zeros(&out, (size_t) (-x - 1));
        lexbor_dtoa_out_data(&out, digits, length);

        return out.pos - begin;
    }

    ilen = (size_t) x + 1;

    if (length <= ilen) {
        lexbor_dtoa_out_data(&out, digits, length);
        lexbor_dtoa_out_zeros(&out, ilen - length);

        return out.pos - begin;
    }

    lexbor_dtoa_out_data(&out, digits, ilen);
    lexbor_dtoa_out_char(&out, '.');
    lexbor_dtoa_out_data(&out, &digits[ilen], length - ilen);

    return out.pos - begin;
}

size_t
lexbor_dtoa_hex(double value, lxb_char_t *begin, size_t len)
{
    int exp;
    size_t i, length;
    uint64_t bits, f;
    lexbor_dtoa_out_t out;
    lxb_char_t num[13];

    static const lxb_char_t hex[] = "0123456789abcdef";

    memcpy(&bits, &value, sizeof(uint64_t));

    out.pos = begin;
    out.end = begin + len;

    if (lexbor_dtoa_out_sign(&out, bits)) {
        return out.pos - begin;
    }

    f = bits & LEXBOR_DTOA_FRACTION_MASK;

    if ((bits & ~LEXBOR_DTOA_SIGN_BIT) == 0) {
        lexbor_dtoa_out_data(&out, (const lxb_char_t *) "0x0p+0", 6);
        return out.pos - begin;
    }

    if ((bits & LEXBOR_DTOA_EXPONENT_MASK) != 0) {
        exp = (int) ((bits & ~LEXBOR_DTOA_SIGN_BIT) >> 52) - 1023;
    }
    else {
        exp = -1022;

        while ((f & LEXBOR_DTOA_HIDDEN_BIT) == 0) {
            f <<= 1;
            exp--;
        }

        f &= LEXBOR_DTOA_FRACTION_MASK;
    }

    lexbor_dtoa_out_data(&out, (const lxb_char_t *) "0x1", 3);

    if (f != 0) {
        length = 13;

        while ((f & 0xF) == 0) {
            f >>= 4;
            length--;
        }

        i = length;

        while (i != 0) {
            i--;
            num[i] = hex[f & 0xF];
            f >>= 4;
        }

        lexbor_dtoa_out_char(&out, '.');
        lexbor_dtoa_out_data(&out, num, length);
    }

    lexbor_dtoa_out_char(&out, 'p');
    lexbor_dtoa_out_char(&out, (exp < 0) ? '-' : '+');

    if (exp < 0) {
        exp = -exp;
    }

    i = sizeof(num);

    do {
        num[--i] = (lxb_char_t) ('0' + exp % 10);
        exp /= 10;
    }
    while (exp != 0);

    lexbor_dtoa_out_data(&out, &num[i], sizeof(num) - i);

    return out.pos - begin;
}
