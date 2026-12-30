/*
 * Copyright (C) 2023 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include "lexbor/unicode/idna.h"
#include "lexbor/unicode/idna_res.h"
#include "lexbor/unicode/unicode.h"
#include "lexbor/punycode/punycode.h"
#include "lexbor/encoding/encoding.h"


/*
 * Limits of VerifyDnsLength: https://www.unicode.org/reports/tr46/#ToASCII
 *
 * They are the DNS limits: https://www.rfc-editor.org/rfc/rfc1035#section-2.3.4
 * The length of a label is stored in 6 bits. A name takes up to 255 octets, two
 * of which, the length of the first label and the root label, are not in its
 * text form.
 */
#define LXB_UNICODE_IDNA_LABEL_MAX  63
#define LXB_UNICODE_IDNA_DOMAIN_MAX 253


typedef struct {
    lxb_unicode_idna_cb_f   cb;
    void                    *context;
    lxb_unicode_idna_flag_t flags;
    lxb_unicode_idna_bidi_t bidi;

    lxb_codepoint_t         *buf;
    lxb_codepoint_t         *p;
    lxb_codepoint_t         *end;
    lxb_codepoint_t         buffer[256];
}
lxb_unicode_idna_ctx_t;

typedef struct {
    lxb_char_t              buffer[4096];
    lxb_char_t              *p;
    lxb_char_t              *buf;
    const lxb_char_t        *end;
    lxb_unicode_idna_flag_t flags;
}
lxb_unicode_idna_ascii_ctx_t;

typedef struct {
    lxb_unicode_idna_flag_t flags;
    lxb_unicode_idna_bidi_t *bidi;
}
lxb_unicode_idna_ace_ctx_t;

typedef struct {
    const lxb_codepoint_t *p;
    const lxb_codepoint_t *end;
}
lxb_unicode_idna_nfc_ctx_t;


static lxb_status_t
lxb_unicode_idna_processing_body(lxb_unicode_idna_t *idna, const void *data,
                                 size_t len, lxb_unicode_idna_cb_f cb, void *ctx,
                                 lxb_unicode_idna_flag_t flags, bool is_cp);

static lxb_status_t
lxb_unicode_idna_norm_c_cb(const lxb_codepoint_t *cps, size_t len, void *ctx);

static lxb_status_t
lxb_unicode_idna_labels(const lxb_codepoint_t *cps, size_t len,
                        lxb_unicode_idna_ctx_t *context);

static lxb_status_t
lxb_unicode_idna_norm_c_send(const lxb_codepoint_t *cps,
                             const lxb_codepoint_t *p,
                             lxb_unicode_idna_ctx_t *context);

static lxb_status_t
lxb_unicode_idna_punycode_cb(const lxb_codepoint_t *cps, size_t len, void *ctx);

static lxb_status_t
lxb_unicode_idna_to_ascii_cb(const lxb_codepoint_t *part, size_t len,
                             void *ctx, lxb_status_t status);

static lxb_status_t
lxb_unicode_idna_to_ascii_body(lxb_unicode_idna_t *idna, const void *data,
                               size_t length, lexbor_serialize_cb_f cb, void *ctx,
                               lxb_unicode_idna_flag_t flags, bool is_cp);

static lxb_status_t
lxb_unicode_idna_ascii_puny_cb(const lxb_char_t *data, size_t length, void *ctx,
                               bool unchanged);

static lxb_status_t
lxb_unicode_idna_to_unicode_cb(const lxb_codepoint_t *part, size_t len,
                               void *ctx, lxb_status_t status);

static lxb_status_t
lxb_unicode_idna_to_unicode_body(lxb_unicode_idna_t *idna, const void *data,
                                 size_t length, lexbor_serialize_cb_f cb,
                                 void *ctx, lxb_unicode_idna_flag_t flags,
                                 bool is_cp);

static lxb_status_t
lxb_unicode_idna_ace_label_cb(const lxb_codepoint_t *cps, size_t len, void *ctx);

static lxb_status_t
lxb_unicode_idna_validity_decoded(const lxb_codepoint_t *cps, size_t len,
                                  lxb_unicode_idna_flag_t flags,
                                  lxb_unicode_idna_bidi_t *bidi);

static bool
lxb_unicode_idna_validity(const lxb_codepoint_t *cps, size_t length,
                          lxb_unicode_idna_flag_t flags,
                          lxb_unicode_idna_bidi_t *bidi, unsigned *props);

static bool
lxb_unicode_idna_hyphens(const lxb_codepoint_t *cps, size_t length,
                         lxb_unicode_idna_flag_t flags);

static bool
lxb_unicode_idna_joiners(const lxb_codepoint_t *cps, size_t length);

static bool
lxb_unicode_idna_bidi_rule(unsigned first, unsigned last, unsigned seen);

static lxb_status_t
lxb_unicode_idna_nfc(const lxb_codepoint_t *cps, size_t length);

static lxb_status_t
lxb_unicode_idna_nfc_cb(const lxb_codepoint_t *cps, size_t len, void *ctx);


static lxb_codepoint_t
lxb_unicode_idna_decode_utf_8(lxb_encoding_decode_t *decode,
                              const lxb_char_t **data, const lxb_char_t *end)
{
    lxb_codepoint_t cp;
    const lxb_char_t *p;

    p = *data;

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

    if (decode->encoding_data == NULL) {
        (void) lxb_encoding_decode_init_single(decode,
                                    lxb_encoding_data(LXB_ENCODING_UTF_8));
    }

    cp = lxb_encoding_decode_utf_8_single(decode, data, end);

    if (cp > LXB_ENCODING_MAX_CODEPOINT) {
        return LXB_ENCODING_REPLACEMENT_CODEPOINT;
    }

    return cp;
}

lxb_inline lxb_codepoint_t
lxb_unicode_idna_decode(lxb_encoding_decode_t *decode, const lxb_char_t **data,
                        const lxb_char_t *end)
{
    if (**data < 0x80) {
        return *(*data)++;
    }

    return lxb_unicode_idna_decode_utf_8(decode, data, end);
}

lxb_inline unsigned
lxb_unicode_idna_props_by_cp(lxb_codepoint_t cp)
{
    unsigned page;

    if (cp >= LXB_UNICODE_IDNA_PROPS_END) {
        return LXB_UNICODE_IDNA_PROP_INVALID;
    }

    page = lxb_unicode_idna_props_map[cp >> LXB_UNICODE_IDNA_PROPS_SHIFT];
    cp &= (1 << LXB_UNICODE_IDNA_PROPS_SHIFT) - 1;

    return lxb_unicode_idna_props[page][cp];
}

lxb_unicode_idna_t *
lxb_unicode_idna_create(void)
{
    return lexbor_malloc(sizeof(lxb_unicode_idna_t));
}

lxb_status_t
lxb_unicode_idna_init(lxb_unicode_idna_t *idna)
{
    if (idna == NULL) {
        return LXB_STATUS_ERROR_OBJECT_IS_NULL;
    }

    return lxb_unicode_normalizer_init(&idna->normalizer, LXB_UNICODE_NFC);
}

void
lxb_unicode_idna_clean(lxb_unicode_idna_t *idna)
{
    lxb_unicode_normalizer_clean(&idna->normalizer);
}

lxb_unicode_idna_t *
lxb_unicode_idna_destroy(lxb_unicode_idna_t *idna, bool self_destroy)
{
    if (idna == NULL) {
        return NULL;
    }

    (void) lxb_unicode_normalizer_destroy(&idna->normalizer, false);

    if (self_destroy) {
        return lexbor_free(idna);
    }

    return idna;
}

lxb_codepoint_t *
lxb_unicode_idna_realloc(lxb_codepoint_t *buf, const lxb_codepoint_t *buffer,
                         lxb_codepoint_t **buf_p, lxb_codepoint_t **buf_end,
                         size_t len)
{
    size_t nlen;
    lxb_codepoint_t *tmp;

    nlen = ((*buf_end - buf) * 4) + len;

    if (buf == buffer) {
        tmp = lexbor_malloc(nlen * sizeof(lxb_codepoint_t));
        if (tmp == NULL) {
            return NULL;
        }

        memcpy(tmp, buf, (*buf_p - buf) * sizeof(lxb_codepoint_t));
    }
    else {
        tmp = lexbor_realloc(buf, nlen * sizeof(lxb_codepoint_t));
        if (tmp == NULL) {
            return lexbor_free(buf);
        }
    }

    *buf_p = tmp + (*buf_p - buf);
    *buf_end = tmp + nlen;

    return tmp;
}

lxb_status_t
lxb_unicode_idna_processing(lxb_unicode_idna_t *idna, const lxb_char_t *data,
                            size_t length, lxb_unicode_idna_cb_f cb, void *ctx,
                            lxb_unicode_idna_flag_t flags)
{
    return lxb_unicode_idna_processing_body(idna, data, length, cb, ctx,
                                            flags, false);
}

lxb_status_t
lxb_unicode_idna_processing_cp(lxb_unicode_idna_t *idna,
                               const lxb_codepoint_t *cps, size_t length,
                               lxb_unicode_idna_cb_f cb, void *ctx,
                               lxb_unicode_idna_flag_t flags)
{
    return lxb_unicode_idna_processing_body(idna, cps, length, cb, ctx,
                                            flags, true);
}

static lxb_status_t
lxb_unicode_idna_processing_body(lxb_unicode_idna_t *idna, const void *data,
                                 size_t len, lxb_unicode_idna_cb_f cb, void *ctx,
                                 lxb_unicode_idna_flag_t flags, bool is_cp)
{
    bool need;
    size_t i, length;
    lxb_status_t status;
    lxb_codepoint_t cp, *buf, *buf_p, *buf_end;
    const lxb_char_t *end, *p;
    lxb_unicode_idna_type_t type;
    const lxb_unicode_idna_entry_t *udata;
    const lxb_codepoint_t *maps;
    lxb_unicode_idna_ctx_t context;
    lxb_encoding_decode_t decode;
    lxb_codepoint_t buffer[4096];

    buf = buffer;
    buf_p = buffer;
    buf_end = buffer + (sizeof(buffer) / sizeof(lxb_codepoint_t));

    p = data;
    len *= (is_cp) ? sizeof(lxb_codepoint_t) : 1;
    end = (const lxb_char_t *) data + len;

    decode.encoding_data = NULL;

    while (p < end) {
        if (is_cp) {
            cp = *((const lxb_codepoint_t *) p);
            p = (const lxb_char_t *) ((const lxb_codepoint_t *) p + 1);
        }
        else {
            cp = lxb_unicode_idna_decode(&decode, &p, end);
        }

        if (buf_p < buf_end) {
            if (cp < 0x80) {
                *buf_p++ = (cp >= 0x41 && cp <= 0x5A) ? cp + 0x20 : cp;
                continue;
            }

            if (!(lxb_unicode_idna_props_by_cp(cp)
                  & (LXB_UNICODE_IDNA_PROP_INVALID
                     | LXB_UNICODE_IDNA_PROP_DEVIATION)))
            {
                *buf_p++ = cp;
                continue;
            }
        }

        type = lxb_unicode_idna_type(cp);

    again:

        switch (type) {
            case LXB_UNICODE_IDNA_IGNORED:
                break;

            case LXB_UNICODE_IDNA_MAPPED:
                if (cp == 0x1E9E
                    && (flags & LXB_UNICODE_IDNA_FLAG_TRANSITIONAL_PROCESSING))
                {
                    cp = 0x00DF;
                }

                udata = lxb_unicode_idna_entry_by_cp(cp);
                maps = lxb_unicode_idna_map(udata, &length);

                if (buf_p + length > buf_end) {
                    buf = lxb_unicode_idna_realloc(buf, buffer, &buf_p,
                                                   &buf_end, length);
                    if (buf == NULL) {
                        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                    }
                }

                for (i = 0; i < length; i++) {
                    *buf_p++ = maps[i];
                }

                break;

            case LXB_UNICODE_IDNA_DEVIATION:
                if ((flags & LXB_UNICODE_IDNA_FLAG_TRANSITIONAL_PROCESSING)) {
                    type = LXB_UNICODE_IDNA_MAPPED;
                    goto again;
                }

                /* Fall through. */

            case LXB_UNICODE_IDNA_DISALLOWED:
                /* Fall through. */

            case LXB_UNICODE_IDNA_VALID:
            default:
                if (buf_p >= buf_end) {
                    buf = lxb_unicode_idna_realloc(buf, buffer, &buf_p,
                                                   &buf_end, 1);
                    if (buf == NULL) {
                        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                    }
                }

                *buf_p++ = cp;
                break;
        }
    }

    context.cb = cb;
    context.context = ctx;
    context.flags = flags;
    context.bidi.rtl = false;
    context.bidi.failed = false;

    need = lxb_unicode_quick_check_cp(&idna->normalizer, buf, buf_p - buf,
                                      true);
    if (need) {
        context.buf = context.buffer;
        context.p = context.buffer;
        context.end = context.buffer + (sizeof(context.buffer)
                                        / sizeof(lxb_codepoint_t));

        lxb_unicode_flush_count_set(&idna->normalizer, UINT32_MAX);

        status = lxb_unicode_normalize_cp(&idna->normalizer, buf, buf_p - buf,
                                          lxb_unicode_idna_norm_c_cb,
                                          &context, true);
        if (status == LXB_STATUS_OK) {
            status = lxb_unicode_idna_labels(context.buf,
                                             context.p - context.buf, &context);
        }

        if (context.buf != context.buffer) {
            (void) lexbor_free(context.buf);
        }
    }
    else {
        status = lxb_unicode_idna_labels(buf, buf_p - buf, &context);
    }

    if (buf != buffer) {
        (void) lexbor_free(buf);
    }

    return status;
}

static lxb_status_t
lxb_unicode_idna_norm_c_cb(const lxb_codepoint_t *cps, size_t len, void *ctx)
{
    lxb_unicode_idna_ctx_t *context = ctx;

    if (len > lxb_size(context->end - context->p)) {
        context->buf = lxb_unicode_idna_realloc(context->buf, context->buffer,
                                                &context->p, &context->end,
                                                len);
        if (context->buf == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }
    }

    memcpy(context->p, cps, len * sizeof(lxb_codepoint_t));

    context->p += len;

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_unicode_idna_labels(const lxb_codepoint_t *cps, size_t len,
                        lxb_unicode_idna_ctx_t *context)
{
    lxb_status_t status;
    const lxb_codepoint_t *p, *end;

    p = cps;
    end = cps + len;

    while (p < end) {
        /* U+002E ( . ) FULL STOP. */

        if (*p == 0x002E) {
            status = lxb_unicode_idna_norm_c_send(cps, p, context);
            if (status != LXB_STATUS_OK) {
                return status;
            }

            cps = p + 1;
        }

        p += 1;
    }

    /*
     * We need to call a zero-length callback if the last codepoint was a
     * U+002E ( . ) FULL STOP.
     *
     * For example, "muuuu." will call for two callbacks.
     * First: "muuuu".
     * Second: "" -- empty string with length = 0.
     */

    if (p > cps || (len >= 1 && p[-1] == '.')) {
        return lxb_unicode_idna_norm_c_send(cps, p, context);
    }

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_unicode_idna_norm_c_send(const lxb_codepoint_t *cps,
                             const lxb_codepoint_t *p,
                             lxb_unicode_idna_ctx_t *context)
{
    bool cr;
    unsigned props;
    lxb_status_t status;

    /* xn-- or Xn-- or xN-- or XN-- */

    if (p - cps >= 4
        && (cps[0] == 0x0078 || cps[0] == 0x0058)
        && (cps[1] == 0x006E || cps[1] == 0x004E)
        && cps[2] == 0x002D && cps[3] == 0x002D)
    {
        cps += 4;
        status = lxb_punycode_decode_cp(cps, p - cps,
                                        lxb_unicode_idna_punycode_cb,
                                        context);
        if (status == LXB_STATUS_OK) {
            return LXB_STATUS_OK;
        }

        cps -= 4;
    }
    else {
        status = LXB_STATUS_OK;
    }

    cr = lxb_unicode_idna_validity(cps, p - cps, context->flags,
                                   &context->bidi, &props);
    if (!cr) {
        return LXB_STATUS_ERROR_UNEXPECTED_RESULT;
    }

    return context->cb(cps, p - cps, context->context, status);
}

static lxb_status_t
lxb_unicode_idna_punycode_cb(const lxb_codepoint_t *cps, size_t len, void *ctx)
{
    lxb_status_t status;
    lxb_unicode_idna_ctx_t *context = ctx;

    status = lxb_unicode_idna_validity_decoded(cps, len, context->flags,
                                               &context->bidi);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    return context->cb(cps, len, context->context, LXB_STATUS_OK);
}

lxb_status_t
lxb_unicode_idna_ace_label(const lxb_char_t *data, size_t length,
                           lxb_unicode_idna_flag_t flags,
                           lxb_unicode_idna_bidi_t *bidi)
{
    lxb_unicode_idna_ace_ctx_t context;

    context.flags = flags;
    context.bidi = bidi;

    return lxb_punycode_decode_cb_cp(data, length,
                                     lxb_unicode_idna_ace_label_cb, &context);
}

static lxb_status_t
lxb_unicode_idna_ace_label_cb(const lxb_codepoint_t *cps, size_t len, void *ctx)
{
    lxb_unicode_idna_ace_ctx_t *context = ctx;

    return lxb_unicode_idna_validity_decoded(cps, len, context->flags,
                                             context->bidi);
}

static lxb_status_t
lxb_unicode_idna_validity_decoded(const lxb_codepoint_t *cps, size_t len,
                                  lxb_unicode_idna_flag_t flags,
                                  lxb_unicode_idna_bidi_t *bidi)
{
    unsigned props;
    const lxb_codepoint_t *p, *end;

    /* The decoded label must contain at least one non-ASCII code point. */

    p = cps;
    end = cps + len;

    while (p < end && *p < 0x80) {
        p += 1;
    }

    if (p == end) {
        return LXB_STATUS_ERROR_UNEXPECTED_RESULT;
    }

    flags &= ~LXB_UNICODE_IDNA_FLAG_TRANSITIONAL_PROCESSING;

    if (!lxb_unicode_idna_validity(cps, len, flags, bidi, &props)) {
        return LXB_STATUS_ERROR_UNEXPECTED_RESULT;
    }

    if (props & LXB_UNICODE_IDNA_PROP_NFC) {
        return lxb_unicode_idna_nfc(cps, len);
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_unicode_idna_to_ascii(lxb_unicode_idna_t *idna, const lxb_char_t *data,
                          size_t length, lexbor_serialize_cb_f cb, void *ctx,
                          lxb_unicode_idna_flag_t flags)
{
    return lxb_unicode_idna_to_ascii_body(idna, data, length, cb, ctx,
                                          flags, false);
}

lxb_status_t
lxb_unicode_idna_to_ascii_cp(lxb_unicode_idna_t *idna, const lxb_codepoint_t *cps,
                             size_t length, lexbor_serialize_cb_f cb, void *ctx,
                             lxb_unicode_idna_flag_t flags)
{
    return lxb_unicode_idna_to_ascii_body(idna, cps, length, cb, ctx,
                                          flags, true);
}

static lxb_status_t
lxb_unicode_idna_to_ascii_body(lxb_unicode_idna_t *idna, const void *data,
                               size_t length, lexbor_serialize_cb_f cb, void *ctx,
                               lxb_unicode_idna_flag_t flags, bool is_cp)
{
    size_t len;
    lxb_status_t status;
    lxb_unicode_idna_ascii_ctx_t context;

    context.p = context.buffer;
    context.buf = context.buffer;
    context.end = context.buf + sizeof(context.buffer);
    context.flags = flags;

    if (!is_cp) {
        status = lxb_unicode_idna_processing(idna, data, length,
                                             lxb_unicode_idna_to_ascii_cb,
                                             &context, flags);
    }
    else {
        status = lxb_unicode_idna_processing_cp(idna, data, length,
                                                lxb_unicode_idna_to_ascii_cb,
                                                &context, flags);
    }

    if (status != LXB_STATUS_OK) {
        goto done;
    }

    /* Remove last U+002E ( . ) FULL STOP. */

    if (context.p > context.buf) {
        context.p -= 1;
    }

    len = context.p - context.buf;

    if ((flags & LXB_UNICODE_IDNA_FLAG_VERIFY_DNS_LENGTH)
        && (len == 0 || len > LXB_UNICODE_IDNA_DOMAIN_MAX))
    {
        status = LXB_STATUS_ERROR_UNEXPECTED_RESULT;
        goto done;
    }

    status = cb(context.buf, len, ctx);

done:

    if (context.buf != context.buffer) {
        (void) lexbor_free(context.buf);
    }

    return status;
}

static lxb_status_t
lxb_unicode_idna_to_ascii_cb(const lxb_codepoint_t *part, size_t len,
                             void *ctx, lxb_status_t status)
{
    if (status != LXB_STATUS_OK) {
        return status;
    }

    return lxb_punycode_encode_cp(part, len, lxb_unicode_idna_ascii_puny_cb,
                                  ctx);
}

static lxb_status_t
lxb_unicode_idna_ascii_puny_cb(const lxb_char_t *data, size_t length, void *ctx,
                               bool unchanged)
{
    size_t nlen;
    lxb_char_t *tmp;
    lxb_unicode_idna_ascii_ctx_t *asc = ctx;

    static const lexbor_str_t prefix = lexbor_str("xn--");

    if (asc->flags & LXB_UNICODE_IDNA_FLAG_VERIFY_DNS_LENGTH) {
        nlen = length + (unchanged ? 0 : prefix.length);

        if (nlen == 0 || nlen > LXB_UNICODE_IDNA_LABEL_MAX) {
            return LXB_STATUS_ERROR_UNEXPECTED_RESULT;
        }
    }

    if (asc->p + length + 6 > asc->end) {
        nlen = ((asc->end - asc->buf) * 4) + length + 6;

        if (asc->buf == asc->buffer) {
            tmp = lexbor_malloc(nlen);
            if (tmp == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }

            memcpy(tmp, asc->buf, asc->p - asc->buf);
        }
        else {
            tmp = lexbor_realloc(asc->buf, nlen);
            if (tmp == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }
        }

        asc->p = tmp + (asc->p - asc->buf);
        asc->buf = tmp;
        asc->end = tmp + nlen;
    }

    if (!unchanged) {
        memcpy(asc->p, prefix.data, prefix.length);
        asc->p += 4;
    }

    memcpy(asc->p, data, length);

    asc->p += length;
    *asc->p++ = '.';
    *asc->p = 0x00;

    return LXB_STATUS_OK;
}

bool
lxb_unicode_idna_validity_criteria(const lxb_char_t *data, size_t length,
                                   lxb_unicode_idna_flag_t flags)
{
    bool valid;
    lxb_codepoint_t *cps, *p;
    const lxb_char_t *end;
    lxb_encoding_decode_t decode;
    lxb_codepoint_t buffer[256];

    cps = buffer;

    if (length > sizeof(buffer) / sizeof(lxb_codepoint_t)) {
        cps = lexbor_calloc(length, sizeof(lxb_codepoint_t));
        if (cps == NULL) {
            return false;
        }
    }

    p = cps;
    end = data + length;

    decode.encoding_data = NULL;

    while (data < end) {
        *p++ = lxb_unicode_idna_decode(&decode, &data, end);
    }

    valid = lxb_unicode_idna_validity_criteria_cp(cps, p - cps, flags);

    if (cps != buffer) {
        (void) lexbor_free(cps);
    }

    return valid;
}

bool
lxb_unicode_idna_validity_criteria_cp(const lxb_codepoint_t *data, size_t length,
                                      lxb_unicode_idna_flag_t flags)
{
    unsigned props;
    lxb_unicode_idna_bidi_t bidi = {false, false};

    if (!lxb_unicode_idna_validity(data, length, flags, &bidi, &props)) {
        return false;
    }

    return !(props & LXB_UNICODE_IDNA_PROP_NFC)
           || lxb_unicode_idna_nfc(data, length) == LXB_STATUS_OK;
}

static bool
lxb_unicode_idna_validity(const lxb_codepoint_t *cps, size_t length,
                          lxb_unicode_idna_flag_t flags,
                          lxb_unicode_idna_bidi_t *bidi, unsigned *props)
{
    unsigned prop, first, last, pairs, seen;
    const lxb_codepoint_t *p, *end;

    *props = 0;

    if (length == 0) {
        return true;
    }

    if (!lxb_unicode_idna_hyphens(cps, length, flags)) {
        return false;
    }

    p = cps + 1;
    end = cps + length;

    first = lxb_unicode_idna_props_by_cp(*cps);
    last = first;
    seen = first;
    pairs = 0;

    while (p < end) {
        prop = lxb_unicode_idna_props_by_cp(*p++);

        seen |= prop;
        pairs |= prop & last;
        last = prop;
    }

    if ((seen & LXB_UNICODE_IDNA_PROP_INVALID)
        || (first & LXB_UNICODE_IDNA_PROP_MARK))
    {
        return false;
    }

    if ((seen & LXB_UNICODE_IDNA_PROP_STD3)
        && (flags & LXB_UNICODE_IDNA_FLAG_USE_STD3ASCII_RULES))
    {
        return false;
    }

    if (seen & LXB_UNICODE_IDNA_PROP_DEVIATION) {
        if (flags & LXB_UNICODE_IDNA_FLAG_TRANSITIONAL_PROCESSING) {
            return false;
        }

        if ((flags & LXB_UNICODE_IDNA_FLAG_CHECK_JOINERS)
            && !lxb_unicode_idna_joiners(cps, length))
        {
            return false;
        }
    }

    if (pairs & LXB_UNICODE_IDNA_PROP_CCC) {
        seen |= LXB_UNICODE_IDNA_PROP_NFC;
    }

    *props = seen;

    if (flags & LXB_UNICODE_IDNA_FLAG_CHECK_BIDI) {
        while ((last & LXB_UNICODE_IDNA_PROP_BIDI_NSM) && --p > cps) {
            last = lxb_unicode_idna_props_by_cp(p[-1]);
        }

        if (seen & (LXB_UNICODE_IDNA_PROP_BIDI_R
                    | LXB_UNICODE_IDNA_PROP_BIDI_AN))
        {
            bidi->rtl = true;
        }

        if (!lxb_unicode_idna_bidi_rule(first, last, seen)) {
            bidi->failed = true;
        }

        return !(bidi->rtl && bidi->failed);
    }

    return true;
}

static bool
lxb_unicode_idna_hyphens(const lxb_codepoint_t *cps, size_t length,
                         lxb_unicode_idna_flag_t flags)
{
    bool third_fourth;

    /* U+002D HYPHEN-MINUS */

    third_fourth = length >= 4 && cps[2] == 0x002D && cps[3] == 0x002D;

    if (flags & LXB_UNICODE_IDNA_FLAG_CHECK_HYPHENS) {
        return !third_fourth && cps[0] != 0x002D && cps[length - 1] != 0x002D;
    }

    return !(third_fourth && (cps[0] == 0x0078 || cps[0] == 0x0058)
             && (cps[1] == 0x006E || cps[1] == 0x004E));
}

static bool
lxb_unicode_idna_joiners(const lxb_codepoint_t *cps, size_t length)
{
    bool joining, zwnj;
    unsigned prop, prev;
    lxb_codepoint_t cp;
    const lxb_codepoint_t *end;

    prev = 0;
    joining = false;
    zwnj = false;

    end = cps + length;

    while (cps < end) {
        cp = *cps++;
        prop = lxb_unicode_idna_props_by_cp(cp);

        if (zwnj && !(prop & LXB_UNICODE_IDNA_PROP_JOINING_T)) {
            if (!(prop & LXB_UNICODE_IDNA_PROP_JOINING_RD)) {
                return false;
            }

            zwnj = false;
        }

        /* U+200C ZERO WIDTH NON-JOINER, U+200D ZERO WIDTH JOINER */

        if ((cp == 0x200C || cp == 0x200D)
            && !(prev & LXB_UNICODE_IDNA_PROP_VIRAMA))
        {
            if (cp == 0x200D || !joining) {
                return false;
            }

            zwnj = true;
        }

        if (!(prop & LXB_UNICODE_IDNA_PROP_JOINING_T)) {
            joining = (prop & LXB_UNICODE_IDNA_PROP_JOINING_LD) != 0;
        }

        prev = prop;
    }

    return !zwnj;
}

static bool
lxb_unicode_idna_bidi_rule(unsigned first, unsigned last, unsigned seen)
{
    static const unsigned numbers = LXB_UNICODE_IDNA_PROP_BIDI_AN
                                    | LXB_UNICODE_IDNA_PROP_BIDI_EN;

    if (seen & LXB_UNICODE_IDNA_PROP_BIDI_OTHER) {
        return false;
    }

    if (first & LXB_UNICODE_IDNA_PROP_BIDI_R) {
        return !(seen & LXB_UNICODE_IDNA_PROP_BIDI_L)
               && (last & (LXB_UNICODE_IDNA_PROP_BIDI_R | numbers))
               && (seen & numbers) != numbers;
    }

    return (first & LXB_UNICODE_IDNA_PROP_BIDI_L)
           && !(seen & (LXB_UNICODE_IDNA_PROP_BIDI_R
                        | LXB_UNICODE_IDNA_PROP_BIDI_AN))
           && (last & (LXB_UNICODE_IDNA_PROP_BIDI_L
                       | LXB_UNICODE_IDNA_PROP_BIDI_EN));
}

static lxb_status_t
lxb_unicode_idna_nfc(const lxb_codepoint_t *cps, size_t length)
{
    lxb_status_t status;
    lxb_unicode_normalizer_t uc;
    lxb_unicode_idna_nfc_ctx_t nfc;

    status = lxb_unicode_normalizer_init(&uc, LXB_UNICODE_NFC);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    if (lxb_unicode_quick_check_cp(&uc, cps, length, true)) {
        nfc.p = cps;
        nfc.end = cps + length;

        status = lxb_unicode_normalize_cp(&uc, cps, length,
                                          lxb_unicode_idna_nfc_cb, &nfc, true);

        if (status == LXB_STATUS_OK && nfc.p != nfc.end) {
            status = LXB_STATUS_ERROR_UNEXPECTED_RESULT;
        }
    }

    (void) lxb_unicode_normalizer_destroy(&uc, false);

    return status;
}

static lxb_status_t
lxb_unicode_idna_nfc_cb(const lxb_codepoint_t *cps, size_t len, void *ctx)
{
    lxb_unicode_idna_nfc_ctx_t *nfc = ctx;

    if (len > lxb_size(nfc->end - nfc->p)
        || memcmp(nfc->p, cps, len * sizeof(lxb_codepoint_t)) != 0)
    {
        return LXB_STATUS_ERROR_UNEXPECTED_RESULT;
    }

    nfc->p += len;

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_unicode_idna_to_unicode(lxb_unicode_idna_t *idna, const lxb_char_t *data,
                            size_t length, lexbor_serialize_cb_f cb,
                            void *ctx, lxb_unicode_idna_flag_t flags)
{
    return lxb_unicode_idna_to_unicode_body(idna, data, length, cb, ctx,
                                            flags, false);
}

lxb_status_t
lxb_unicode_idna_to_unicode_cp(lxb_unicode_idna_t *idna,
                               const lxb_codepoint_t *cps,
                               size_t length, lexbor_serialize_cb_f cb,
                               void *ctx, lxb_unicode_idna_flag_t flags)
{
    return lxb_unicode_idna_to_unicode_body(idna, cps, length, cb, ctx,
                                            flags, true);
}

static lxb_status_t
lxb_unicode_idna_to_unicode_body(lxb_unicode_idna_t *idna, const void *data,
                                 size_t length, lexbor_serialize_cb_f cb,
                                 void *ctx, lxb_unicode_idna_flag_t flags,
                                 bool is_cp)
{
    size_t len;
    lxb_status_t status;
    lxb_unicode_idna_ascii_ctx_t context;

    context.p = context.buffer;
    context.buf = context.buffer;
    context.end = context.buf + sizeof(context.buffer);
    context.flags = flags;

    if (!is_cp) {
        status = lxb_unicode_idna_processing(idna, data, length,
                                             lxb_unicode_idna_to_unicode_cb,
                                             &context, flags);
    }
    else {
        status = lxb_unicode_idna_processing_cp(idna, data, length,
                                                lxb_unicode_idna_to_unicode_cb,
                                                &context, flags);
    }

    if (status != LXB_STATUS_OK) {
        goto done;
    }

    /* Remove last U+002E ( . ) FULL STOP. */

    if (context.p > context.buf) {
        context.p -= 1;
    }

    len = context.p - context.buf;

    status = cb(context.buf, len, ctx);

done:

    if (context.buf != context.buffer) {
        (void) lexbor_free(context.buf);
    }

    return status;
}


static lxb_status_t
lxb_unicode_idna_to_unicode_cb(const lxb_codepoint_t *part, size_t len,
                               void *ctx, lxb_status_t status)
{
    int8_t res;
    size_t length, nlen;
    lxb_char_t *tmp;
    const lxb_codepoint_t *p, *end;
    lxb_unicode_idna_ascii_ctx_t *asc = ctx;

    if (status != LXB_STATUS_OK) {
        return status;
    }

    p = part;
    end = part + len;

    length = 0;

    while (p < end) {
        res = lxb_encoding_encode_utf_8_length(*p++);
        if (res == 0) {
            return LXB_STATUS_ERROR_UNEXPECTED_DATA;
        }

        length += res;
    }

    if (asc->p + length + 2 > asc->end) {
        nlen = ((asc->end - asc->buf) * 4) + length + 2;

        if (asc->buf == asc->buffer) {
            tmp = lexbor_malloc(nlen);
            if (tmp == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }

            memcpy(tmp, asc->buf, asc->p - asc->buf);
        }
        else {
            tmp = lexbor_realloc(asc->buf, nlen);
            if (tmp == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }
        }

        asc->p = tmp + (asc->p - asc->buf);
        asc->buf = tmp;
        asc->end = tmp + nlen;
    }

    p = part;

    while (p < end) {
        (void) lxb_encoding_encode_utf_8_single(NULL, &asc->p, asc->end, *p++);
    }

    *asc->p++ = '.';
    *asc->p = 0x00;

    return LXB_STATUS_OK;
}
