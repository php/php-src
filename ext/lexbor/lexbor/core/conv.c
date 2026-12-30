/*
 * Copyright (C) 2018 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include <math.h>
#include <float.h>

#include "lexbor/core/conv.h"
#include "lexbor/core/dtoa.h"
#include "lexbor/core/strtod.h"


size_t
lexbor_conv_float_to_data(double num, lxb_char_t *buf, size_t len)
{
    return lexbor_dtoa(num, buf, len);
}

size_t
lexbor_conv_long_to_data(long num, lxb_char_t *buf, size_t len)
{
    return lexbor_conv_int64_to_data((int64_t) num, buf, len);
}

size_t
lexbor_conv_int64_to_data(int64_t num, lxb_char_t *buf, size_t len)
{
    uint64_t mag, tmp;
    size_t have_minus, i, length;

    static const lxb_char_t *digits = (const lxb_char_t *) "0123456789";

    if (len == 0) {
        return 0;
    }

    if (num == 0) {
        buf[0] = '0';

        if (len > 1) {
            buf[1] = '\0';
        }

        return 1;
    }

    if (num < 0) {
        mag = (uint64_t) 0 - (uint64_t) num;
        have_minus = 1;
    }
    else {
        mag = (uint64_t) num;
        have_minus = 0;
    }

    length = have_minus;
    tmp = mag;

    while (tmp != 0) {
        length += 1;
        tmp /= 10;
    }

    if (len < length) {
        i = (length + have_minus) - len;

        while (i != have_minus) {
            i -= 1;
            mag /= 10;
        }

        length = len;
    }

    if (have_minus) {
        buf[0] = '-';
    }

    i = length;
    if (length < len) {
        buf[length] = '\0';
    }

    while (i != have_minus) {
        i -= 1;
        buf[i] = digits[mag % 10];
        mag /= 10;
    }

    return length;
}

double
lexbor_conv_data_to_double(const lxb_char_t **start, size_t len)
{
    int exp;
    long long exponent;
    lxb_char_t c, *pos;
    bool minus, ex_minus, above;
    double num;
    const lxb_char_t  *e, *p, *last, *end;
    lxb_char_t data[LEXBOR_STRTOD_SIGNIFICANT_MAX + 1];

    end = *start + len;

    exponent = 0;

    pos = data;
    last = data + LEXBOR_STRTOD_SIGNIFICANT_MAX;

    minus = false;
    above = false;

    if (*start < end) {
        switch (**start) {
            case '-':
                minus = true;
                /* fall through */
            case '+':
                (*start)++;
                /* fall through */
            default:
                break;
        }
    }

    for (p = *start; p < end; p++) {
        /* Values less than '0' become >= 208. */
        c = *p - '0';

        if (c > 9) {
            break;
        }

        if (pos < last) {
            if (pos != data || c != 0) {
                *pos++ = *p;
            }
        }
        else {
            exponent++;

            if (c != 0) {
                above = true;
            }
        }
    }

    /* Do not emit a '.', but adjust the exponent instead. */
    if (p < end && *p == '.') {

        for (p++; p < end; p++) {
            /* Values less than '0' become >= 208. */
            c = *p - '0';

            if (c > 9) {
                break;
            }

            if (pos < last) {
                if (pos != data || c != 0) {
                    *pos++ = *p;
                }

                exponent--;
            }
            else if (c != 0) {
                above = true;
            }
        }
    }

    e = p + 1;

    if (e < end && (*p == 'e' || *p == 'E')) {
        ex_minus = 0;

        if (e + 1 < end) {
            if (*e == '-') {
                e++;
                ex_minus = 1;
            }
            else if (*e == '+') {
                e++;
            }
        }

        /* Values less than '0' become >= 208. */
        c = *e - '0';

        if (c <= 9) {
            exp = c;

            for (p = e + 1; p < end; p++) {
                /* Values less than '0' become >= 208. */
                c = *p - '0';

                if (c > 9) {
                    break;
                }

                if (exp < INT_MAX / 10) {
                    exp = exp * 10 + c;
                }
            }

            exponent += ex_minus ? -(long long) exp : (long long) exp;
        }
    }

    *start = p;

    if (above) {
        *pos++ = '1';
        exponent--;
    }

    if (exponent > INT_MAX) {
        exponent = INT_MAX;
    }
    else if (exponent < INT_MIN) {
        exponent = INT_MIN;
    }

    num = lexbor_strtod_internal(data, pos - data, (int) exponent);

    if (minus) {
        num = -num;
    }

    return num;
}

unsigned long
lexbor_conv_data_to_ulong(const lxb_char_t **data, size_t length)
{
    lxb_char_t c;
    const lxb_char_t *p = *data;
    const lxb_char_t *end = p + length;
    unsigned long number = 0;

    for (; p < end; p++) {
        c = *p - '0';

        if (c > 9) {
            goto done;
        }

        if (number >= ULONG_MAX / 10
            && (number > ULONG_MAX / 10 || c > ULONG_MAX % 10))
        {
            goto done;
        }

        number = c + number * 10;
    }

done:

    *data = p;

    return number;
}

long
lexbor_conv_data_to_long(const lxb_char_t **data, size_t length)
{
    bool minus;
    lxb_char_t c;
    const lxb_char_t *p;
    const lxb_char_t *end;
    long number = 0;

    minus = false;
    p = *data;
    end = p + length;

    if (p < end) {
        switch (*p) {
            case '-':
                minus = true;
                /* fall through */
            case '+':
                p++;
                /* fall through */
            default:
                break;
        }
    }

    for (; p < end; p++) {
        c = *p - '0';

        if (c > 9) {
            break;
        }

        if (number >= LONG_MAX / 10
            && (number > LONG_MAX / 10 || c > LONG_MAX % 10))
        {
            break;
        }

        number = c + number * 10;
    }

    *data = p;

    return (minus) ? -number : number;
}

unsigned
lexbor_conv_data_to_uint(const lxb_char_t **data, size_t length)
{
    lxb_char_t c;
    const lxb_char_t *p = *data;
    const lxb_char_t *end = p + length;
    unsigned number = 0;

    for (; p < end; p++) {
        c = *p - '0';

        if (c > 9) {
            goto done;
        }

        if (number >= UINT_MAX / 10
            && (number > UINT_MAX / 10 || c > UINT_MAX % 10))
        {
            goto done;
        }

        number = c + number * 10;
    }

done:

    *data = p;

    return number;
}

size_t
lexbor_conv_dec_to_hex(uint32_t number, lxb_char_t *out, size_t length,
                       bool upper)
{
    lxb_char_t c;
    size_t len;
    uint32_t tmp;
    const lxb_char_t *map_str;

    static const lxb_char_t map_str_l[] = "0123456789abcdef";
    static const lxb_char_t map_str_u[] = "0123456789ABCDEF";

    map_str = (upper) ? map_str_u : map_str_l;

    if (number != 0) {
        tmp = number;
        len = 0;

        while (tmp != 0) {
            len += 1;
            tmp /= 16;
        }
    }
    else {
        if (length > 0) {
            out[0] = '0';
            return 1;
        }

        return 0;
    }

    while (len > length) {
        number /= 16;
        len -= 1;
    }

    tmp = (uint32_t) len;

    while (tmp != 0) {
        tmp -= 1;
        c = number % 16;
        number = number / 16;
        out[tmp] = map_str[c];
    }

    return len;
}
