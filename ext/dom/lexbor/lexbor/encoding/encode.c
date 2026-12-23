/*
 * Copyright (C) 2019-2024 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include "lexbor/encoding/encode.h"
#include "lexbor/encoding/single.h"
#include "lexbor/encoding/multi.h"
#include "lexbor/encoding/range.h"


#define LXB_ENCODING_ENCODE_RETURN(ctx, status)                                \
    do {                                                                       \
        (ctx)->buffer_used = used;                                             \
        *cps = p;                                                              \
                                                                               \
        return (status);                                                       \
    }                                                                          \
    while (0)

#define LXB_ENCODING_ENCODE_APPEND(ctx, cp)                                    \
    do {                                                                       \
        if (used == length) {                                                  \
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);          \
        }                                                                      \
                                                                               \
        out[used++] = (lxb_char_t) (cp);                                       \
    }                                                                          \
    while (0)

#define LXB_ENCODING_ENCODE_ERROR(ctx)                                         \
    do {                                                                       \
        if ((ctx)->replace_to == NULL) {                                       \
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_ERROR);                 \
        }                                                                      \
                                                                               \
        if ((used + (ctx)->replace_len) > length) {                            \
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);          \
        }                                                                      \
                                                                               \
        memcpy(&out[used], (ctx)->replace_to, (ctx)->replace_len);             \
        used += (ctx)->replace_len;                                            \
    }                                                                          \
    while (0)

#define LXB_ENCODING_ENCODE_SINGLE_BYTE(table, table_size)                     \
    do {                                                                       \
        size_t used, length;                                                   \
        lxb_char_t *out;                                                       \
        lxb_codepoint_t cp;                                                    \
        const lxb_codepoint_t *p;                                              \
        const lexbor_shs_hash_t *hash;                                         \
                                                                               \
        p = *cps;                                                              \
        out = ctx->buffer_out;                                                 \
        used = ctx->buffer_used;                                               \
        length = ctx->buffer_length;                                           \
                                                                               \
        for (; p < end; p++) {                                                 \
            cp = *p;                                                           \
                                                                               \
            if (cp < 0x80) {                                                   \
                LXB_ENCODING_ENCODE_APPEND(ctx, cp);                           \
                continue;                                                      \
            }                                                                  \
                                                                               \
            hash = lexbor_shs_hash_get_static(table, table_size, cp);          \
            if (hash == NULL) {                                                \
                LXB_ENCODING_ENCODE_ERROR(ctx);                                \
                continue;                                                      \
            }                                                                  \
                                                                               \
            LXB_ENCODING_ENCODE_APPEND(ctx, (uintptr_t) hash->value);          \
        }                                                                      \
                                                                               \
        LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);                        \
    }                                                                          \
    while (0)

#define LXB_ENCODING_ENCODE_BYTE_SINGLE(table, table_size)                     \
    const lexbor_shs_hash_t *hash;                                             \
                                                                               \
    if (cp < 0x80) {                                                           \
        if (*data >= end) {                                                    \
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;                           \
        }                                                                      \
                                                                               \
        *(*data)++ = (lxb_char_t) cp;                                          \
        return 1;                                                              \
    }                                                                          \
                                                                               \
    hash = lexbor_shs_hash_get_static(table, table_size, cp);                  \
    if (hash == NULL) {                                                        \
        return LXB_ENCODING_ENCODE_ERROR;                                      \
    }                                                                          \
                                                                               \
    if (*data >= end) {                                                        \
        return LXB_ENCODING_ENCODE_SMALL_BUFFER;                               \
    }                                                                          \
                                                                               \
    *(*data)++ = (lxb_char_t) (uintptr_t) hash->value;                         \
    return 1


lxb_inline uint16_t
lxb_encoding_multi_big5_index(lxb_codepoint_t cp)
{
    if (cp > 0x2F8A7) {
        return UINT16_MAX;
    }

    if (cp < 65518) {
        if (cp >= 167 && cp < 1106) {
            return lxb_encoding_multi_big5_167_1106_map[cp - 167];
        }
        else if (cp >= 8211) {
            if (cp < 40882) {
                return lxb_encoding_multi_big5_8211_40882_map[cp - 8211];
            }
            else if (cp >= 64012) {
                return lxb_encoding_multi_big5_64012_65518_map[cp - 64012];
            }
        }
    }
    else if (cp >= 131210) {
        if (cp < 172369) {
            return lxb_encoding_multi_big5_131210_172369_map[cp - 131210];
        }
        else if (cp >= 194708) {
            if (cp < 194727) {
                return lxb_encoding_multi_big5_194708_194727_map[cp - 194708];
            }
        }
    }

    return UINT16_MAX;
}

lxb_inline uint16_t
lxb_encoding_multi_euc_kr_index(lxb_codepoint_t cp)
{
    if (cp > 0xFFE7) {
        return UINT16_MAX;
    }

    if (cp < 13278) {
        if (cp >= 161 && cp < 1106) {
            return lxb_encoding_multi_euc_kr_161_1106_map[cp - 161];
        }
        else if (cp >= 8213) {
            return lxb_encoding_multi_euc_kr_8213_13278_map[cp - 8213];
        }
    }
    else if (cp >= 19968) {
        if (cp < 55204) {
            return lxb_encoding_multi_euc_kr_19968_55204_map[cp - 19968];
        }
        else if (cp >= 63744) {
            if (cp < 65511) {
                return lxb_encoding_multi_euc_kr_63744_65511_map[cp - 63744];
            }
        }
    }

    return UINT16_MAX;
}

lxb_inline uint16_t
lxb_encoding_multi_gb18030_index(lxb_codepoint_t cp)
{
    if (cp > 0xFFE6) {
        return UINT16_MAX;
    }

    if (cp < 40892) {
        if (cp >= 164 && cp < 1106) {
            return lxb_encoding_multi_gb18030_164_1106_map[cp - 164];
        }
        else if (cp >= 7743) {
            return lxb_encoding_multi_gb18030_7743_40892_map[cp - 7743];
        }
    }
    else if (cp >= 57344) {
        if (cp < 65510) {
            return lxb_encoding_multi_gb18030_57344_65510_map[cp - 57344];
        }
    }

    return UINT16_MAX;
}

lxb_inline uint16_t
lxb_encoding_multi_jis0208_index(lxb_codepoint_t cp)
{
    if (cp > 0xFFE6) {
        return UINT16_MAX;
    }

    if (cp < 13262) {
        if (cp >= 167 && cp < 1106) {
            return lxb_encoding_multi_jis0208_167_1106_map[cp - 167];
        }
        else if (cp >= 8208) {
            return lxb_encoding_multi_jis0208_8208_13262_map[cp - 8208];
        }
    }
    else if (cp >= 19968) {
        if (cp < 40865) {
            return lxb_encoding_multi_jis0208_19968_40865_map[cp - 19968];
        }
        else if (cp >= 63785) {
            if (cp < 65510) {
                return lxb_encoding_multi_jis0208_63785_65510_map[cp - 63785];
            }
        }
    }

    return UINT16_MAX;
}

lxb_status_t
lxb_encoding_encode_default(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                            const lxb_codepoint_t *end)
{
    return lxb_encoding_encode_utf_8(ctx, cps, end);
}

lxb_status_t
lxb_encoding_encode_auto(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                         const lxb_codepoint_t *end)
{
    *cps = end;
    return LXB_STATUS_ERROR;
}

lxb_status_t
lxb_encoding_encode_undefined(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                              const lxb_codepoint_t *end)
{
    *cps = end;
    return LXB_STATUS_ERROR;
}

lxb_status_t
lxb_encoding_encode_big5(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                         const lxb_codepoint_t *end)
{
    size_t used, length;
    uint16_t index;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        cp = *p;

        if (cp < 0x80) {
            LXB_ENCODING_ENCODE_APPEND(ctx, cp);
            continue;
        }

        index = lxb_encoding_multi_big5_index(cp);
        if (index == UINT16_MAX) {
            LXB_ENCODING_ENCODE_ERROR(ctx);
            continue;
        }

        if ((used + 2) > length) {
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
        }

        out[used++] = index / 157 + 0x81;

        if ((index % 157) < 0x3F) {
            out[used++] = (index % 157) + 0x40;
        }
        else {
            out[used++] = (index % 157) + 0x62;
        }
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

lxb_status_t
lxb_encoding_encode_euc_jp(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                           const lxb_codepoint_t *end)
{
    size_t used, length;
    uint16_t index;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        cp = *p;

        if (cp < 0x80) {
            LXB_ENCODING_ENCODE_APPEND(ctx, cp);
            continue;
        }

        if (cp == 0x00A5) {
            LXB_ENCODING_ENCODE_APPEND(ctx, 0x5C);
            continue;
        }

        if (cp == 0x203E) {
            LXB_ENCODING_ENCODE_APPEND(ctx, 0x7E);
            continue;
        }

        if ((unsigned) (cp - 0xFF61) <= (0xFF9F - 0xFF61)) {
            if ((used + 2) > length) {
                LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
            }

            out[used++] = 0x8E;
            out[used++] = cp - 0xFF61 + 0xA1;

            continue;
        }

        if (cp == 0x2212) {
            cp = 0xFF0D;
        }

        index = lxb_encoding_multi_jis0208_index(cp);
        if (index == UINT16_MAX) {
            LXB_ENCODING_ENCODE_ERROR(ctx);
            continue;
        }

        if ((used + 2) > length) {
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
        }

        out[used++] = index / 94 + 0xA1;
        out[used++] = index % 94 + 0xA1;
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

lxb_status_t
lxb_encoding_encode_euc_kr(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                           const lxb_codepoint_t *end)
{
    size_t used, length;
    uint16_t index;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        cp = *p;

        if (cp < 0x80) {
            LXB_ENCODING_ENCODE_APPEND(ctx, cp);
            continue;
        }

        index = lxb_encoding_multi_euc_kr_index(cp);
        if (index == UINT16_MAX) {
            LXB_ENCODING_ENCODE_ERROR(ctx);
            continue;
        }

        if ((used + 2) > length) {
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
        }

        out[used++] = index / 190 + 0x81;
        out[used++] = index % 190 + 0x41;
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

lxb_status_t
lxb_encoding_encode_gbk(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                        const lxb_codepoint_t *end)
{
    size_t used, length;
    uint16_t index;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        cp = *p;

        if (cp < 0x80) {
            LXB_ENCODING_ENCODE_APPEND(ctx, cp);
            continue;
        }

        if (cp == 0xE5E5) {
            LXB_ENCODING_ENCODE_ERROR(ctx);
            continue;
        }

        if (cp == 0x20AC) {
            LXB_ENCODING_ENCODE_APPEND(ctx, 0x80);
            continue;
        }

        index = lxb_encoding_multi_gb18030_index(cp);
        if (index == UINT16_MAX) {
            LXB_ENCODING_ENCODE_ERROR(ctx);
            continue;
        }

        if ((used + 2) > length) {
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
        }

        out[used++] = index / 190 + 0x81;

        if ((index % 190) < 0x3F) {
            out[used++] = (index % 190) + 0x40;
        }
        else {
            out[used++] = (index % 190) + 0x41;
        }
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

lxb_status_t
lxb_encoding_encode_ibm866(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                           const lxb_codepoint_t *end)
{

    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_ibm866,
                                    LXB_ENCODING_SINGLE_HASH_IBM866_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_2022_jp(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                const lxb_codepoint_t *end)
{
    size_t used, length;
    int8_t size;
    uint16_t index;
    unsigned state;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        size = 0;
        state = ctx->state;
        cp = *p;

    begin:

        switch (ctx->state) {
            case LXB_ENCODING_ENCODE_2022_JP_ASCII:
                if (cp == 0x000E || cp == 0x000F || cp == 0x001B) {
                    goto failed;
                }

                if (cp < 0x80) {
                    LXB_ENCODING_ENCODE_APPEND(ctx, cp);
                    continue;
                }

                if (cp == 0x00A5 || cp == 0x203E) {
                    /*
                     * Do not switch to the ROMAN stage with prepend code point
                     * to stream, add it immediately.
                     */
                    if ((used + 4) > length) {
                        goto small_buffer;
                    }

                    ctx->state = LXB_ENCODING_ENCODE_2022_JP_ROMAN;

                    if (cp == 0x00A5) {
                        memcpy(&out[used], "\x1B\x28\x4A\x5C", 4);
                        used += 4;

                        continue;
                    }

                    memcpy(&out[used], "\x1B\x28\x4A\x7E", 4);
                    used += 4;

                    continue;
                }

                break;

            case LXB_ENCODING_ENCODE_2022_JP_ROMAN:
                if (cp == 0x000E || cp == 0x000F || cp == 0x001B) {
                    goto failed;
                }

                if (cp < 0x80) {
                    switch (cp) {
                        case 0x005C:
                        case 0x007E:
                            break;

                        default:
                            LXB_ENCODING_ENCODE_APPEND(ctx, cp);
                            continue;
                    }

                    /*
                     * Do not switch to the ANSI stage with prepend code point
                     * to stream, add it immediately.
                     */
                    if ((used + 4) > length) {
                        goto small_buffer;
                    }

                    ctx->state = LXB_ENCODING_ENCODE_2022_JP_ASCII;

                    memcpy(&out[used], "\x1B\x28\x42", 3);
                    used += 3;

                    out[used++] = (lxb_char_t) cp;
                    continue;
                }
                else if (cp == 0x00A5) {
                    LXB_ENCODING_ENCODE_APPEND(ctx, 0x5C);
                    continue;
                }
                else if (cp == 0x203E) {
                    LXB_ENCODING_ENCODE_APPEND(ctx, 0x7E);
                    continue;
                }

                break;

            case LXB_ENCODING_ENCODE_2022_JP_JIS0208:
                if (cp < 0x80) {
                    if (cp == 0x000E || cp == 0x000F || cp == 0x001B) {
                        goto failed;
                    }

                    if ((used + 4) > length) {
                        goto small_buffer;
                    }

                    ctx->state = LXB_ENCODING_ENCODE_2022_JP_ASCII;

                    memcpy(&out[used], "\x1B\x28\x42", 3);
                    used += 3;

                    out[used++] = (lxb_char_t) cp;
                    continue;
                }

                if (cp == 0x00A5 || cp == 0x203E) {
                    if ((used + 4) > length) {
                        goto small_buffer;
                    }

                    ctx->state = LXB_ENCODING_ENCODE_2022_JP_ROMAN;

                    if (cp == 0x00A5) {
                        memcpy(&out[used], "\x1B\x28\x4A\x5C", 4);
                        used += 4;

                        continue;
                    }

                    memcpy(&out[used], "\x1B\x28\x4A\x7E", 4);
                    used += 4;

                    continue;
                }

                break;
        }

        if ((used + 2) > length) {
            goto small_buffer;
        }

        if (cp == 0x2212) {
            cp = 0xFF0D;
        }

        if ((unsigned) (cp - 0xFF61) <= (0xFF9F - 0xFF61)) {
            cp = lxb_encoding_multi_iso_2022_jp_katakana_map[cp - 0xFF61];
        }

        index = lxb_encoding_multi_jis0208_index(cp);
        if (index == UINT16_MAX) {
            goto failed;
        }

        if (ctx->state != LXB_ENCODING_ENCODE_2022_JP_JIS0208) {
            if ((used + 3) > length) {
                goto small_buffer;
            }

            memcpy(&out[used], "\x1B\x24\x42", 3);
            used += 3;

            ctx->state = LXB_ENCODING_ENCODE_2022_JP_JIS0208;
            size += 3;

            goto begin;
        }

        out[used++] = index / 94 + 0x21;
        out[used++] = index % 94 + 0x21;

        continue;

    small_buffer:

        ctx->state = state;
        used -= size;

        LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);

    failed:

        used -= size;

        if (ctx->state == LXB_ENCODING_ENCODE_2022_JP_JIS0208) {
            if ((used + 3) > length) {
                goto small_buffer;
            }

            memcpy(&out[used], "\x1B\x28\x42", 3);
            used += 3;

            ctx->state = LXB_ENCODING_ENCODE_2022_JP_ASCII;
        }

        LXB_ENCODING_ENCODE_ERROR(ctx);
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

lxb_status_t
lxb_encoding_encode_iso_2022_jp_eof(lxb_encoding_encode_t *ctx)
{
    if (ctx->state != LXB_ENCODING_ENCODE_2022_JP_ASCII) {
        if ((ctx->buffer_used + 3) > ctx->buffer_length) {
            return LXB_STATUS_SMALL_BUFFER;
        }

        memcpy(&ctx->buffer_out[ctx->buffer_used], "\x1B\x28\x42", 3);
        ctx->buffer_used += 3;

        ctx->state = LXB_ENCODING_ENCODE_2022_JP_ASCII;
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_encoding_encode_iso_8859_10(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_10,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_10_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_13(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_13,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_13_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_14(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_14,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_14_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_15(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_15,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_15_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_16(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_16,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_16_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_2(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                               const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_2,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_2_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_3(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                               const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_3,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_3_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_4(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                               const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_4,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_4_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_5(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                               const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_5,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_5_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_6(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                               const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_6,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_6_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_7(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                               const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_7,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_7_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_8(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                               const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_8,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_8_SIZE);
}

lxb_status_t
lxb_encoding_encode_iso_8859_8_i(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_iso_8859_8,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_8_SIZE);
}

lxb_status_t
lxb_encoding_encode_koi8_r(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                           const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_koi8_r,
                                    LXB_ENCODING_SINGLE_HASH_KOI8_R_SIZE);
}

lxb_status_t
lxb_encoding_encode_koi8_u(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                           const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_koi8_u,
                                    LXB_ENCODING_SINGLE_HASH_KOI8_U_SIZE);
}

lxb_inline uint16_t
lxb_encoding_encode_shift_jis_index(lxb_codepoint_t cp)
{
    uint16_t index;

    index = lxb_encoding_multi_jis0208_index(cp);

    if ((unsigned) (index - 8272) > (8835 - 8272)) {
        return index;
    }

    for (index = 10716; index < (sizeof(lxb_encoding_multi_jis0208_map)
                                 / sizeof(lxb_codepoint_t)); index++)
    {
        if (lxb_encoding_multi_jis0208_map[index] == cp) {
            return index;
        }
    }

    return UINT16_MAX;
}

lxb_status_t
lxb_encoding_encode_shift_jis(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                              const lxb_codepoint_t *end)
{
    size_t used, length;
    uint16_t index;
    uint32_t lead, trail;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        cp = *p;

        if (cp <= 0x80) {
            LXB_ENCODING_ENCODE_APPEND(ctx, cp);
            continue;
        }

        if ((unsigned) (cp - 0xFF61) <= (0xFF9F - 0xFF61)) {
            LXB_ENCODING_ENCODE_APPEND(ctx, cp - 0xFF61 + 0xA1);
            continue;
        }

        switch (cp) {
            case 0x00A5:
                LXB_ENCODING_ENCODE_APPEND(ctx, 0x5C);
                continue;

            case 0x203E:
                LXB_ENCODING_ENCODE_APPEND(ctx, 0x7E);
                continue;

            case 0x2212:
                cp = 0xFF0D;
                break;
        }

        index = lxb_encoding_encode_shift_jis_index(cp);
        if (index == UINT16_MAX) {
            LXB_ENCODING_ENCODE_ERROR(ctx);
            continue;
        }

        if ((used + 2) > length) {
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
        }

        lead = index / 188;
        trail = index % 188;

        out[used++] = lead + ((lead < 0x1F) ? 0x81 : 0xC1);
        out[used++] = trail + ((trail < 0x3F) ? 0x40 : 0x41);
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

lxb_inline void
lxb_encoding_encode_utf_16_write(lxb_char_t *out, bool is_be,
                                 lxb_codepoint_t cp)
{
    if (is_be) {
        out[0] = cp >> 8;
        out[1] = cp & 0x00FF;

        return;
    }

    out[0] = cp & 0x00FF;
    out[1] = cp >> 8;
}

lxb_inline lxb_status_t
lxb_encoding_encode_utf_16(lxb_encoding_encode_t *ctx, bool is_be,
                        const lxb_codepoint_t **cps, const lxb_codepoint_t *end)
{
    size_t used, length;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        cp = *p;

        if ((cp >= 0xD800 && cp <= 0xDFFF)
            || cp > LXB_ENCODING_MAX_CODEPOINT)
        {
            LXB_ENCODING_ENCODE_ERROR(ctx);
            continue;
        }

        if (cp < 0x10000) {
            if ((used + 2) > length) {
                LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
            }

            lxb_encoding_encode_utf_16_write(&out[used], is_be, cp);
            used += 2;

            continue;
        }

        if ((used + 4) > length) {
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
        }

        cp -= 0x10000;

        lxb_encoding_encode_utf_16_write(&out[used], is_be,
                                         (0xD800 | (cp >> 0x0A)));
        lxb_encoding_encode_utf_16_write(&out[used + 2], is_be,
                                         (0xDC00 | (cp & 0x03FF)));
        used += 4;
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

lxb_status_t
lxb_encoding_encode_utf_16be(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                             const lxb_codepoint_t *end)
{
    return lxb_encoding_encode_utf_16(ctx, true, cps, end);
}

lxb_status_t
lxb_encoding_encode_utf_16le(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                             const lxb_codepoint_t *end)
{
    return lxb_encoding_encode_utf_16(ctx, false, cps, end);
}

lxb_status_t
lxb_encoding_encode_utf_8(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                          const lxb_codepoint_t *end)
{
    size_t used, length;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        cp = *p;

        if (cp < 0x80) {
            if ((used + 1) > length) {
                LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
            }

            /* 0xxxxxxx */
            out[used++] = (lxb_char_t) cp;
        }
        else if (cp < 0x800) {
            if ((used + 2) > length) {
                LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
            }

            /* 110xxxxx 10xxxxxx */
            out[used++] = (lxb_char_t) (0xC0 | (cp >> 6  ));
            out[used++] = (lxb_char_t) (0x80 | (cp & 0x3F));
        }
        else if (cp < 0xD800 || (cp > 0xDFFF && cp < 0x10000)) {
            if ((used + 3) > length) {
                LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
            }

            /* 1110xxxx 10xxxxxx 10xxxxxx */
            out[used++] = (lxb_char_t) (0xE0 | ((cp >> 12)));
            out[used++] = (lxb_char_t) (0x80 | ((cp >> 6 ) & 0x3F));
            out[used++] = (lxb_char_t) (0x80 | ( cp        & 0x3F));
        }
        else if (cp >= 0x10000 && cp < 0x110000) {
            if ((used + 4) > length) {
                LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
            }

            /* 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx */
            out[used++] = (lxb_char_t) (0xF0 | ( cp >> 18));
            out[used++] = (lxb_char_t) (0x80 | ((cp >> 12) & 0x3F));
            out[used++] = (lxb_char_t) (0x80 | ((cp >> 6 ) & 0x3F));
            out[used++] = (lxb_char_t) (0x80 | ( cp        & 0x3F));
        }
        else {
            LXB_ENCODING_ENCODE_ERROR(ctx);
        }
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

lxb_inline uint32_t
lxb_encoding_encode_gb18030_range(lxb_codepoint_t cp)
{
    size_t mid, left, right;
    const lxb_encoding_range_index_t *range;

    if (cp == 0xE7C7) {
        return 7457;
    }

    left = 0;
    right = LXB_ENCODING_RANGE_INDEX_GB18030_SIZE;
    range = lxb_encoding_range_index_gb18030;

    /* Some compilers say about uninitialized mid */
    mid = 0;

    while (left < right) {
        mid = left + (right - left) / 2;

        if (range[mid].codepoint < cp) {
            left = mid + 1;

            if (left < right && range[left].codepoint > cp) {
                break;
            }
        }
        else if (range[mid].codepoint > cp) {
            right = mid - 1;

            if (right > 0 && range[right].codepoint <= cp) {
                mid = right;
                break;
            }
        }
        else {
            break;
        }
    }

    return range[mid].index + cp - range[mid].codepoint;
}

lxb_status_t
lxb_encoding_encode_gb18030(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                            const lxb_codepoint_t *end)
{
    size_t used, length;
    uint32_t index;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        cp = *p;

        if (cp < 0x80) {
            LXB_ENCODING_ENCODE_APPEND(ctx, cp);
            continue;
        }

        if (cp == 0xE5E5) {
            LXB_ENCODING_ENCODE_ERROR(ctx);
            continue;
        }

        index = lxb_encoding_multi_gb18030_index(cp);
        if (index != UINT16_MAX) {
            if ((used + 2) > length) {
                LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
            }

            out[used++] = index / 190 + 0x81;

            if ((index % 190) < 0x3F) {
                out[used++] = (index % 190) + 0x40;
            }
            else {
                out[used++] = (index % 190) + 0x41;
            }

            continue;
        }

        if ((cp >= 0xD800 && cp <= 0xDFFF)
            || cp > LXB_ENCODING_MAX_CODEPOINT)
        {
            LXB_ENCODING_ENCODE_ERROR(ctx);
            continue;
        }

        if ((used + 4) > length) {
            LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_SMALL_BUFFER);
        }

        index = lxb_encoding_encode_gb18030_range(cp);

        out[used++] = (index / (10 * 126 * 10)) + 0x81;
        out[used++] = ((index % (10 * 126 * 10)) / (10 * 126)) + 0x30;

        index = (index % (10 * 126 * 10)) % (10 * 126);

        out[used++] = (index / 10) + 0x81;
        out[used++] = (index % 10) + 0x30;
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

lxb_status_t
lxb_encoding_encode_macintosh(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                              const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_macintosh,
                                    LXB_ENCODING_SINGLE_HASH_MACINTOSH_SIZE);
}

lxb_status_t
lxb_encoding_encode_replacement(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                const lxb_codepoint_t *end)
{
    *cps = end;
    return LXB_STATUS_ERROR;
}

lxb_status_t
lxb_encoding_encode_windows_1250(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_1250,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1250_SIZE);
}

lxb_status_t
lxb_encoding_encode_windows_1251(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_1251,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1251_SIZE);
}

lxb_status_t
lxb_encoding_encode_windows_1252(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_1252,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1252_SIZE);
}

lxb_status_t
lxb_encoding_encode_windows_1253(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_1253,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1253_SIZE);
}

lxb_status_t
lxb_encoding_encode_windows_1254(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_1254,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1254_SIZE);
}

lxb_status_t
lxb_encoding_encode_windows_1255(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_1255,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1255_SIZE);
}

lxb_status_t
lxb_encoding_encode_windows_1256(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_1256,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1256_SIZE);
}

lxb_status_t
lxb_encoding_encode_windows_1257(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_1257,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1257_SIZE);
}

lxb_status_t
lxb_encoding_encode_windows_1258(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                 const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_1258,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1258_SIZE);
}

lxb_status_t
lxb_encoding_encode_windows_874(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_windows_874,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_874_SIZE);
}

lxb_status_t
lxb_encoding_encode_x_mac_cyrillic(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                   const lxb_codepoint_t *end)
{
    LXB_ENCODING_ENCODE_SINGLE_BYTE(lxb_encoding_single_hash_x_mac_cyrillic,
                                  LXB_ENCODING_SINGLE_HASH_X_MAC_CYRILLIC_SIZE);
}

lxb_status_t
lxb_encoding_encode_x_user_defined(lxb_encoding_encode_t *ctx, const lxb_codepoint_t **cps,
                                   const lxb_codepoint_t *end)
{
    size_t used, length;
    lxb_codepoint_t cp;
    lxb_char_t *out;
    const lxb_codepoint_t *p;

    p = *cps;
    out = ctx->buffer_out;
    used = ctx->buffer_used;
    length = ctx->buffer_length;

    for (; p < end; p++) {
        cp = *p;

        if (cp < 0x80) {
            LXB_ENCODING_ENCODE_APPEND(ctx, cp);
        }
        else if (cp >= 0xF780 && cp <= 0xF7FF) {
            LXB_ENCODING_ENCODE_APPEND(ctx, (cp - 0xF780 + 0x80));
        }
        else {
            LXB_ENCODING_ENCODE_ERROR(ctx);
        }
    }

    LXB_ENCODING_ENCODE_RETURN(ctx, LXB_STATUS_OK);
}

/*
 * Single
 */
int8_t
lxb_encoding_encode_default_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                   const lxb_char_t *end, lxb_codepoint_t cp)
{
    return lxb_encoding_encode_utf_8_single(ctx, data, end, cp);
}

int8_t
lxb_encoding_encode_auto_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                const lxb_char_t *end, lxb_codepoint_t cp)
{
    return LXB_ENCODING_ENCODE_ERROR;
}

int8_t
lxb_encoding_encode_undefined_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                     const lxb_char_t *end, lxb_codepoint_t cp)
{
    return LXB_ENCODING_ENCODE_ERROR;
}

int8_t
lxb_encoding_encode_big5_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                const lxb_char_t *end, lxb_codepoint_t cp)
{
    uint16_t index;

    if (cp < 0x80) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = (lxb_char_t) cp;

        return 1;
    }

    index = lxb_encoding_multi_big5_index(cp);
    if (index == UINT16_MAX) {
        return LXB_ENCODING_ENCODE_ERROR;
    }

    if ((*data + 2) > end) {
        return LXB_ENCODING_ENCODE_SMALL_BUFFER;
    }

    *(*data)++ = index / 157 + 0x81;

    if ((index % 157) < 0x3F) {
        *(*data)++ = (index % 157) + 0x40;
    }
    else {
        *(*data)++ = (index % 157) + 0x62;
    }

    return 2;
}

int8_t
lxb_encoding_encode_euc_jp_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                  const lxb_char_t *end, lxb_codepoint_t cp)
{
    uint16_t index;

    if (cp < 0x80) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = (lxb_char_t) cp;

        return 1;
    }

    if (cp == 0x00A5) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = 0x5C;

        return 1;
    }

    if (cp == 0x203E) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = 0x7E;

        return 1;
    }

    if ((*data + 2) > end) {
        return LXB_ENCODING_ENCODE_SMALL_BUFFER;
    }

    if ((unsigned) (cp - 0xFF61) <= (0xFF9F - 0xFF61)) {
        *(*data)++ = 0x8E;
        *(*data)++ = cp - 0xFF61 + 0xA1;

        return 2;
    }

    if (cp == 0x2212) {
        cp = 0xFF0D;
    }

    index = lxb_encoding_multi_jis0208_index(cp);
    if (index == UINT16_MAX) {
        return LXB_ENCODING_ENCODE_ERROR;
    }

    *(*data)++ = index / 94 + 0xA1;
    *(*data)++ = index % 94 + 0xA1;

    return 2;
}

int8_t
lxb_encoding_encode_euc_kr_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                  const lxb_char_t *end, lxb_codepoint_t cp)
{
    uint16_t index;

    if (cp < 0x80) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = (lxb_char_t) cp;

        return 1;
    }

    if ((*data + 2) > end) {
        return LXB_ENCODING_ENCODE_SMALL_BUFFER;
    }

    index = lxb_encoding_multi_euc_kr_index(cp);
    if (index == UINT16_MAX) {
        return LXB_ENCODING_ENCODE_ERROR;
    }

    *(*data)++ = index / 190 + 0x81;
    *(*data)++ = index % 190 + 0x41;

    return 2;
}

int8_t
lxb_encoding_encode_gbk_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                               const lxb_char_t *end, lxb_codepoint_t cp)
{
    uint16_t index;

    if (cp < 0x80) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = (lxb_char_t) cp;

        return 1;
    }

    if (cp == 0xE5E5) {
        return LXB_ENCODING_ENCODE_ERROR;
    }

    if (cp == 0x20AC) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = 0x80;

        return 1;
    }

    index = lxb_encoding_multi_gb18030_index(cp);
    if (index != UINT16_MAX) {
        if ((*data + 2) > end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = index / 190 + 0x81;

        if ((index % 190) < 0x3F) {
            *(*data)++ = (index % 190) + 0x40;
        }
        else {
            *(*data)++ = (index % 190) + 0x41;
        }

        return 2;
    }

    return LXB_ENCODING_ENCODE_ERROR;
}

int8_t
lxb_encoding_encode_ibm866_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                  const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_ibm866,
                                    LXB_ENCODING_SINGLE_HASH_IBM866_SIZE);
}

int8_t
lxb_encoding_encode_iso_2022_jp_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                       const lxb_char_t *end, lxb_codepoint_t cp)
{
    int8_t size;
    uint16_t index;
    unsigned state;

    size = 0;
    state = ctx->state;

begin:

    switch (ctx->state) {
        case LXB_ENCODING_ENCODE_2022_JP_ASCII:
            if (cp == 0x000E || cp == 0x000F || cp == 0x001B) {
                goto failed;
            }

            if (cp < 0x80) {
                if (*data >= end) {
                    goto small_buffer;
                }

                *(*data)++ = (lxb_char_t) cp;

                return size + 1;
            }

            if (cp == 0x00A5 || cp == 0x203E) {
                /*
                 * Do not switch to the ROMAN stage with prepend code point
                 * to stream, add it immediately.
                 */
                if ((*data + 4) > end) {
                    goto small_buffer;
                }

                ctx->state = LXB_ENCODING_ENCODE_2022_JP_ROMAN;

                if (cp == 0x00A5) {
                    memcpy(*data, "\x1B\x28\x4A\x5C", 4);
                    *data = *data + 4;

                    return size + 4;
                }

                memcpy(*data, "\x1B\x28\x4A\x7E", 4);
                *data = *data + 4;

                return size + 4;
            }

            break;

        case LXB_ENCODING_ENCODE_2022_JP_ROMAN:
            if (cp == 0x000E || cp == 0x000F || cp == 0x001B) {
                goto failed;
            }

            if (cp < 0x80) {
                switch (cp) {
                    case 0x005C:
                    case 0x007E:
                        break;

                    default:
                        if (*data >= end) {
                            goto small_buffer;
                        }

                        *(*data)++ = (lxb_char_t) cp;
                        return size + 1;
                }

                /*
                 * Do not switch to the ANSI stage with prepend code point
                 * to stream, add it immediately.
                 */
                if ((*data + 4) > end) {
                    goto small_buffer;
                }

                ctx->state = LXB_ENCODING_ENCODE_2022_JP_ASCII;

                memcpy(*data, "\x1B\x28\x42", 3);
                *data = *data + 3;

                *(*data)++ = (lxb_char_t) cp;

                return size + 4;
            }
            else if (cp == 0x00A5) {
                if (*data >= end) {
                    goto small_buffer;
                }

                *(*data)++ = 0x5C;
                return size + 1;
            }
            else if (cp == 0x203E) {
                if (*data >= end) {
                    goto small_buffer;
                }

                *(*data)++ = 0x7E;
                return size + 1;
            }

            break;

        case LXB_ENCODING_ENCODE_2022_JP_JIS0208:
            if (cp < 0x80) {
                if (cp == 0x000E || cp == 0x000F || cp == 0x001B) {
                    goto failed;
                }

                if ((*data + 4) > end) {
                    goto small_buffer;
                }

                ctx->state = LXB_ENCODING_ENCODE_2022_JP_ASCII;

                memcpy(*data, "\x1B\x28\x42", 3);
                *data = *data + 3;

                *(*data)++ = (lxb_char_t) cp;

                return size + 4;
            }

            if (cp == 0x00A5 || cp == 0x203E) {
                if ((*data + 4) > end) {
                    goto small_buffer;
                }

                ctx->state = LXB_ENCODING_ENCODE_2022_JP_ROMAN;

                if (cp == 0x00A5) {
                    memcpy(*data, "\x1B\x28\x4A\x5C", 4);
                    *data = *data + 4;

                    return size + 4;
                }

                memcpy(*data, "\x1B\x28\x4A\x7E", 4);
                *data = *data + 4;

                return size + 4;
            }

            break;
    }

    if ((*data + 2) > end) {
        goto small_buffer;
    }

    if (cp == 0x2212) {
        cp = 0xFF0D;
    }

    if ((unsigned) (cp - 0xFF61) <= (0xFF9F - 0xFF61)) {
        cp = lxb_encoding_multi_iso_2022_jp_katakana_map[cp - 0xFF61];
    }

    index = lxb_encoding_multi_jis0208_index(cp);
    if (index == UINT16_MAX) {
        goto failed;
    }

    if (ctx->state != LXB_ENCODING_ENCODE_2022_JP_JIS0208) {
        if ((*data + 3) > end) {
            goto small_buffer;
        }

        memcpy(*data, "\x1B\x24\x42", 3);
        *data = *data + 3;

        ctx->state = LXB_ENCODING_ENCODE_2022_JP_JIS0208;
        size += 3;

        goto begin;
    }

    *(*data)++ = index / 94 + 0x21;
    *(*data)++ = index % 94 + 0x21;

    return size + 2;

small_buffer:

    ctx->state = state;
    *data = *data - size;

    return LXB_ENCODING_ENCODE_SMALL_BUFFER;

failed:

    *data = *data - size;

    return LXB_ENCODING_ENCODE_ERROR;
}

int8_t
lxb_encoding_encode_iso_2022_jp_eof_single(lxb_encoding_encode_t *ctx,
                                       lxb_char_t **data, const lxb_char_t *end)
{
    if (ctx->state != LXB_ENCODING_ENCODE_2022_JP_ASCII) {
        if ((*data + 3) > end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        memcpy(*data, "\x1B\x28\x42", 3);
        *data = *data + 3;

        ctx->state = LXB_ENCODING_ENCODE_2022_JP_ASCII;

        return 3;
    }

    return 0;
}

int8_t
lxb_encoding_encode_iso_2022_jp_error_single(lxb_encoding_encode_t *ctx,
                                             lxb_char_t **data,
                                             const lxb_char_t *end,
                                             lxb_codepoint_t cp,
                                             lxb_codepoint_t *error)
{
    int8_t size;

    size = 0;

    if (ctx->state == LXB_ENCODING_ENCODE_2022_JP_JIS0208) {
        if ((*data + 3) > end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        memcpy(*data, "\x1B\x28\x42", 3);
        *data = *data + 3;

        ctx->state = LXB_ENCODING_ENCODE_2022_JP_ASCII;
        size = 3;
    }

    if (error != NULL) {
        if (cp == 0x000E || cp == 0x000F || cp == 0x001B) {
            *error = LXB_ENCODING_REPLACEMENT_CODEPOINT;
        }
        else {
            *error = cp;
        }
    }

    return size;
}

int8_t
lxb_encoding_encode_iso_8859_10_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                       const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_10,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_10_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_13_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                       const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_13,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_13_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_14_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                       const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_14,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_14_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_15_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                       const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_15,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_15_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_16_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                       const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_16,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_16_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_2_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                      const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_2,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_2_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_3_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                      const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_3,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_3_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_4_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                      const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_4,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_4_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_5_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                      const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_5,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_5_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_6_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                      const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_6,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_6_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_7_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                      const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_7,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_7_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_8_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                      const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_8,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_8_SIZE);
}

int8_t
lxb_encoding_encode_iso_8859_8_i_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_iso_8859_8,
                                    LXB_ENCODING_SINGLE_HASH_ISO_8859_8_SIZE);
}

int8_t
lxb_encoding_encode_koi8_r_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                  const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_koi8_r,
                                    LXB_ENCODING_SINGLE_HASH_KOI8_R_SIZE);
}

int8_t
lxb_encoding_encode_koi8_u_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                  const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_koi8_u,
                                    LXB_ENCODING_SINGLE_HASH_KOI8_U_SIZE);
}

int8_t
lxb_encoding_encode_shift_jis_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                     const lxb_char_t *end, lxb_codepoint_t cp)
{
    uint16_t index;
    uint32_t lead, trail;

    if (cp <= 0x80) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = (lxb_char_t) cp;

        return 1;
    }

    if ((unsigned) (cp - 0xFF61) <= (0xFF9F - 0xFF61)) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = cp - 0xFF61 + 0xA1;

        return 1;
    }

    switch (cp) {
        case 0x00A5:
            if (*data >= end) {
                return LXB_ENCODING_ENCODE_SMALL_BUFFER;
            }

            *(*data)++ = 0x5C;
            return 1;

        case 0x203E:
            if (*data >= end) {
                return LXB_ENCODING_ENCODE_SMALL_BUFFER;
            }

            *(*data)++ = 0x7E;
            return 1;

        case 0x2212:
            cp = 0xFF0D;
            break;
    }

    index = lxb_encoding_encode_shift_jis_index(cp);
    if (index == UINT16_MAX) {
        return LXB_ENCODING_ENCODE_ERROR;
    }

    if ((*data + 2) > end) {
        return LXB_ENCODING_ENCODE_SMALL_BUFFER;
    }

    lead = index / 188;
    trail = index % 188;

    *(*data)++ = lead + ((lead < 0x1F) ? 0x81 : 0xC1);
    *(*data)++ = trail + ((trail < 0x3F) ? 0x40 : 0x41);

    return 2;
}

lxb_inline void
lxb_encoding_encode_utf_16_write_single(bool is_be, lxb_char_t **data,
                                        lxb_codepoint_t cp)
{
    if (is_be) {
        *(*data)++ = cp >> 8;
        *(*data)++ = cp & 0x00FF;

        return;
    }

    *(*data)++ = cp & 0x00FF;
    *(*data)++ = cp >> 8;
}

lxb_inline int8_t
lxb_encoding_encode_utf_16_single(lxb_encoding_encode_t *ctx, bool is_be,
                   lxb_char_t **data, const lxb_char_t *end, lxb_codepoint_t cp)
{
    if ((cp >= 0xD800 && cp <= 0xDFFF)
        || cp > LXB_ENCODING_MAX_CODEPOINT)
    {
        return LXB_ENCODING_ENCODE_ERROR;
    }

    if (cp < 0x10000) {
        if ((*data + 2) > end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        lxb_encoding_encode_utf_16_write_single(is_be, data, cp);

        return 2;
    }

    if ((*data + 4) > end) {
        return LXB_ENCODING_ENCODE_SMALL_BUFFER;
    }

    cp -= 0x10000;

    lxb_encoding_encode_utf_16_write_single(is_be, data, (0xD800 | (cp >> 0x0A)));
    lxb_encoding_encode_utf_16_write_single(is_be, data, (0xDC00 | (cp & 0x03FF)));

    return 4;
}

int8_t
lxb_encoding_encode_utf_16be_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                    const lxb_char_t *end, lxb_codepoint_t cp)
{
    return lxb_encoding_encode_utf_16_single(ctx, true, data, end, cp);
}

int8_t
lxb_encoding_encode_utf_16le_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                    const lxb_char_t *end, lxb_codepoint_t cp)
{
    return lxb_encoding_encode_utf_16_single(ctx, false, data, end, cp);
}

int8_t
lxb_encoding_encode_utf_8_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                 const lxb_char_t *end, lxb_codepoint_t cp)
{
    lxb_char_t *p = *data;

    if (cp < 0x80) {
        if (p >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        /* 0xxxxxxx */
        p[0] = (lxb_char_t) cp;

        *data = p + 1;

        return 1;
    }

    if (cp < 0x800) {
        if ((p + 2) > end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        /* 110xxxxx 10xxxxxx */
        p[0] = (lxb_char_t) (0xC0 | (cp >> 6  ));
        p[1] = (lxb_char_t) (0x80 | (cp & 0x3F));

        *data = p + 2;

        return 2;
    }

    if (cp < 0x10000) {
        if (cp >= 0xD800 && cp <= 0xDFFF) {
            return LXB_ENCODING_ENCODE_ERROR;
        }

        if ((p + 3) > end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        /* 1110xxxx 10xxxxxx 10xxxxxx */
        p[0] = (lxb_char_t) (0xE0 | ((cp >> 12)));
        p[1] = (lxb_char_t) (0x80 | ((cp >> 6 ) & 0x3F));
        p[2] = (lxb_char_t) (0x80 | ( cp        & 0x3F));

        *data = p + 3;

        return 3;
    }

    if (cp < 0x110000) {
        if ((p + 4) > end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        /* 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx */
        p[0] = (lxb_char_t) (0xF0 | ( cp >> 18));
        p[1] = (lxb_char_t) (0x80 | ((cp >> 12) & 0x3F));
        p[2] = (lxb_char_t) (0x80 | ((cp >> 6 ) & 0x3F));
        p[3] = (lxb_char_t) (0x80 | ( cp        & 0x3F));

        *data = p + 4;

        return 4;
    }

    return LXB_ENCODING_ENCODE_ERROR;
}

int8_t
lxb_encoding_encode_utf_8_length(lxb_codepoint_t cp)
{
    if (cp < 0x80) {
        return 1;
    }
    else if (cp < 0x800) {
        return 2;
    }
    else if (cp < 0x10000) {
        return (cp >= 0xD800 && cp <= 0xDFFF) ? 0 : 3;
    }
    else if (cp < 0x110000) {
        return 4;
    }

    return 0;
}

int8_t
lxb_encoding_encode_gb18030_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                   const lxb_char_t *end, lxb_codepoint_t cp)
{
    uint32_t index;
    lxb_char_t *p = *data;

    if (cp < 0x80) {
        if (p >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        p[0] = (lxb_char_t) cp;

        *data = p + 1;

        return 1;
    }

    if (cp == 0xE5E5) {
        return LXB_ENCODING_ENCODE_ERROR;
    }

    index = lxb_encoding_multi_gb18030_index(cp);
    if (index != UINT16_MAX) {
        if ((p + 2) > end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        p[0] = index / 190 + 0x81;

        if ((index % 190) < 0x3F) {
            p[1] = (index % 190) + 0x40;
        }
        else {
            p[1] = (index % 190) + 0x41;
        }

        *data = p + 2;

        return 2;
    }

    if ((cp >= 0xD800 && cp <= 0xDFFF)
        || cp > LXB_ENCODING_MAX_CODEPOINT)
    {
        return LXB_ENCODING_ENCODE_ERROR;
    }

    if ((p + 4) > end) {
        return LXB_ENCODING_ENCODE_SMALL_BUFFER;
    }

    index = lxb_encoding_encode_gb18030_range(cp);

    p[0] = (index / (10 * 126 * 10)) + 0x81;
    p[1] = ((index % (10 * 126 * 10)) / (10 * 126)) + 0x30;

    index = (index % (10 * 126 * 10)) % (10 * 126);

    p[2] = (index / 10) + 0x81;
    p[3] = (index % 10) + 0x30;

    *data = p + 4;

    return 4;
}

int8_t
lxb_encoding_encode_macintosh_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                     const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_macintosh,
                                    LXB_ENCODING_SINGLE_HASH_MACINTOSH_SIZE);
}

int8_t
lxb_encoding_encode_replacement_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                       const lxb_char_t *end, lxb_codepoint_t cp)
{
    return LXB_ENCODING_ENCODE_ERROR;
}

int8_t
lxb_encoding_encode_windows_1250_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_1250,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1250_SIZE);
}

int8_t
lxb_encoding_encode_windows_1251_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_1251,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1251_SIZE);
}

int8_t
lxb_encoding_encode_windows_1252_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_1252,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1252_SIZE);
}

int8_t
lxb_encoding_encode_windows_1253_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_1253,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1253_SIZE);
}

int8_t
lxb_encoding_encode_windows_1254_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_1254,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1254_SIZE);
}

int8_t
lxb_encoding_encode_windows_1255_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_1255,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1255_SIZE);
}

int8_t
lxb_encoding_encode_windows_1256_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_1256,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1256_SIZE);
}

int8_t
lxb_encoding_encode_windows_1257_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_1257,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1257_SIZE);
}

int8_t
lxb_encoding_encode_windows_1258_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                        const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_1258,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_1258_SIZE);
}

int8_t
lxb_encoding_encode_windows_874_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                       const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_windows_874,
                                    LXB_ENCODING_SINGLE_HASH_WINDOWS_874_SIZE);
}

int8_t
lxb_encoding_encode_x_mac_cyrillic_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                          const lxb_char_t *end, lxb_codepoint_t cp)
{
    LXB_ENCODING_ENCODE_BYTE_SINGLE(lxb_encoding_single_hash_x_mac_cyrillic,
                                  LXB_ENCODING_SINGLE_HASH_X_MAC_CYRILLIC_SIZE);
}

int8_t
lxb_encoding_encode_x_user_defined_single(lxb_encoding_encode_t *ctx, lxb_char_t **data,
                                          const lxb_char_t *end, lxb_codepoint_t cp)
{
    if (cp < 0x80) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = (lxb_char_t) cp;

        return 1;
    }

    if (cp >= 0xF780 && cp <= 0xF7FF) {
        if (*data >= end) {
            return LXB_ENCODING_ENCODE_SMALL_BUFFER;
        }

        *(*data)++ = (lxb_char_t) (cp - 0xF780 + 0x80);

        return 1;
    }

    return LXB_ENCODING_ENCODE_ERROR;
}
