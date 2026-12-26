/*
 * Copyright (C) 2019-2026 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#ifndef LEXBOR_DTOA_H
#define LEXBOR_DTOA_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lexbor/core/base.h"


/* The most digits of the shortest decimal of a double. */
#define LEXBOR_DTOA_DIGITS_MAX 17

/*
 * The longest string of lexbor_dtoa(): "-0.0000012345678901234567";
 * "-1.2345678901234567e-308" is one shorter.
 */
#define LEXBOR_DTOA_LENGTH_MAX 25


/*
 * Number::toString(value) with the radix 10, without a zero byte:
 * "NaN", "0" for 0 and -0, "Infinity", "-Infinity", else the digits of
 * lexbor_dtoa_shortest() with a sign, a point and an exponent as the
 * specification puts them.
 *
 * https://tc39.es/ecma262/#sec-numeric-types-number-tostring
 *
 * @param[in] The number.
 * @param[out] Buffer; LEXBOR_DTOA_LENGTH_MAX bytes always take the string.
 * @param[in] Size of the buffer: a longer string is cut to its first len
 * bytes.
 *
 * @return the number of bytes written, at most len.
 */
LXB_API size_t
lexbor_dtoa(double value, lxb_char_t *begin, size_t len);

/*
 * The shortest decimal of a positive finite double: the fewest digits
 * d1 d2 ... dk that read back as the double (rounded to the nearest, half
 * way to the even one); of those the nearest to the double, and of two as
 * near the even one, as note 2 of Number::toString recommends.  The double
 * is about 0.d1d2...dk * 10^n: k, n and the digits of s of the
 * specification.  No trailing zero, k is 1 to LEXBOR_DTOA_DIGITS_MAX.
 *
 * https://tc39.es/ecma262/#sec-numeric-types-number-tostring
 *
 * @param[in] The number.
 * @param[out] At least LEXBOR_DTOA_DIGITS_MAX bytes; ASCII digits, no zero
 * byte.
 * @param[out] n.
 *
 * @return k, the number of the digits; 0, with nothing written, if the
 * number is not positive or not finite.
 */
LXB_API size_t
lexbor_dtoa_shortest(double value, lxb_char_t *digits, int *exp);

/*
 * The longest string of lexbor_dtoa_fixed() with fraction digits after the
 * point: a sign, the 309 digits of the integer part of DBL_MAX, the point
 * and the digits.
 */
#define LEXBOR_DTOA_FIXED_LENGTH_MAX(fraction) (311 + (size_t) (fraction))

/*
 * The longest string of lexbor_dtoa_general() with precision: a sign, the
 * digits and a point, "e-308".
 */
#define LEXBOR_DTOA_GENERAL_LENGTH_MAX(precision) (8 + (size_t) (precision))

/* The longest string of lexbor_dtoa_hex(): "-0x1.fffffffffffffp+1023". */
#define LEXBOR_DTOA_HEX_LENGTH_MAX 24

/*
 * The functions below write a double as printf() of C does in the "C"
 * locale, whatever the locale of the process is: the decimal-point
 * character is always ".".  The digits are of the exact value of the
 * double, rounded to the nearest, half way to the even one.  A set sign
 * bit is "-" (also of -0 and of a negative number that rounds to 0),
 * infinity is "inf" and "-inf", and NaN is "nan" whatever its sign bit is.
 * No zero byte is written; a string longer than len bytes is cut to its
 * first len bytes.
 *
 * @return the number of bytes written, at most len.
 */

/*
 * "%.*f": the digits of the integer part, and, if fraction is not 0, the
 * point and fraction digits after it.
 */
LXB_API size_t
lexbor_dtoa_fixed(double value, size_t fraction, lxb_char_t *begin,
                  size_t len);

/*
 * "%.*g": with P the precision, 1 if it is 0, and X the power of ten of the
 * first digit of the number rounded to P significant digits: as "%.*f" with
 * P - 1 - X digits after the point if P > X >= -4, else as "%.*e" with P - 1
 * digits after the point and an exponent of at least two digits; then
 * without the trailing zeros of the digits after the point, and without
 * the point if no digit is left after it.
 */
LXB_API size_t
lexbor_dtoa_general(double value, size_t precision, lxb_char_t *begin,
                    size_t len);

/*
 * "%a": "0x0p+0" for zero, else "0x1", the point and the hexadecimal digits
 * of the rest of the significand without the trailing zeros (no point
 * without them), "p" and the power of two in decimal with its sign.  A
 * subnormal double is normalized too: the first digit is "1" for every
 * double that is not zero.
 */
LXB_API size_t
lexbor_dtoa_hex(double value, lxb_char_t *begin, size_t len);


#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LEXBOR_DTOA_H */
