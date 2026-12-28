/*
 * Copyright (C) 2023-2024 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include "lexbor/punycode/punycode.h"
#include "lexbor/encoding/encoding.h"


enum {
    LXB_PUNYCODE_BASE = 36,
    LXB_PUNYCODE_TMIN = 1,
    LXB_PUNYCODE_TMAX = 26,
    LXB_PUNYCODE_SKEW = 38,
    LXB_PUNYCODE_DAMP = 700,
    LXB_PUNYCODE_INITIAL_BIAS = 72,
    LXB_PUNYCODE_INITIAL_N = 0x80,
    LXB_PUNYCODE_DELIMITER = 0x2D,
    LXB_PUNYCODE_SCAN_MAX = 16,
    LXB_PUNYCODE_DELTA_MAX_LENGTH = 10
};

typedef struct {
    lxb_codepoint_t cp;
    uint32_t        index;
}
lxb_punycode_insert_t;

typedef struct {
    lxb_codepoint_t cp;
    size_t          gap;
}
lxb_punycode_scan_t;

static const uint8_t lxb_punycode_map_digit[128] =
{
    0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24,
    0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24,
    0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24,
    0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24,
    0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x1a, 0x1b,
    0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x24,
    0x24, 0x24, 0x24, 0x24, 0x24, 0x00, 0x01, 0x02, 0x03, 0x04,
    0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e,
    0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18,
    0x19, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x00, 0x01, 0x02,
    0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c,
    0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16,
    0x17, 0x18, 0x19, 0x24, 0x24, 0x24, 0x24, 0x24
};


static lxb_status_t
lxb_punycode_callback_cp(const lxb_codepoint_t *cps, size_t len, void *ctx);


lxb_inline lxb_char_t *
lxb_punycode_encode_realloc(lxb_char_t *p, lxb_char_t **buf,
                            const lxb_char_t **end, const lxb_char_t *buffer)
{
    size_t cur_size = *end - *buf;
    size_t nsize = cur_size * 2;
    lxb_char_t *tmp;

    if (*buf == buffer) {
        tmp = lexbor_malloc(nsize);
        if (tmp == NULL) {
            return NULL;
        }

        memcpy(tmp, *buf, cur_size);
    }
    else {
        tmp = lexbor_realloc(*buf, nsize);
        if (tmp == NULL) {
            return lexbor_free(*buf);
        }
    }

    *buf = tmp;
    *end = tmp + nsize;

    return tmp + cur_size;
}

static char
lxb_punycode_encode_digit(size_t d) {
    return d + 22 + 75 * (d < 26);
}

lxb_inline size_t
lxb_punycode_decode_digit(lxb_codepoint_t cp)
{
    return (cp < 0x80) ? lxb_punycode_map_digit[cp] : LXB_PUNYCODE_BASE;
}

static size_t
lxb_punycode_adapt(size_t delta, size_t numpoints, bool firsttime)
{
    size_t k;

    delta = firsttime ? delta / LXB_PUNYCODE_DAMP : delta >> 1;
    delta += delta / numpoints;

    for (k = 0;
         delta > ((LXB_PUNYCODE_BASE - LXB_PUNYCODE_TMIN) * LXB_PUNYCODE_TMAX) / 2;
         k += LXB_PUNYCODE_BASE)
    {
        delta /= LXB_PUNYCODE_BASE - LXB_PUNYCODE_TMIN;
    }

    return k + (LXB_PUNYCODE_BASE - LXB_PUNYCODE_TMIN + 1)
           * delta / (delta + LXB_PUNYCODE_SKEW);
}

lxb_inline size_t
lxb_punycode_lowbit(size_t i)
{
    return i & (~i + 1);
}

lxb_inline size_t
lxb_punycode_tree_sum(const size_t *tree, size_t pos)
{
    size_t sum;

    for (sum = 0; pos > 0; pos -= lxb_punycode_lowbit(pos)) {
        sum += tree[pos];
    }

    return sum;
}

lxb_inline void
lxb_punycode_tree_add(size_t *tree, size_t length, size_t pos)
{
    for (pos += 1; pos <= length; pos += lxb_punycode_lowbit(pos)) {
        tree[pos] += 1;
    }
}

lxb_inline bool
lxb_punycode_before(const lxb_codepoint_t *cps, size_t a, size_t b)
{
    return cps[a] < cps[b] || (cps[a] == cps[b] && a < b);
}

static void
lxb_punycode_sift_down(size_t *order, size_t root, size_t length,
                       const lxb_codepoint_t *cps)
{
    size_t child, tmp;

    for (child = root * 2 + 1; child < length; child = root * 2 + 1) {
        if (child + 1 < length
            && lxb_punycode_before(cps, order[child], order[child + 1]))
        {
            child += 1;
        }

        if (lxb_punycode_before(cps, order[root], order[child]) == false) {
            break;
        }

        tmp = order[root];
        order[root] = order[child];
        order[child] = tmp;

        root = child;
    }
}

static void
lxb_punycode_sort(size_t *order, size_t length, const lxb_codepoint_t *cps)
{
    size_t i, tmp;

    for (i = length / 2; i > 0; i--) {
        lxb_punycode_sift_down(order, i - 1, length, cps);
    }

    for (i = length; i > 1; i--) {
        tmp = order[0];
        order[0] = order[i - 1];
        order[i - 1] = tmp;

        lxb_punycode_sift_down(order, 0, i - 1, cps);
    }
}

lxb_inline size_t *
lxb_punycode_encode_scratch(size_t length, size_t *scratch, size_t size)
{
    if (length > (SIZE_MAX / sizeof(size_t) - 1) / 2) {
        return NULL;
    }

    if (length * 2 + 1 <= size) {
        return scratch;
    }

    return lexbor_malloc((length * 2 + 1) * sizeof(size_t));
}

static lxb_status_t
lxb_punycode_encode_body(const lxb_codepoint_t *cps, size_t length,
                         size_t *order, size_t *tree, lxb_char_t *p,
                         lxb_char_t *buf, const lxb_char_t *end,
                         const lxb_char_t *buffer, lxb_punycode_encode_cb_f cb,
                         void *ctx)
{
    bool unchanged;
    size_t h, b, n, q, k, t, i, j, count, first, less, rank, prev,
           delta, bias;
    lxb_status_t status;
    lxb_codepoint_t m;

    b = p - buf;
    count = length - b;

    if (count == 0) {
        unchanged = true;
        goto done;
    }

    if (p > buf) {
        if (p >= end) {
            p = lxb_punycode_encode_realloc(p, &buf, &end, buffer);
            if (p == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }
        }

        *p++ = LXB_PUNYCODE_DELIMITER;
    }

    unchanged = false;

    for (i = 1; i <= length; i++) {
        j = i + lxb_punycode_lowbit(i);

        if (j <= length) {
            tree[j] += tree[i];
        }
    }

    lxb_punycode_sort(order, count, cps);

    n = LXB_PUNYCODE_INITIAL_N;
    bias = LXB_PUNYCODE_INITIAL_BIAS;
    delta = 0;
    h = b;
    first = 0;
    i = 0;

    while (i < count) {
        while (first < i) {
            lxb_punycode_tree_add(tree, length, order[first++]);
        }

        m = cps[order[i]];

        if (m - n > (UINT32_MAX - delta) / (h + 1)) {
            status = LXB_STATUS_ERROR_OVERFLOW;
            goto failed;
        }

        delta += (m - n) * (h + 1);
        n = m;

        less = h;
        prev = 0;

        do {
            rank = lxb_punycode_tree_sum(tree, order[i]);

            if (rank - prev > UINT32_MAX - delta) {
                status = LXB_STATUS_ERROR_OVERFLOW;
                goto failed;
            }

            delta += rank - prev;
            prev = rank;

            q = delta;
            k = LXB_PUNYCODE_BASE;

            for (;; k += LXB_PUNYCODE_BASE) {
                t = k <= bias ? LXB_PUNYCODE_TMIN :
                k >= bias + LXB_PUNYCODE_TMAX
                ? LXB_PUNYCODE_TMAX : k - bias;

                if (q < t) {
                    break;
                }

                if (p >= end) {
                    p = lxb_punycode_encode_realloc(p, &buf, &end, buffer);
                    if (p == NULL) {
                        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                    }
                }

                *p++ = lxb_punycode_encode_digit(t + (q - t)
                                                 % (LXB_PUNYCODE_BASE - t));
                q = (q - t) / (LXB_PUNYCODE_BASE - t);
            }

            if (p >= end) {
                p = lxb_punycode_encode_realloc(p, &buf, &end, buffer);
                if (p == NULL) {
                    return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                }
            }

            *p++ = lxb_punycode_encode_digit(q);
            bias = lxb_punycode_adapt(delta, h + 1, h == b);
            delta = 0;
            h += 1;
            i += 1;
        }
        while (i < count && cps[order[i]] == m);

        if (less - prev >= UINT32_MAX) {
            status = LXB_STATUS_ERROR_OVERFLOW;
            goto failed;
        }

        delta = less - prev + 1;
        n += 1;
    }

done:

    status = cb(buf, p - buf, ctx, unchanged);

failed:

    if (buf != buffer) {
        (void) lexbor_free(buf);
    }

    return status;
}

static lxb_status_t
lxb_punycode_encode_tree(const lxb_codepoint_t *cps, size_t length,
                         lxb_char_t *p, lxb_char_t *buf, const lxb_char_t *end,
                         const lxb_char_t *buffer, lxb_punycode_encode_cb_f cb,
                         void *ctx)
{
    size_t i, count;
    size_t *order, *tree, *mem;
    lxb_status_t status;
    size_t scratch[512];

    mem = lxb_punycode_encode_scratch(length, scratch,
                                      sizeof(scratch) / sizeof(size_t));
    if (mem == NULL) {
        if (buf != buffer) {
            (void) lexbor_free(buf);
        }

        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    tree = mem;
    order = mem + length + 1;
    count = 0;

    for (i = 0; i < length; i++) {
        if (cps[i] < 0x80) {
            tree[i + 1] = 1;
        }
        else {
            tree[i + 1] = 0;
            order[count++] = i;
        }
    }

    status = lxb_punycode_encode_body(cps, length, order, tree, p, buf, end,
                                      buffer, cb, ctx);

    if (mem != scratch) {
        (void) lexbor_free(mem);
    }

    return status;
}

static lxb_char_t *
lxb_punycode_encode_grow(lxb_char_t *buf, const lxb_char_t *buffer,
                         size_t used, size_t size)
{
    lxb_char_t *tmp;

    if (buf == buffer) {
        tmp = lexbor_malloc(size);
        if (tmp != NULL) {
            memcpy(tmp, buf, used);
        }

        return tmp;
    }

    tmp = lexbor_realloc(buf, size);
    if (tmp == NULL) {
        (void) lexbor_free(buf);
    }

    return tmp;
}

static lxb_status_t
lxb_punycode_encode_scan(const lxb_punycode_scan_t *scan, size_t count,
                         size_t length, size_t tail, lxb_char_t *p,
                         lxb_char_t *buf, const lxb_char_t *end,
                         const lxb_char_t *buffer, lxb_punycode_encode_cb_f cb,
                         void *ctx)
{
    size_t i, b, h, n, q, k, t, used, size, bias;
    uint64_t delta;
    lxb_status_t status;
    lxb_codepoint_t cp, m, next;

    b = p - buf;

    if (b != 0) {
        if (p >= end) {
            size = (end - buf) * 2;

            buf = lxb_punycode_encode_grow(buf, buffer, b, size);
            if (buf == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }

            p = buf + b;
            end = buf + size;
        }

        *p++ = LXB_PUNYCODE_DELIMITER;
    }

    m = scan[0].cp;

    for (i = 1; i < count; i++) {
        if (scan[i].cp < m) {
            m = scan[i].cp;
        }
    }

    n = LXB_PUNYCODE_INITIAL_N;
    bias = LXB_PUNYCODE_INITIAL_BIAS;
    delta = 0;
    h = b;

    for (;;) {
        if (m - n > (UINT32_MAX - delta) / (h + 1)) {
            status = LXB_STATUS_ERROR_OVERFLOW;
            goto failed;
        }

        delta += (m - n) * (h + 1);
        n = m;
        next = UINT32_MAX;

        for (i = 0; i < count; i++) {
            cp = scan[i].cp;
            delta += scan[i].gap;

            if (cp < n) {
                delta += 1;
                continue;
            }

            if (cp > n) {
                if (cp < next) {
                    next = cp;
                }

                continue;
            }

            if (delta > UINT32_MAX) {
                status = LXB_STATUS_ERROR_OVERFLOW;
                goto failed;
            }

            if (end - p < LXB_PUNYCODE_DELTA_MAX_LENGTH) {
                used = p - buf;
                size = (end - buf) * 2;

                buf = lxb_punycode_encode_grow(buf, buffer, used, size);
                if (buf == NULL) {
                    return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                }

                p = buf + used;
                end = buf + size;
            }

            q = (size_t) delta;

            for (k = LXB_PUNYCODE_BASE;; k += LXB_PUNYCODE_BASE) {
                t = k <= bias ? LXB_PUNYCODE_TMIN :
                k >= bias + LXB_PUNYCODE_TMAX
                ? LXB_PUNYCODE_TMAX : k - bias;

                if (q < t) {
                    break;
                }

                *p++ = lxb_punycode_encode_digit(t + (q - t)
                                                 % (LXB_PUNYCODE_BASE - t));
                q = (q - t) / (LXB_PUNYCODE_BASE - t);
            }

            *p++ = lxb_punycode_encode_digit(q);

            bias = lxb_punycode_adapt((size_t) delta, h + 1, h == b);
            delta = 0;
            h += 1;
        }

        delta += tail;

        if (delta >= UINT32_MAX) {
            status = LXB_STATUS_ERROR_OVERFLOW;
            goto failed;
        }

        if (h == length) {
            break;
        }

        delta += 1;
        n += 1;
        m = next;
    }

    status = cb(buf, p - buf, ctx, false);

failed:

    if (buf != buffer) {
        (void) lexbor_free(buf);
    }

    return status;
}

lxb_inline lxb_codepoint_t
lxb_punycode_encode_utf_8_decode(lxb_encoding_decode_t *decode,
                                 const lxb_char_t **data,
                                 const lxb_char_t *end)
{
    lxb_codepoint_t cp;
    const lxb_char_t *p;

    p = *data;

    if (*p < 0x80) {
        *data = p + 1;
        return *p;
    }

    if (*p >= 0xC2 && *p <= 0xDF && end - p >= 2 && (p[1] & 0xC0) == 0x80) {
        *data = p + 2;
        return ((lxb_codepoint_t) (*p & 0x1F) << 6) | (p[1] & 0x3F);
    }

    if ((*p & 0xF0) == 0xE0 && end - p >= 3
        && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80)
    {
        cp = ((lxb_codepoint_t) (*p & 0x0F) << 12)
             | ((lxb_codepoint_t) (p[1] & 0x3F) << 6) | (p[2] & 0x3F);

        if (cp >= 0x0800 && (cp < 0xD800 || cp > 0xDFFF)) {
            *data = p + 3;
            return cp;
        }
    }

    return lxb_encoding_decode_utf_8_single(decode, data, end);
}

static lxb_status_t
lxb_punycode_encode_utf_8_tree(const lxb_char_t *data,
                               const lxb_char_t *data_end,
                               lxb_codepoint_t *cps, size_t length,
                               lxb_char_t *p, lxb_char_t *buf,
                               const lxb_char_t *end, const lxb_char_t *buffer,
                               lxb_punycode_encode_cb_f cb, void *ctx)
{
    size_t i, count;
    size_t *order, *tree, *mem;
    lxb_status_t status;
    lxb_codepoint_t cp;
    lxb_encoding_decode_t decode;
    size_t scratch[512];

    mem = lxb_punycode_encode_scratch(length, scratch,
                                      sizeof(scratch) / sizeof(size_t));
    if (mem == NULL) {
        if (buf != buffer) {
            (void) lexbor_free(buf);
        }

        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    tree = mem;
    order = mem + length + 1;
    count = 0;

    (void) lxb_encoding_decode_init_single(&decode,
                                    lxb_encoding_data(LXB_ENCODING_UTF_8));

    for (i = 0; data < data_end; i++) {
        cp = lxb_punycode_encode_utf_8_decode(&decode, &data, data_end);
        if (cp > LXB_ENCODING_MAX_CODEPOINT) {
            if (buf != buffer) {
                (void) lexbor_free(buf);
            }

            status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
            goto done;
        }

        cps[i] = cp;

        if (cp < 0x80) {
            if (p >= end) {
                p = lxb_punycode_encode_realloc(p, &buf, &end, buffer);
                if (p == NULL) {
                    status = LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                    goto done;
                }
            }

            *p++ = cp;
            tree[i + 1] = 1;
        }
        else {
            tree[i + 1] = 0;
            order[count++] = i;
        }
    }

    status = lxb_punycode_encode_body(cps, length, order, tree, p, buf, end,
                                      buffer, cb, ctx);

done:

    if (mem != scratch) {
        (void) lexbor_free(mem);
    }

    return status;
}

lxb_status_t
lxb_punycode_encode(const lxb_char_t *data, size_t length,
                    lxb_punycode_encode_cb_f cb, void *ctx)
{
    size_t i, last, cp_length, count;
    uint8_t len;
    lxb_char_t *p, *buf;
    lxb_status_t status;
    lxb_codepoint_t cp, *cps;
    const lxb_char_t *data_p, *data_end, *end;
    lxb_encoding_decode_t decode;
    lxb_punycode_scan_t scan[LXB_PUNYCODE_SCAN_MAX];
    lxb_char_t buffer[4096];
    lxb_codepoint_t input[4096];

    /*
     * Make GCC happy.
     * length variable can be 0.
     */
    input[0] = 0x00;

    p = buffer;
    buf = buffer;
    end = buffer + sizeof(buffer);

    data_p = data;
    data_end = data + length;
    cp_length = 0;
    count = 0;

    while (data_p < data_end) {
        if (*data_p < 0x80) {
            data_p += 1;
            cp_length += 1;
            continue;
        }

        len = lxb_encoding_decode_utf_8_length(*data_p);
        if (len == 0) {
            return LXB_STATUS_ERROR_UNEXPECTED_DATA;
        }

        data_p += len;
        cp_length += 1;
        count += 1;
    }

    if (cp_length <= sizeof(input) / sizeof(lxb_codepoint_t)) {
        cps = input;
    }
    else {
        cps = lexbor_malloc(cp_length * sizeof(lxb_codepoint_t));
        if (cps == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }
    }

    if (count > LXB_PUNYCODE_SCAN_MAX) {
        status = lxb_punycode_encode_utf_8_tree(data, data_end, cps, cp_length,
                                                p, buf, end, buffer, cb, ctx);
        goto done;
    }

    data_p = data;
    last = 0;
    count = 0;

    (void) lxb_encoding_decode_init_single(&decode,
                                    lxb_encoding_data(LXB_ENCODING_UTF_8));

    for (i = 0; data_p < data_end; i++) {
        cp = lxb_punycode_encode_utf_8_decode(&decode, &data_p, data_end);
        if (cp > LXB_ENCODING_MAX_CODEPOINT) {
            if (buf != buffer) {
                (void) lexbor_free(buf);
            }

            status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
            goto done;
        }

        cps[i] = cp;

        if (cp < 0x80) {
            if (p >= end) {
                p = lxb_punycode_encode_realloc(p, &buf, &end, buffer);
                if (p == NULL) {
                    status = LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                    goto done;
                }
            }

            *p++ = cp;
        }
        else {
            if (count < LXB_PUNYCODE_SCAN_MAX) {
                scan[count].cp = cp;
                scan[count].gap = i - last;
                last = i + 1;
            }

            count += 1;
        }
    }

    if (count == 0) {
        status = cb(buf, p - buf, ctx, true);

        if (buf != buffer) {
            (void) lexbor_free(buf);
        }
    }
    else if (count <= LXB_PUNYCODE_SCAN_MAX) {
        status = lxb_punycode_encode_scan(scan, count, cp_length,
                                          cp_length - last, p, buf, end,
                                          buffer, cb, ctx);
    }
    else {
        status = lxb_punycode_encode_tree(cps, cp_length, p, buf, end, buffer,
                                          cb, ctx);
    }

done:

    if (cps != input) {
        (void) lexbor_free(cps);
    }

    return status;
}

lxb_status_t
lxb_punycode_encode_cp(const lxb_codepoint_t *cps, size_t length,
                       lxb_punycode_encode_cb_f cb, void *ctx)
{
    size_t i, last, count;
    lxb_char_t *p, *buf;
    lxb_status_t status;
    lxb_codepoint_t cp;
    const lxb_char_t *end;
    lxb_punycode_scan_t scan[LXB_PUNYCODE_SCAN_MAX];
    lxb_char_t buffer[1024];

    p = buffer;
    buf = buffer;
    end = buffer + sizeof(buffer);

    last = 0;
    count = 0;

    for (i = 0; i < length; i++) {
        cp = cps[i];

        if (cp < 0x80) {
            if (p >= end) {
                p = lxb_punycode_encode_realloc(p, &buf, &end, buffer);
                if (p == NULL) {
                    return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                }
            }

            *p++ = cp;
        }
        else {
            if (count < LXB_PUNYCODE_SCAN_MAX) {
                scan[count].cp = cp;
                scan[count].gap = i - last;
                last = i + 1;
            }

            count += 1;
        }
    }

    if (count == 0) {
        status = cb(buf, p - buf, ctx, true);

        if (buf != buffer) {
            (void) lexbor_free(buf);
        }

        return status;
    }

    if (count <= LXB_PUNYCODE_SCAN_MAX) {
        return lxb_punycode_encode_scan(scan, count, length, length - last, p,
                                        buf, end, buffer, cb, ctx);
    }

    return lxb_punycode_encode_tree(cps, length, p, buf, end, buffer, cb, ctx);
}

lxb_status_t
lxb_punycode_decode(const lxb_char_t *data, size_t length,
                    lexbor_serialize_cb_f cb, void *ctx)
{
    lexbor_serialize_ctx_t nctx = {.cb = cb, .ctx = ctx};

    return lxb_punycode_decode_cb_cp(data, length, lxb_punycode_callback_cp,
                                     &nctx);
}

static lxb_status_t
lxb_punycode_callback_cp(const lxb_codepoint_t *cps, size_t len, void *ctx)
{
    uint8_t i;
    size_t length;
    lxb_status_t status;
    const lxb_codepoint_t *cps_p, *cps_end;
    lexbor_serialize_ctx_t *nctx = ctx;
    lxb_char_t *p, *buf, *end;
    lxb_char_t buffer[4096];

    /*
     * Make GCC happy.
     * len variable can be 0.
     */
    buffer[0] = 0x00;

    cps_p = cps;
    cps_end = cps_p + len;
    length = 0;

    while (cps_p < cps_end) {
        i = lxb_encoding_encode_utf_8_length(*cps_p++);
        if (i == 0) {
            return LXB_STATUS_ERROR_UNEXPECTED_DATA;
        }

        length += i;
    }

    buf = buffer;
    end = buffer + sizeof(buffer);

    if (buf + length > end) {
        buf = lexbor_malloc(length);
        if (buf == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }

        end = buf + length;
    }

    p = buf;
    cps_p = cps;

    while (cps_p < cps_end) {
        (void) lxb_encoding_encode_utf_8_single(NULL, &p, end, *cps_p++);
    }

    status = nctx->cb(buf, p - buf, nctx->ctx);

    if (buf != buffer) {
        (void) lexbor_free(buf);
    }

    return status;
}

lxb_inline lxb_codepoint_t
lxb_punycode_decode_at(const void *data, size_t pos, bool is_cp)
{
    if (is_cp) {
        return ((const lxb_codepoint_t *) data)[pos];
    }

    return ((const lxb_char_t *) data)[pos];
}

lxb_inline size_t
lxb_punycode_tree_select(const size_t *tree, size_t length, size_t mask,
                         size_t index)
{
    size_t pos;

    for (pos = 0; mask != 0; mask >>= 1) {
        if (pos + mask <= length && tree[pos + mask] <= index) {
            pos += mask;
            index -= tree[pos];
        }
    }

    return pos;
}

lxb_inline void
lxb_punycode_tree_sub(size_t *tree, size_t length, size_t pos)
{
    for (pos += 1; pos <= length; pos += lxb_punycode_lowbit(pos)) {
        tree[pos] -= 1;
    }
}

static lxb_status_t
lxb_punycode_decode_tree(const void *data, size_t length, bool is_cp,
                         size_t in, size_t i, size_t bias, lxb_codepoint_t n,
                         const lxb_codepoint_t *out, size_t out_len,
                         lexbor_serialize_cb_cp_f cb, void *ctx)
{
    size_t j, k, t, w, h, oldi, digit, count, total, size, pos, mask;
    size_t *tree;
    lxb_status_t status;
    lxb_codepoint_t *res;
    lxb_punycode_insert_t *insert;

    count = (length - in) + 1;
    total = out_len + count;

    if (total > (SIZE_MAX - sizeof(size_t))
                / (sizeof(size_t) + sizeof(lxb_punycode_insert_t)
                   + sizeof(lxb_codepoint_t)))
    {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    size = (total + 1) * sizeof(size_t)
           + count * sizeof(lxb_punycode_insert_t)
           + total * sizeof(lxb_codepoint_t);

    tree = lexbor_malloc(size);
    if (tree == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    insert = (lxb_punycode_insert_t *) (tree + total + 1);
    res = (lxb_codepoint_t *) (insert + count);

    count = 0;

    for (;;) {
        insert[count].cp = n;
        insert[count].index = (uint32_t) i;

        count += 1;
        i += 1;

        if (in >= length) {
            break;
        }

        for (oldi = i, w = 1, k = LXB_PUNYCODE_BASE; ; k += LXB_PUNYCODE_BASE) {
            if (in >= length) {
                status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
                goto done;
            }

            digit = lxb_punycode_decode_digit(lxb_punycode_decode_at(data, in,
                                                                     is_cp));
            in += 1;

            if (digit >= LXB_PUNYCODE_BASE) {
                status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
                goto done;
            }

            if (digit > (UINT32_MAX - i) / w) {
                status = LXB_STATUS_ERROR_OVERFLOW;
                goto done;
            }

            i += digit * w;
            t = k <= bias ? LXB_PUNYCODE_TMIN
              : k >= bias + LXB_PUNYCODE_TMAX ? LXB_PUNYCODE_TMAX : k - bias;

            if (digit < t) {
                break;
            }

            if (w > UINT32_MAX / (LXB_PUNYCODE_BASE - t)) {
                status = LXB_STATUS_ERROR_OVERFLOW;
                goto done;
            }

            w *= (LXB_PUNYCODE_BASE - t);
        }

        h = out_len + count + 1;

        bias = lxb_punycode_adapt(i - oldi, h, oldi == 0);

        if (i / h > UINT32_MAX - n) {
            status = LXB_STATUS_ERROR_OVERFLOW;
            goto done;
        }

        n += i / h;
        i %= h;
    }

    total = out_len + count;
    mask = 1;

    while (mask <= total / 2) {
        mask <<= 1;
    }

    for (j = 1; j <= total; j++) {
        tree[j] = lxb_punycode_lowbit(j);
        res[j - 1] = 0x00;
    }

    while (count != 0) {
        count -= 1;

        pos = lxb_punycode_tree_select(tree, total, mask, insert[count].index);

        res[pos] = insert[count].cp;
        lxb_punycode_tree_sub(tree, total, pos);
    }

    for (pos = 0, j = 0; j < out_len; pos++) {
        if (res[pos] == 0x00) {
            res[pos] = out[j++];
        }
    }

    status = cb(res, total, ctx);

done:

    (void) lexbor_free(tree);

    return status;
}

lxb_status_t
lxb_punycode_decode_cp(const lxb_codepoint_t *data, size_t length,
                       lexbor_serialize_cb_cp_f cb, void *ctx)
{
    size_t digit, bias, k, t, i, h, in, j;
    uint64_t credit, delta, w;
    bool limited;
    const lxb_codepoint_t *delimiter, *data_p, *data_end;
    lxb_status_t status;
    lxb_codepoint_t cp, n;
    lxb_codepoint_t *p, *buf;
    lxb_codepoint_t buffer[4096];

    buf = buffer;

    if (length > sizeof(buffer) / sizeof(lxb_codepoint_t)) {
        if (length > SIZE_MAX / sizeof(lxb_codepoint_t)) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }

        buf = lexbor_malloc(length * sizeof(lxb_codepoint_t));
        if (buf == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }
    }

    p = buf;

    data_p = data;
    data_end = data + length;
    delimiter = data_end;

    while (delimiter != data) {
        delimiter -= 1;

        if (*delimiter == LXB_PUNYCODE_DELIMITER) {
            break;
        }
    }

    while (data_p < delimiter) {
        cp = *data_p++;

        if (cp >= 0x80) {
            status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
            goto done;
        }

        *p++ = cp;
    }

    i = 0;
    n = LXB_PUNYCODE_INITIAL_N;
    bias = LXB_PUNYCODE_INITIAL_BIAS;
    data_p = (delimiter != data) ? delimiter + 1: data;
    in = data_p - data;

    credit = (uint64_t) (p - buf) * 512;
    limited = length - in > 512;

    for (; in < length; p++) {
        for (delta = i, w = 1, k = LXB_PUNYCODE_BASE; ; k += LXB_PUNYCODE_BASE) {
            if (in >= length) {
                status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
                goto done;
            }

            cp = data[in++];
            digit = lxb_punycode_decode_digit(cp);

            if (digit >= LXB_PUNYCODE_BASE) {
                status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
                goto done;
            }

            delta += digit * w;

            if (delta > UINT32_MAX) {
                status = LXB_STATUS_ERROR_OVERFLOW;
                goto done;
            }

            t = k <= bias ? LXB_PUNYCODE_TMIN
            : k >= bias + LXB_PUNYCODE_TMAX ? LXB_PUNYCODE_TMAX : k - bias;

            if (digit < t) {
                break;
            }

            w *= LXB_PUNYCODE_BASE - t;

            if (w > UINT32_MAX) {
                status = LXB_STATUS_ERROR_OVERFLOW;
                goto done;
            }
        }

        h = (p - buf) + 1;

        bias = lxb_punycode_adapt((size_t) delta - i, h, i == 0);
        i = (size_t) delta;

        if (i / h > UINT32_MAX - n) {
            status = LXB_STATUS_ERROR_OVERFLOW;
            goto done;
        }

        n += i / h;
        i %= h;

        if (limited) {
            credit += 512;

            if ((h - 1) - i > credit) {
                status = lxb_punycode_decode_tree(data, length, true, in, i,
                                                  bias, n, buf, h - 1, cb,
                                                  ctx);
                goto done;
            }

            credit -= (h - 1) - i;
        }

        if ((h - 1) - i < 16) {
            for (j = h - 1; j > i; j--) {
                buf[j] = buf[j - 1];
            }
        }
        else {
            memmove(buf + i + 1, buf + i,
                    ((h - 1) - i) * sizeof(lxb_codepoint_t));
        }

        buf[i++] = n;
    }

    status = cb(buf, p - buf, ctx);

done:

    if (buffer != buf) {
        (void) lexbor_free(buf);
    }

    return status;
}

lxb_status_t
lxb_punycode_decode_cb_cp(const lxb_char_t *data, size_t length,
                          lexbor_serialize_cb_cp_f cb, void *ctx)
{
    size_t digit, bias, k, t, i, h, in, j;
    uint64_t credit, delta, w;
    bool limited;
    const lxb_char_t *delimiter, *data_p, *data_end;
    lxb_status_t status;
    lxb_codepoint_t cp, n;
    lxb_codepoint_t *p, *buf;
    lxb_codepoint_t buffer[4096];

    buf = buffer;

    if (length > sizeof(buffer) / sizeof(lxb_codepoint_t)) {
        if (length > SIZE_MAX / sizeof(lxb_codepoint_t)) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }

        buf = lexbor_malloc(length * sizeof(lxb_codepoint_t));
        if (buf == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }
    }

    p = buf;

    data_p = data;
    data_end = data + length;
    delimiter = data_end;

    while (delimiter != data) {
        delimiter -= 1;

        if (*delimiter == LXB_PUNYCODE_DELIMITER) {
            break;
        }
    }

    while (data_p < delimiter) {
        cp = *data_p++;

        if (cp >= 0x80) {
            status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
            goto done;
        }

        *p++ = cp;
    }

    i = 0;
    n = LXB_PUNYCODE_INITIAL_N;
    bias = LXB_PUNYCODE_INITIAL_BIAS;
    data_p = (delimiter != data) ? delimiter + 1: data;
    in = data_p - data;

    credit = (uint64_t) (p - buf) * 512;
    limited = length - in > 512;

    for (; in < length; p++) {
        for (delta = i, w = 1, k = LXB_PUNYCODE_BASE; ; k += LXB_PUNYCODE_BASE) {
            if (in >= length) {
                status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
                goto done;
            }

            cp = data[in++];
            digit = lxb_punycode_decode_digit(cp);

            if (digit >= LXB_PUNYCODE_BASE) {
                status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
                goto done;
            }

            delta += digit * w;

            if (delta > UINT32_MAX) {
                status = LXB_STATUS_ERROR_OVERFLOW;
                goto done;
            }

            t = k <= bias ? LXB_PUNYCODE_TMIN
              : k >= bias + LXB_PUNYCODE_TMAX ? LXB_PUNYCODE_TMAX : k - bias;

            if (digit < t) {
                break;
            }

            w *= LXB_PUNYCODE_BASE - t;

            if (w > UINT32_MAX) {
                status = LXB_STATUS_ERROR_OVERFLOW;
                goto done;
            }
        }

        h = (p - buf) + 1;

        bias = lxb_punycode_adapt((size_t) delta - i, h, i == 0);
        i = (size_t) delta;

        if (i / h > UINT32_MAX - n) {
            status = LXB_STATUS_ERROR_OVERFLOW;
            goto done;
        }

        n += i / h;
        i %= h;

        if (limited) {
            credit += 512;

            if ((h - 1) - i > credit) {
                status = lxb_punycode_decode_tree(data, length, false, in, i,
                                                  bias, n, buf, h - 1, cb,
                                                  ctx);
                goto done;
            }

            credit -= (h - 1) - i;
        }

        if ((h - 1) - i < 16) {
            for (j = h - 1; j > i; j--) {
                buf[j] = buf[j - 1];
            }
        }
        else {
            memmove(buf + i + 1, buf + i,
                    ((h - 1) - i) * sizeof(lxb_codepoint_t));
        }

        buf[i++] = n;
    }

    status = cb(buf, p - buf, ctx);

done:

    if (buffer != buf) {
        (void) lexbor_free(buf);
    }

    return status;
}
