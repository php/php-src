/*
 * Copyright (C) 2023-2026 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include <math.h>
#include <float.h>

#include "lexbor/url/url.h"
#include "lexbor/core/conv.h"
#include "lexbor/core/utils.h"
#include "lexbor/core/serialize.h"
#include "lexbor/core/swar.h"
#include "lexbor/core/simd.h"
#include "lexbor/unicode/idna.h"

#ifndef LEXBOR_DISABLE_INTERNAL_EXTERN
    LXB_EXTERN const lxb_char_t lexbor_str_res_map_lowercase[256];
    LXB_EXTERN const size_t     lexbor_str_res_alphanumeric_character[256];
    LXB_EXTERN const size_t     lexbor_str_res_alpha_character[256];
    LXB_EXTERN const char       *lexbor_str_res_char_to_two_hex_value[257];
    LXB_EXTERN const lxb_char_t lexbor_str_res_map_num[256];
    LXB_EXTERN const lxb_char_t lexbor_str_res_map_hex[256];
#endif

#define LXB_URL_BUFFER_SIZE 4096
#define LXB_URL_BUFFER_NUM_SIZE 128

/*
 * Runs this short are sorted by insertion faster than by merging; the
 * sort of URLSearchParams merges runs of this length.
 */
#define LXB_URL_SEARCH_PARAMS_SORT_RUN 8

/*
 * DNS limits, the same as in lxb_unicode_idna_to_ascii() with VerifyDnsLength:
 * https://www.unicode.org/reports/tr46/#ToASCII
 */
#define LXB_URL_LABEL_MAX 63
#define LXB_URL_DOMAIN_MAX 253

/*
 * A string is written with vectors, so after the data it needs space for one
 * whole vector, which is also enough for '\0'.
 */
#define LXB_URL_STR_RESERVE 16

/*
 * Each string has the meta of the block, '\0', and alignment.
 */
#define LXB_URL_ROOM_STR_SIZE (lexbor_mraw_meta_size() + LEXBOR_MEM_ALIGN_STEP)

/*
 * Five strings: scheme, host, path, query, and fragment.
 */
#define LXB_URL_ROOM_SIZE (5 * LXB_URL_ROOM_STR_SIZE + LXB_URL_STR_RESERVE)

/*
 * Fewer different sizes make the search in the cache of the mraw faster.
 */
#define LXB_URL_ROOM_STEP 64

#define LXB_URL_WRITE_SIZE 512

/*
 * Three escaped bytes of an encoder, "%26%23", a code point, "%3B", and '\0'.
 */
#define LXB_URL_ENCODE_ERROR_SIZE 64

#define LXB_URL_STRINGS 7

#define LXB_URL_IDNA_FLAGS (LXB_UNICODE_IDNA_FLAG_CHECK_BIDI                   \
                            | LXB_UNICODE_IDNA_FLAG_CHECK_JOINERS)

#define LXB_URL_IDNA_STRICT_FLAGS                                              \
    (LXB_URL_IDNA_FLAGS | LXB_UNICODE_IDNA_FLAG_CHECK_HYPHENS                  \
     | LXB_UNICODE_IDNA_FLAG_USE_STD3ASCII_RULES                               \
     | LXB_UNICODE_IDNA_FLAG_VERIFY_DNS_LENGTH)


typedef enum {
    LXB_URL_HOST_OPT_UNDEF       = 0 << 0,
    LXB_URL_HOST_OPT_NOT_SPECIAL = 1 << 0,
    LXB_URL_HOST_OPT_DECODE      = 1 << 1,
    LXB_URL_HOST_OPT_IDNA        = 1 << 2
}
lxb_url_host_opt_t;

typedef enum {
    LXB_URL_SCAN_UNDEF       = 0x00,
    LXB_URL_SCAN_QUERY       = 1 << 0,
    LXB_URL_SCAN_FRAGMENT    = 1 << 1,
    LXB_URL_SCAN_OPAQUE_PATH = 1 << 2,
    LXB_URL_SCAN_HASH        = 1 << 3,
    LXB_URL_SCAN_QUESTION    = 1 << 4,
    LXB_URL_SCAN_AUTHORITY   = 1 << 5,
    LXB_URL_SCAN_PATH        = 1 << 6
}
lxb_url_scan_t;

typedef struct {
    const lxb_char_t        *label;
    bool                    valid;
    bool                    forbidden;
    lxb_unicode_idna_bidi_t bidi;
}
lxb_url_domain_t;

typedef struct {
    const lxb_char_t   *data;
    const lxb_char_t   *domain;
    const lxb_char_t   *p;
    size_t             decoded;
    lxb_url_host_opt_t opt;
}
lxb_url_host_pos_t;

typedef struct {
    lxb_url_t    *url;
    lxb_char_t   *data;
    lxb_char_t   *end;
    lxb_char_t   *last;
    lexbor_str_t *str;
}
lxb_url_room_t;

typedef struct {
    lexbor_mraw_t  *mraw;
    lxb_url_room_t *room;
    lexbor_str_t   *str;
}
lxb_url_idna_ctx_t;

typedef struct {
    lxb_url_room_t   room;
    lxb_url_t        *url;
    const lxb_char_t *pos;
    lxb_url_state_t  state;
}
lxb_url_start_t;

typedef struct {
    lexbor_serialize_cb_f cb;
    void                  *ctx;
    size_t                length;
    lxb_char_t            data[LXB_URL_WRITE_SIZE];
}
lxb_url_write_t;

typedef struct {
    size_t offset;
    size_t removed;
}
lxb_url_copy_run_t;

typedef struct {
    lxb_url_copy_run_t *runs;
    size_t             runs_length;
    size_t             runs_size;
    size_t             length;
    size_t             from;
    lxb_url_copy_run_t runs_inline[8];
}
lxb_url_copy_t;

typedef struct {
    lexbor_serialize_cb_f cb;
    void                  *ctx;
    bool                  called;
}
lxb_url_unicode_ctx_t;

typedef struct {
    lexbor_str_t **out_buf;
    size_t out_length;
    size_t out_size;
}
lxb_url_search_params_ctx_t;


static const uint8_t lxb_url_map[256] =
{
    LXB_URL_MAP_ALL, /* 0x00 */
    LXB_URL_MAP_ALL, /* 0x01 */
    LXB_URL_MAP_ALL, /* 0x02 */
    LXB_URL_MAP_ALL, /* 0x03 */
    LXB_URL_MAP_ALL, /* 0x04 */
    LXB_URL_MAP_ALL, /* 0x05 */
    LXB_URL_MAP_ALL, /* 0x06 */
    LXB_URL_MAP_ALL, /* 0x07 */
    LXB_URL_MAP_ALL, /* 0x08 */
    LXB_URL_MAP_ALL, /* 0x09 */
    LXB_URL_MAP_ALL, /* 0x0a */
    LXB_URL_MAP_ALL, /* 0x0b */
    LXB_URL_MAP_ALL, /* 0x0c */
    LXB_URL_MAP_ALL, /* 0x0d */
    LXB_URL_MAP_ALL, /* 0x0e */
    LXB_URL_MAP_ALL, /* 0x0f */
    LXB_URL_MAP_ALL, /* 0x10 */
    LXB_URL_MAP_ALL, /* 0x11 */
    LXB_URL_MAP_ALL, /* 0x12 */
    LXB_URL_MAP_ALL, /* 0x13 */
    LXB_URL_MAP_ALL, /* 0x14 */
    LXB_URL_MAP_ALL, /* 0x15 */
    LXB_URL_MAP_ALL, /* 0x16 */
    LXB_URL_MAP_ALL, /* 0x17 */
    LXB_URL_MAP_ALL, /* 0x18 */
    LXB_URL_MAP_ALL, /* 0x19 */
    LXB_URL_MAP_ALL, /* 0x1a */
    LXB_URL_MAP_ALL, /* 0x1b */
    LXB_URL_MAP_ALL, /* 0x1c */
    LXB_URL_MAP_ALL, /* 0x1d */
    LXB_URL_MAP_ALL, /* 0x1e */
    LXB_URL_MAP_ALL, /* 0x1f */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_FRAGMENT|LXB_URL_MAP_QUERY|LXB_URL_MAP_SPECIAL_QUERY|LXB_URL_MAP_PATH|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x20 ( ) */
    LXB_URL_MAP_X_WWW_FORM, /* 0x21 (!) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_FRAGMENT|LXB_URL_MAP_QUERY|LXB_URL_MAP_SPECIAL_QUERY|LXB_URL_MAP_PATH|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x22 (") */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_QUERY|LXB_URL_MAP_SPECIAL_QUERY|LXB_URL_MAP_PATH|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x23 (#) */
    LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x24 ($) */
    LXB_URL_MAP_X_WWW_FORM, /* 0x25 (%) */
    LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x26 (&) */
    LXB_URL_MAP_SPECIAL_QUERY|LXB_URL_MAP_X_WWW_FORM, /* 0x27 (') */
    LXB_URL_MAP_X_WWW_FORM, /* 0x28 (() */
    LXB_URL_MAP_X_WWW_FORM, /* 0x29 ()) */
    LXB_URL_MAP_UNDEF, /* 0x2a (*) */
    LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x2b (+) */
    LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x2c (,) */
    LXB_URL_MAP_UNDEF, /* 0x2d (-) */
    LXB_URL_MAP_UNDEF, /* 0x2e (.) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x2f (/) */
    LXB_URL_MAP_UNDEF, /* 0x30 (0) */
    LXB_URL_MAP_UNDEF, /* 0x31 (1) */
    LXB_URL_MAP_UNDEF, /* 0x32 (2) */
    LXB_URL_MAP_UNDEF, /* 0x33 (3) */
    LXB_URL_MAP_UNDEF, /* 0x34 (4) */
    LXB_URL_MAP_UNDEF, /* 0x35 (5) */
    LXB_URL_MAP_UNDEF, /* 0x36 (6) */
    LXB_URL_MAP_UNDEF, /* 0x37 (7) */
    LXB_URL_MAP_UNDEF, /* 0x38 (8) */
    LXB_URL_MAP_UNDEF, /* 0x39 (9) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x3a (:) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x3b (;) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_FRAGMENT|LXB_URL_MAP_QUERY|LXB_URL_MAP_SPECIAL_QUERY|LXB_URL_MAP_PATH|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x3c (<) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x3d (=) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_FRAGMENT|LXB_URL_MAP_QUERY|LXB_URL_MAP_SPECIAL_QUERY|LXB_URL_MAP_PATH|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x3e (>) */
    LXB_URL_MAP_PATH|LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x3f (?) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x40 (@) */
    LXB_URL_MAP_UNDEF, /* 0x41 (A) */
    LXB_URL_MAP_UNDEF, /* 0x42 (B) */
    LXB_URL_MAP_UNDEF, /* 0x43 (C) */
    LXB_URL_MAP_UNDEF, /* 0x44 (D) */
    LXB_URL_MAP_UNDEF, /* 0x45 (E) */
    LXB_URL_MAP_UNDEF, /* 0x46 (F) */
    LXB_URL_MAP_UNDEF, /* 0x47 (G) */
    LXB_URL_MAP_UNDEF, /* 0x48 (H) */
    LXB_URL_MAP_UNDEF, /* 0x49 (I) */
    LXB_URL_MAP_UNDEF, /* 0x4a (J) */
    LXB_URL_MAP_UNDEF, /* 0x4b (K) */
    LXB_URL_MAP_UNDEF, /* 0x4c (L) */
    LXB_URL_MAP_UNDEF, /* 0x4d (M) */
    LXB_URL_MAP_UNDEF, /* 0x4e (N) */
    LXB_URL_MAP_UNDEF, /* 0x4f (O) */
    LXB_URL_MAP_UNDEF, /* 0x50 (P) */
    LXB_URL_MAP_UNDEF, /* 0x51 (Q) */
    LXB_URL_MAP_UNDEF, /* 0x52 (R) */
    LXB_URL_MAP_UNDEF, /* 0x53 (S) */
    LXB_URL_MAP_UNDEF, /* 0x54 (T) */
    LXB_URL_MAP_UNDEF, /* 0x55 (U) */
    LXB_URL_MAP_UNDEF, /* 0x56 (V) */
    LXB_URL_MAP_UNDEF, /* 0x57 (W) */
    LXB_URL_MAP_UNDEF, /* 0x58 (X) */
    LXB_URL_MAP_UNDEF, /* 0x59 (Y) */
    LXB_URL_MAP_UNDEF, /* 0x5a (Z) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x5b ([) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x5c (\) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x5d (]) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_PATH|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x5e (^) */
    LXB_URL_MAP_UNDEF, /* 0x5f (_) */
    LXB_URL_MAP_PATH|LXB_URL_MAP_FRAGMENT|LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x60 (`) */
    LXB_URL_MAP_UNDEF, /* 0x61 (a) */
    LXB_URL_MAP_UNDEF, /* 0x62 (b) */
    LXB_URL_MAP_UNDEF, /* 0x63 (c) */
    LXB_URL_MAP_UNDEF, /* 0x64 (d) */
    LXB_URL_MAP_UNDEF, /* 0x65 (e) */
    LXB_URL_MAP_UNDEF, /* 0x66 (f) */
    LXB_URL_MAP_UNDEF, /* 0x67 (g) */
    LXB_URL_MAP_UNDEF, /* 0x68 (h) */
    LXB_URL_MAP_UNDEF, /* 0x69 (i) */
    LXB_URL_MAP_UNDEF, /* 0x6a (j) */
    LXB_URL_MAP_UNDEF, /* 0x6b (k) */
    LXB_URL_MAP_UNDEF, /* 0x6c (l) */
    LXB_URL_MAP_UNDEF, /* 0x6d (m) */
    LXB_URL_MAP_UNDEF, /* 0x6e (n) */
    LXB_URL_MAP_UNDEF, /* 0x6f (o) */
    LXB_URL_MAP_UNDEF, /* 0x70 (p) */
    LXB_URL_MAP_UNDEF, /* 0x71 (q) */
    LXB_URL_MAP_UNDEF, /* 0x72 (r) */
    LXB_URL_MAP_UNDEF, /* 0x73 (s) */
    LXB_URL_MAP_UNDEF, /* 0x74 (t) */
    LXB_URL_MAP_UNDEF, /* 0x75 (u) */
    LXB_URL_MAP_UNDEF, /* 0x76 (v) */
    LXB_URL_MAP_UNDEF, /* 0x77 (w) */
    LXB_URL_MAP_UNDEF, /* 0x78 (x) */
    LXB_URL_MAP_UNDEF, /* 0x79 (y) */
    LXB_URL_MAP_UNDEF, /* 0x7a (z) */
    LXB_URL_MAP_PATH|LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x7b ({) */
    LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x7c (|) */
    LXB_URL_MAP_PATH|LXB_URL_MAP_USERINFO|LXB_URL_MAP_COMPONENT|LXB_URL_MAP_X_WWW_FORM, /* 0x7d (}) */
    LXB_URL_MAP_X_WWW_FORM, /* 0x7e (~) */
    LXB_URL_MAP_ALL, /* 0x7f */
    LXB_URL_MAP_ALL, /* 0x80 */
    LXB_URL_MAP_ALL, /* 0x81 */
    LXB_URL_MAP_ALL, /* 0x82 */
    LXB_URL_MAP_ALL, /* 0x83 */
    LXB_URL_MAP_ALL, /* 0x84 */
    LXB_URL_MAP_ALL, /* 0x85 */
    LXB_URL_MAP_ALL, /* 0x86 */
    LXB_URL_MAP_ALL, /* 0x87 */
    LXB_URL_MAP_ALL, /* 0x88 */
    LXB_URL_MAP_ALL, /* 0x89 */
    LXB_URL_MAP_ALL, /* 0x8a */
    LXB_URL_MAP_ALL, /* 0x8b */
    LXB_URL_MAP_ALL, /* 0x8c */
    LXB_URL_MAP_ALL, /* 0x8d */
    LXB_URL_MAP_ALL, /* 0x8e */
    LXB_URL_MAP_ALL, /* 0x8f */
    LXB_URL_MAP_ALL, /* 0x90 */
    LXB_URL_MAP_ALL, /* 0x91 */
    LXB_URL_MAP_ALL, /* 0x92 */
    LXB_URL_MAP_ALL, /* 0x93 */
    LXB_URL_MAP_ALL, /* 0x94 */
    LXB_URL_MAP_ALL, /* 0x95 */
    LXB_URL_MAP_ALL, /* 0x96 */
    LXB_URL_MAP_ALL, /* 0x97 */
    LXB_URL_MAP_ALL, /* 0x98 */
    LXB_URL_MAP_ALL, /* 0x99 */
    LXB_URL_MAP_ALL, /* 0x9a */
    LXB_URL_MAP_ALL, /* 0x9b */
    LXB_URL_MAP_ALL, /* 0x9c */
    LXB_URL_MAP_ALL, /* 0x9d */
    LXB_URL_MAP_ALL, /* 0x9e */
    LXB_URL_MAP_ALL, /* 0x9f */
    LXB_URL_MAP_ALL, /* 0xa0 */
    LXB_URL_MAP_ALL, /* 0xa1 */
    LXB_URL_MAP_ALL, /* 0xa2 */
    LXB_URL_MAP_ALL, /* 0xa3 */
    LXB_URL_MAP_ALL, /* 0xa4 */
    LXB_URL_MAP_ALL, /* 0xa5 */
    LXB_URL_MAP_ALL, /* 0xa6 */
    LXB_URL_MAP_ALL, /* 0xa7 */
    LXB_URL_MAP_ALL, /* 0xa8 */
    LXB_URL_MAP_ALL, /* 0xa9 */
    LXB_URL_MAP_ALL, /* 0xaa */
    LXB_URL_MAP_ALL, /* 0xab */
    LXB_URL_MAP_ALL, /* 0xac */
    LXB_URL_MAP_ALL, /* 0xad */
    LXB_URL_MAP_ALL, /* 0xae */
    LXB_URL_MAP_ALL, /* 0xaf */
    LXB_URL_MAP_ALL, /* 0xb0 */
    LXB_URL_MAP_ALL, /* 0xb1 */
    LXB_URL_MAP_ALL, /* 0xb2 */
    LXB_URL_MAP_ALL, /* 0xb3 */
    LXB_URL_MAP_ALL, /* 0xb4 */
    LXB_URL_MAP_ALL, /* 0xb5 */
    LXB_URL_MAP_ALL, /* 0xb6 */
    LXB_URL_MAP_ALL, /* 0xb7 */
    LXB_URL_MAP_ALL, /* 0xb8 */
    LXB_URL_MAP_ALL, /* 0xb9 */
    LXB_URL_MAP_ALL, /* 0xba */
    LXB_URL_MAP_ALL, /* 0xbb */
    LXB_URL_MAP_ALL, /* 0xbc */
    LXB_URL_MAP_ALL, /* 0xbd */
    LXB_URL_MAP_ALL, /* 0xbe */
    LXB_URL_MAP_ALL, /* 0xbf */
    LXB_URL_MAP_ALL, /* 0xc0 */
    LXB_URL_MAP_ALL, /* 0xc1 */
    LXB_URL_MAP_ALL, /* 0xc2 */
    LXB_URL_MAP_ALL, /* 0xc3 */
    LXB_URL_MAP_ALL, /* 0xc4 */
    LXB_URL_MAP_ALL, /* 0xc5 */
    LXB_URL_MAP_ALL, /* 0xc6 */
    LXB_URL_MAP_ALL, /* 0xc7 */
    LXB_URL_MAP_ALL, /* 0xc8 */
    LXB_URL_MAP_ALL, /* 0xc9 */
    LXB_URL_MAP_ALL, /* 0xca */
    LXB_URL_MAP_ALL, /* 0xcb */
    LXB_URL_MAP_ALL, /* 0xcc */
    LXB_URL_MAP_ALL, /* 0xcd */
    LXB_URL_MAP_ALL, /* 0xce */
    LXB_URL_MAP_ALL, /* 0xcf */
    LXB_URL_MAP_ALL, /* 0xd0 */
    LXB_URL_MAP_ALL, /* 0xd1 */
    LXB_URL_MAP_ALL, /* 0xd2 */
    LXB_URL_MAP_ALL, /* 0xd3 */
    LXB_URL_MAP_ALL, /* 0xd4 */
    LXB_URL_MAP_ALL, /* 0xd5 */
    LXB_URL_MAP_ALL, /* 0xd6 */
    LXB_URL_MAP_ALL, /* 0xd7 */
    LXB_URL_MAP_ALL, /* 0xd8 */
    LXB_URL_MAP_ALL, /* 0xd9 */
    LXB_URL_MAP_ALL, /* 0xda */
    LXB_URL_MAP_ALL, /* 0xdb */
    LXB_URL_MAP_ALL, /* 0xdc */
    LXB_URL_MAP_ALL, /* 0xdd */
    LXB_URL_MAP_ALL, /* 0xde */
    LXB_URL_MAP_ALL, /* 0xdf */
    LXB_URL_MAP_ALL, /* 0xe0 */
    LXB_URL_MAP_ALL, /* 0xe1 */
    LXB_URL_MAP_ALL, /* 0xe2 */
    LXB_URL_MAP_ALL, /* 0xe3 */
    LXB_URL_MAP_ALL, /* 0xe4 */
    LXB_URL_MAP_ALL, /* 0xe5 */
    LXB_URL_MAP_ALL, /* 0xe6 */
    LXB_URL_MAP_ALL, /* 0xe7 */
    LXB_URL_MAP_ALL, /* 0xe8 */
    LXB_URL_MAP_ALL, /* 0xe9 */
    LXB_URL_MAP_ALL, /* 0xea */
    LXB_URL_MAP_ALL, /* 0xeb */
    LXB_URL_MAP_ALL, /* 0xec */
    LXB_URL_MAP_ALL, /* 0xed */
    LXB_URL_MAP_ALL, /* 0xee */
    LXB_URL_MAP_ALL, /* 0xef */
    LXB_URL_MAP_ALL, /* 0xf0 */
    LXB_URL_MAP_ALL, /* 0xf1 */
    LXB_URL_MAP_ALL, /* 0xf2 */
    LXB_URL_MAP_ALL, /* 0xf3 */
    LXB_URL_MAP_ALL, /* 0xf4 */
    LXB_URL_MAP_ALL, /* 0xf5 */
    LXB_URL_MAP_ALL, /* 0xf6 */
    LXB_URL_MAP_ALL, /* 0xf7 */
    LXB_URL_MAP_ALL, /* 0xf8 */
    LXB_URL_MAP_ALL, /* 0xf9 */
    LXB_URL_MAP_ALL, /* 0xfa */
    LXB_URL_MAP_ALL, /* 0xfb */
    LXB_URL_MAP_ALL, /* 0xfc */
    LXB_URL_MAP_ALL, /* 0xfd */
    LXB_URL_MAP_ALL, /* 0xfe */
    LXB_URL_MAP_ALL, /* 0xff */
};

/*
 * U+0000 NULL, U+0009 TAB, U+000A LF, U+000D CR, U+0020 SPACE, U+0023 (#),
 * U+002F (/), U+003A (:), U+003C (<), U+003E (>), U+003F (?), U+0040 (@),
 * U+005B ([), U+005C (\), U+005D (]), U+005E (^), or U+007C (|).
 * U+0000 NULL to U+001F, U+0025 (%), or U+007F DELETE.
 */
static const lxb_char_t lxb_url_map_domain_lowercase[256] =
{
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x21, 0x22, 0x00, 0x24, 0x00, 0x26, 0x27,
    0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x00, 0x30, 0x31,
    0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x00, 0x3b,
    0x00, 0x3d, 0x00, 0x00, 0x00, 0x61, 0x62, 0x63, 0x64, 0x65,
    0x66, 0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79,
    0x7a, 0x00, 0x00, 0x00, 0x00, 0x5f, 0x60, 0x61, 0x62, 0x63,
    0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d,
    0x6e, 0x6f, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77,
    0x78, 0x79, 0x7a, 0x7b, 0x00, 0x7d, 0x7e, 0x00, 0x80, 0x81,
    0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x8b,
    0x8c, 0x8d, 0x8e, 0x8f, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95,
    0x96, 0x97, 0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f,
    0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9,
    0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf, 0xb0, 0xb1, 0xb2, 0xb3,
    0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd,
    0xbe, 0xbf, 0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7,
    0xc8, 0xc9, 0xca, 0xcb, 0xcc, 0xcd, 0xce, 0xcf, 0xd0, 0xd1,
    0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xdb,
    0xdc, 0xdd, 0xde, 0xdf, 0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5,
    0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0xee, 0xef,
    0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9,
    0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xff
};

static const lxb_char_t lxb_url_map_domain_ldh[256] =
{
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x2d, 0x00, 0x00, 0x30, 0x31,
    0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x61, 0x62, 0x63, 0x64, 0x65,
    0x66, 0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79,
    0x7a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x61, 0x62, 0x63,
    0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d,
    0x6e, 0x6f, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77,
    0x78, 0x79, 0x7a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const lxb_char_t lxb_url_map_host_delimiter[256] =
{
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01
};

static const lxb_char_t lxb_url_map_scan[256] =
{
    0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47,
    0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47,
    0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47,
    0x47, 0x47, 0x47, 0x00, 0x47, 0x6f, 0x00, 0x67, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x60, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00,
    0x47, 0x00, 0x47, 0x74, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x67, 0x67, 0x47, 0x47, 0x00, 0x47, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x47, 0x47, 0x47, 0x00, 0x47, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67,
    0x67, 0x67, 0x67, 0x67, 0x67, 0x67
};

/*
 * U+0000 NULL, U+0009 TAB, U+000A LF, U+000D CR, U+0020 SPACE, U+0023 (#),
 * U+002F (/), U+003A (:), U+003C (<), U+003E (>), U+003F (?), U+0040 (@),
 * U+005B ([), U+005C (\), U+005D (]), U+005E (^), or U+007C (|).
 */
static const lxb_char_t lxb_url_map_forbidden_host_cp[128] =
{
    0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x09,
    0x0a, 0xff, 0xff, 0x0d, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0x20, 0xff, 0xff, 0x23, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x2f, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x3a, 0xff,
    0x3c, 0xff, 0x3e, 0x3f, 0x40, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0x5b, 0x5c, 0x5d, 0x5e, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0x7c, 0xff, 0xff, 0xff
};

static const lxb_char_t lxb_url_map_num_8[] = {
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05,
    0x06, 0x07, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff
};

static const lxb_char_t lxb_url_codepoint_alphanumeric[0xA0] = {
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0x21, 0xff, 0xff, 0x24, 0xff, 0x26, 0x27,
    0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37,
    0x38, 0x39, 0x3a, 0x3b, 0xff, 0x3d, 0xff, 0x3f,
    0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47,
    0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f,
    0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57,
    0x58, 0x59, 0x5a, 0xff, 0xff, 0xff, 0xff, 0x5f,
    0xff, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67,
    0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77,
    0x78, 0x79, 0x7a, 0xff, 0xff, 0xff, 0x7e, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
};

static const lxb_url_scheme_data_t
lxb_url_scheme_res[LXB_URL_SCHEMEL_TYPE__LAST_ENTRY] =
{
    {.name = lexbor_str("#undef"),   0,   LXB_URL_SCHEMEL_TYPE__UNDEF  },
    {.name = lexbor_str("#unknown"), 0,   LXB_URL_SCHEMEL_TYPE__UNKNOWN},
    {.name = lexbor_str("http"),     80,  LXB_URL_SCHEMEL_TYPE_HTTP    },
    {.name = lexbor_str("https"),    443, LXB_URL_SCHEMEL_TYPE_HTTPS   },
    {.name = lexbor_str("ws"),       80,  LXB_URL_SCHEMEL_TYPE_WS      },
    {.name = lexbor_str("wss"),      443, LXB_URL_SCHEMEL_TYPE_WSS     },
    {.name = lexbor_str("ftp"),      21,  LXB_URL_SCHEMEL_TYPE_FTP     },
    {.name = lexbor_str("file"),     0,   LXB_URL_SCHEMEL_TYPE_FILE    }
};

static const size_t
lxb_url_scheme_length = sizeof(lxb_url_scheme_res) / sizeof(lxb_url_scheme_data_t);

static const lxb_char_t lxb_url_replacement[3] = {0xEF, 0xBF, 0xBD};


#define lxb_url_parse_return(orig, buf, status)                               \
    do {                                                                      \
        if ((buf) != (orig)) {                                                \
            lxb_url_copy_destroy(parser, (orig), (buf));                      \
        }                                                                     \
        lxb_url_room_free(&room);                                             \
        return (status);                                                      \
    }                                                                         \
    while (false)

#define lxb_url_serialize_write(write, data, length, status)                  \
    do {                                                                      \
        (status) = lxb_url_write_data((write), (data), (length));             \
        if ((status) != LXB_STATUS_OK) {                                      \
            return (status);                                                  \
        }                                                                     \
    }                                                                         \
    while (false)

#define lxb_url_is_windows_letter(data)                                       \
    (((data) >= 'a' && (data) <= 'z') || ((data) >= 'A' && (data) <= 'Z'))


static lxb_status_t
lxb_url_leading_trailing(lxb_url_parser_t *parser,
                         const lxb_char_t **data, size_t *length);

static const lxb_char_t *
lxb_url_remove_tab_newline(lxb_url_parser_t *parser,
                           const lxb_char_t *data, size_t *length);

const lxb_char_t *
lxb_url_remove_tab_newline_copy(lxb_url_parser_t *parser,
                                const lxb_char_t *data, const lxb_char_t *p,
                                size_t *length);

static void
lxb_url_copy_destroy(lxb_url_parser_t *parser, const lxb_char_t *data,
                     const lxb_char_t *buf);

static const lxb_url_scheme_data_t *
lxb_url_scheme_find(const lxb_char_t *data, size_t length);

static lxb_status_t
lxb_url_parse_states(lxb_url_parser_t *parser, lxb_url_t *url,
                     const lxb_url_t *base_url,
                     const lxb_char_t *data, size_t length,
                     lxb_url_state_t override_state, lxb_encoding_t encoding,
                     const lxb_url_start_t *start);

static lxb_status_t
lxb_url_parse_basic_h(lxb_url_parser_t *parser, lxb_url_t *url,
                      const lxb_url_t *base_url,
                      const lxb_char_t *data, size_t length,
                      lxb_url_state_t override_state, lxb_encoding_t encoding);

static lxb_status_t
lxb_url_parse_full(lxb_url_parser_t *parser, const lxb_url_t *base_url,
                   const lxb_char_t *data, size_t length,
                   lxb_encoding_t encoding);

static bool
lxb_url_normalized_windows_drive_letter(const lxb_char_t *data,
                                        const lxb_char_t *end);

lxb_inline lxb_char_t *
lxb_url_percent_encode_byte(lxb_char_t *pd, lxb_char_t c,
                            const uint8_t *url_map, lxb_url_map_type_t enmap,
                            bool space_as_plus);

static lxb_status_t
lxb_url_percent_encode_after_encoding(const lxb_char_t *data,
                                      const lxb_char_t *end, lexbor_str_t *str,
                                      lexbor_mraw_t *mraw, lxb_url_room_t *room,
                                      const uint8_t *url_map,
                                      const lxb_encoding_data_t *encoding,
                                      lxb_url_map_type_t enmap,
                                      bool space_as_plus, bool well_formed);

static lxb_status_t
lxb_url_percent_encode_after_utf_8(const lxb_char_t *data,
                                   const lxb_char_t *end, lexbor_str_t *str,
                                   lexbor_mraw_t *mraw, lxb_url_room_t *room,
                                   const uint8_t *url_map,
                                   lxb_url_map_type_t enmap,
                                   bool space_as_plus, bool well_formed);

static lxb_char_t *
lxb_url_percent_encode_ill_formed(lxb_char_t *pd, const lxb_char_t *p,
                                  const lxb_char_t *end, const uint8_t *url_map,
                                  lxb_url_map_type_t enmap, bool space_as_plus);

static lxb_status_t
lxb_url_host_parse(lxb_url_parser_t *parser, const lxb_char_t *data,
                   const lxb_char_t *end, lxb_url_host_t *host,
                   lexbor_mraw_t *mraw, lxb_url_host_opt_t opt,
                   lxb_url_room_t *room);

static lxb_status_t
lxb_url_host_idna_cb(const lxb_char_t *data, size_t len, void *ctx);

static lxb_status_t
lxb_url_host_unicode_cb(const lxb_char_t *data, size_t len, void *ctx);

static lxb_status_t
lxb_url_ipv4_parse(lxb_url_parser_t *parser, const lxb_char_t *data,
                   const lxb_char_t *end, uint32_t *ipv6,
                   lxb_url_host_pos_t *hp);

static lxb_status_t
lxb_url_ipv4_number_parse(const lxb_char_t *data,
                          const lxb_char_t *end, uint64_t *num);

static bool
lxb_url_is_ipv4(lxb_url_parser_t *parser, const lxb_char_t *data,
                const lxb_char_t *end);

static lxb_status_t
lxb_url_ipv6_parse(lxb_url_parser_t *parser, const lxb_char_t *data,
                   const lxb_char_t *end, uint16_t *ipv6);

static lxb_status_t
lxb_url_ipv4_in_ipv6_parse(lxb_url_parser_t *parser, const lxb_char_t **data,
                           const lxb_char_t *end, uint16_t **pieces);

static lxb_status_t
lxb_url_opaque_host_parse(lxb_url_parser_t *parser, const lxb_char_t *data,
                          const lxb_char_t *end, lxb_url_host_t *host,
                          lexbor_mraw_t *mraw, lxb_url_room_t *room);

static lxb_status_t
lxb_url_percent_decode(const lxb_char_t *data, const lxb_char_t *end,
                       lexbor_str_t *str, lexbor_mraw_t *mraw,
                       lxb_url_room_t *room, lxb_url_host_opt_t *opt,
                       lxb_url_domain_t *dm);

static lxb_status_t
lxb_url_percent_decode_plus(const lxb_char_t *data, const lxb_char_t *end,
                            lexbor_str_t *str, lexbor_mraw_t *mraw);

static const lxb_char_t *
lxb_url_path_part_by_index(const lxb_url_t *url, size_t index,
                           size_t *out_length);

static lxb_status_t
lxb_url_host_set_h(lxb_url_t *url, lxb_url_parser_t *parser,
                   const lxb_char_t *host, size_t length,
                   lxb_url_state_t override_state);

static lxb_status_t
lxb_url_search_params_parse(lxb_url_search_params_t *search_params,
                            const lxb_char_t *query, size_t length);


lxb_url_parser_t *
lxb_url_parser_create(void)
{
    return lexbor_calloc(1, sizeof(lxb_url_parser_t));
}

lxb_status_t
lxb_url_parser_init(lxb_url_parser_t *parser, lexbor_mraw_t *mraw)
{
    bool itmy;
    lxb_status_t status;

    if (parser == NULL) {
        return LXB_STATUS_ERROR_OBJECT_IS_NULL;
    }

    itmy = false;

    if (mraw == NULL) {
        mraw = lexbor_mraw_create();
        status = lexbor_mraw_init(mraw, LXB_URL_BUFFER_SIZE);
        if (status != LXB_STATUS_OK) {
            goto failed;
        }

        itmy = true;
    }

    parser->mraw = mraw;
    parser->log = NULL;
    parser->idna = NULL;
    parser->buffer = NULL;

    return LXB_STATUS_OK;

failed:

    if (itmy) {
        (void) lexbor_mraw_destroy(mraw, true);
    }

    memset(parser, 0x00, sizeof(lxb_url_parser_t));

    return status;
}

void
lxb_url_parser_clean(lxb_url_parser_t *parser)
{
    parser->url = NULL;

    if (parser->log != NULL) {
        lexbor_plog_clean(parser->log);
    }
}

lxb_url_parser_t *
lxb_url_parser_destroy(lxb_url_parser_t *parser, bool destroy_self)
{
    if (parser == NULL) {
        return NULL;
    }

    parser->log = lexbor_plog_destroy(parser->log, true);
    parser->idna = lxb_unicode_idna_destroy(parser->idna, true);

    if (destroy_self) {
        return lexbor_free(parser);
    }

    return parser;
}

void
lxb_url_parser_memory_destroy(lxb_url_parser_t *parser)
{
    parser->mraw = lexbor_mraw_destroy(parser->mraw, true);
}

static lxb_status_t
lxb_url_log_append(lxb_url_parser_t *parser, const lxb_char_t *pos,
                   lxb_url_error_type_t type)
{
    void *entry;
    lxb_status_t status;

    if (parser->log == NULL) {
        parser->log = lexbor_plog_create();
        status = lexbor_plog_init(parser->log, 5, sizeof(lexbor_plog_entry_t));
        if (status != LXB_STATUS_OK) {
            parser->log = lexbor_plog_destroy(parser->log, true);
            return status;
        }
    }

    entry = lexbor_plog_push(parser->log, pos, NULL, type);
    if (entry == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_url_str_init(lexbor_str_t *str, lexbor_mraw_t *mraw, size_t length)
{
    size_t size;
    const lxb_char_t *p;

    if (str->data == NULL) {
        p = lexbor_str_init(str, mraw, length);
        if (p == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }
    }
    else {
        size = str->length + length;

        if (size > lexbor_str_size(str)) {
            p = lexbor_str_realloc(str, mraw, size);
            if (p == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }
        }
    }

    return LXB_STATUS_OK;
}

lxb_inline void
lxb_url_copy(lxb_char_t *to, const lxb_char_t *data, size_t length)
{
    lxb_char_t *last;
    const lxb_char_t *data_last;

    if (length >= 16) {
        last = to + (length - 16);
        data_last = data + (length - 16);

        while (to < last) {
            memcpy(to, data, 16);
            to += 16;
            data += 16;
        }

        memcpy(last, data_last, 16);
    }
    else if (length >= 8) {
        memcpy(to, data, 8);
        memcpy(to + (length - 8), data + (length - 8), 8);
    }
    else if (length >= 4) {
        memcpy(to, data, 4);
        memcpy(to + (length - 4), data + (length - 4), 4);
    }
    else if (length != 0) {
        to[0] = data[0];
        to[length / 2] = data[length / 2];
        to[length - 1] = data[length - 1];
    }
}

lxb_inline void
lxb_url_str_null(lexbor_str_t *str)
{
    str->data = NULL;
    str->length = 0;
}

lxb_inline void
lxb_url_room_init(lxb_url_room_t *room, lxb_url_t *url)
{
    room->url = url;
    room->data = NULL;
    room->end = NULL;
    room->last = NULL;
    room->str = NULL;
}

static lxb_url_t *
lxb_url_room_create(lxb_url_room_t *room, lexbor_mraw_t *mraw, size_t length)
{
    size_t size, url_size;
    lxb_url_t *url;

    size = LXB_URL_ROOM_SIZE + length + lexbor_mraw_meta_size();
    size += LXB_URL_ROOM_STEP - 1;
    size -= size % LXB_URL_ROOM_STEP + lexbor_mraw_meta_size();

    url_size = lexbor_mem_align(sizeof(lxb_url_t));

    if (mraw->cache->tree_length == 0) {
        size += url_size + lexbor_mraw_meta_size();

        url = lexbor_mraw_alloc(mraw, size);
        if (url == NULL) {
            return NULL;
        }

        room->data = (lxb_char_t *) url + url_size + lexbor_mraw_meta_size();
        room->end = (lxb_char_t *) url + size;

        lexbor_mraw_data_size_set(url, url_size);
    }
    else {
        url = lexbor_mraw_alloc(mraw, url_size);
        if (url == NULL) {
            return NULL;
        }

        room->data = lexbor_mraw_alloc(mraw, size);
        if (room->data == NULL) {
            return lexbor_mraw_free_last(mraw, url);
        }

        room->end = room->data + lexbor_mraw_data_size(room->data);

        mraw->ref_count--;
    }

    room->url = url;
    room->last = NULL;
    room->str = NULL;

    memset(url, 0x00, sizeof(lxb_url_t));

    url->mraw = mraw;

    return url;
}

lxb_inline void
lxb_url_room_open(lxb_url_room_t *room, lexbor_str_t *str)
{
    if (str->data == NULL && room->data != NULL) {
        lexbor_mraw_data_size_set(room->data, room->end - room->data);
        room->url->mraw->ref_count++;

        str->data = room->data;
        str->length = 0;

        room->str = str;
    }
}

lxb_inline void
lxb_url_room_cut(lxb_url_room_t *room, lexbor_str_t *str)
{
    size_t size;
    lxb_char_t *next;

    if (room->str != str) {
        return;
    }

    size = lexbor_mem_align(str->length + 1);
    next = str->data + size + lexbor_mraw_meta_size();

    room->str = NULL;

    if (next < room->end) {
        lexbor_mraw_data_size_set(str->data, size);
        room->last = str->data;
        room->data = next;
    }
    else {
        room->data = NULL;
    }
}

lxb_inline void
lxb_url_room_leave(lxb_url_room_t *room)
{
    lexbor_mraw_t *mraw = room->url->mraw;

    if (room->last != NULL) {
        lexbor_mraw_data_size_set(room->last, room->end - room->last);
        return;
    }

    lexbor_mraw_data_size_set(room->data, room->end - room->data);
    mraw->ref_count++;

    (void) lexbor_mraw_free_last(mraw, room->data);
}

lxb_inline void
lxb_url_room_free(lxb_url_room_t *room)
{
    if (room->data != NULL && room->str == NULL) {
        lxb_url_room_leave(room);
    }
}

static size_t
lxb_url_strings(lxb_url_t *url, lexbor_str_t **strings)
{
    size_t length;

    length = 0;

    if (url->scheme.name.data != NULL) {
        strings[length++] = &url->scheme.name;
    }

    if (url->username.data != NULL) {
        strings[length++] = &url->username;
    }

    if (url->password.data != NULL) {
        strings[length++] = &url->password;
    }

    if ((url->host.type == LXB_URL_HOST_TYPE_DOMAIN
         || url->host.type == LXB_URL_HOST_TYPE_OPAQUE)
        && url->host.u.domain.data != NULL)
    {
        strings[length++] = &url->host.u.domain;
    }

    if (url->path.str.data != NULL) {
        strings[length++] = &url->path.str;
    }

    if (url->query.data != NULL) {
        strings[length++] = &url->query;
    }

    if (url->fragment.data != NULL) {
        strings[length++] = &url->fragment;
    }

    return length;
}

static lxb_char_t *
lxb_url_memory_before(lxb_url_t *url, const lxb_char_t *data)
{
    size_t i, length;
    lxb_char_t *prev;
    lexbor_str_t *strings[LXB_URL_STRINGS];

    length = lxb_url_strings(url, strings);

    for (i = 0; i < length; i++) {
        prev = strings[i]->data;

        if (prev + lexbor_mraw_data_size(prev) + lexbor_mraw_meta_size()
            == data)
        {
            return prev;
        }
    }

    return NULL;
}

static void
lxb_url_memory_release(lxb_url_t *url, lxb_char_t *data)
{
    size_t i, length;
    lxb_char_t *prev;
    lexbor_mraw_t *mraw;
    lexbor_str_t *str, *strings[LXB_URL_STRINGS];

    mraw = url->mraw;
    prev = lxb_url_memory_before(url, data);

    if (prev != NULL) {
        (void) lexbor_mraw_join(mraw, prev, data);
        return;
    }

    length = lxb_url_strings(url, strings);

    for (i = 0; i < length; i++) {
        str = strings[i];

        if (lexbor_mraw_join(mraw, data, str->data)) {
            memmove(data, str->data, str->length + 1);
            str->data = data;

            return;
        }
    }

    (void) lexbor_mraw_free_last(mraw, data);
}

static void
lxb_url_room_release(lxb_url_room_t *room, lxb_char_t *data)
{
    if (room->data == NULL || room->last != data) {
        lxb_url_memory_release(room->url, data);
        return;
    }

    room->data = data;
    room->last = lxb_url_memory_before(room->url, data);
    room->url->mraw->ref_count--;
}

static void
lxb_url_str_destroy(lxb_url_room_t *room, lexbor_str_t *str)
{
    lxb_char_t *data;

    data = str->data;
    lxb_url_str_null(str);

    if (data == NULL) {
        return;
    }

    if (room->str == str) {
        room->str = NULL;
        room->url->mraw->ref_count--;
        return;
    }

    lxb_url_room_release(room, data);
}

static lxb_status_t
lxb_url_str_reserve(lexbor_str_t *str, lexbor_mraw_t *mraw,
                    lxb_url_room_t *room, size_t length)
{
    size_t size;
    lxb_char_t *data, *old;

    if (room == NULL) {
        return lxb_url_str_init(str, mraw, length);
    }

    old = str->data;

    if (old == NULL) {
        str->length = 0;
    }
    else {
        if (length <= lexbor_str_size(str) - str->length) {
            old[str->length] = '\0';
            return LXB_STATUS_OK;
        }

        if (length > SIZE_MAX / 4 || str->length > SIZE_MAX / 4) {
            return LXB_STATUS_ERROR_OVERFLOW;
        }
    }

    size = str->length + length;

    if (old != NULL) {
        size += size / 2;
    }

    data = lexbor_mraw_alloc(mraw, size);
    if (data == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    if (old != NULL) {
        memcpy(data, old, str->length);
    }

    data[str->length] = '\0';
    str->data = data;

    if (room->str == str) {
        mraw->ref_count--;
        lxb_url_room_leave(room);

        room->data = data;
        room->end = data + lexbor_mraw_data_size(data);
        room->last = NULL;
    }
    else if (old != NULL) {
        lxb_url_room_release(room, old);
    }

    return LXB_STATUS_OK;
}

lxb_inline lxb_char_t *
lxb_url_str_begin(lexbor_str_t *str, lexbor_mraw_t *mraw, lxb_url_room_t *room,
                  size_t length)
{
    lxb_url_room_open(room, str);

    if (room->str != str
        || (size_t) (room->end - room->data) < str->length + length)
    {
        if (lxb_url_str_reserve(str, mraw, room, length) != LXB_STATUS_OK) {
            return NULL;
        }
    }

    return str->data + str->length;
}

lxb_inline void
lxb_url_str_end(lexbor_str_t *str, lxb_url_room_t *room, lxb_char_t *end)
{
    *end = '\0';
    str->length = end - str->data;

    lxb_url_room_cut(room, str);
}

static lxb_status_t
lxb_url_str_copy(const lexbor_str_t *src, lexbor_str_t *dst,
                 lexbor_mraw_t *dst_mraw, lxb_url_room_t *room)
{
    lxb_char_t *p;

    if (src->data == NULL) {
        lxb_url_str_destroy(room, dst);
        return LXB_STATUS_OK;
    }

    dst->length = 0;

    p = lxb_url_str_begin(dst, dst_mraw, room, src->length + 1);
    if (p == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    lxb_url_copy(p, src->data, src->length);

    lxb_url_str_end(dst, room, p + src->length);

    return LXB_STATUS_OK;
}

lxb_inline bool
lxb_url_is_noncharacter(lxb_codepoint_t cp)
{
    return (cp >= 0xFDD0 && cp <= 0xFDEF)
           || ((cp & 0xFFFE) == 0xFFFE && cp <= 0x10FFFF);
}

lxb_inline bool
lxb_url_is_url_codepoint(lxb_codepoint_t cp)
{
    if (cp >= 0x00A0 && cp <= 0x1FFFFF) {
        /* Leading and trailing surrogate. */
        if ((cp >= 0xD800 && cp <= 0xDFFF)) {
            return false;
        }

        return !(cp > 0x10FFFF || lxb_url_is_noncharacter(cp));
    }

    return lxb_url_codepoint_alphanumeric[(lxb_char_t) cp] != 0xFF;
}

static lxb_codepoint_t
lxb_url_decode_utf_8_error(const lxb_char_t **data, const lxb_char_t *end)
{
    size_t need;
    lxb_char_t c, lower, upper;
    lxb_codepoint_t cp;
    const lxb_char_t *p;

    p = *data;
    c = *p++;

    lower = 0x80;
    upper = 0xBF;

    if (c >= 0xC2 && c <= 0xDF) {
        need = 1;
        cp = c & 0x1F;
    }
    else if (c >= 0xE0 && c <= 0xEF) {
        if (c == 0xE0) {
            lower = 0xA0;
        }
        else if (c == 0xED) {
            upper = 0x9F;
        }

        need = 2;
        cp = c & 0x0F;
    }
    else if (c >= 0xF0 && c <= 0xF4) {
        if (c == 0xF0) {
            lower = 0x90;
        }
        else if (c == 0xF4) {
            upper = 0x8F;
        }

        need = 3;
        cp = c & 0x07;
    }
    else {
        *data = p;

        return LXB_ENCODING_DECODE_ERROR;
    }

    while (need != 0) {
        if (p >= end || *p < lower || *p > upper) {
            *data = p;

            return LXB_ENCODING_DECODE_ERROR;
        }

        cp = (cp << 6) | (*p++ & 0x3F);

        lower = 0x80;
        upper = 0xBF;
        need -= 1;
    }

    *data = p;

    return cp;
}

lxb_inline lxb_codepoint_t
lxb_url_decode_utf_8_seq(const lxb_char_t **data, const lxb_char_t *end)
{
    lxb_codepoint_t cp;
    const lxb_char_t *p = *data;

    if (p[0] < 0xE0) {
        if (p[0] >= 0xC2 && end - p >= 2 && (p[1] & 0xC0) == 0x80) {
            *data = p + 2;

            return ((lxb_codepoint_t) (p[0] & 0x1F) << 6) | (p[1] & 0x3F);
        }
    }
    else if (p[0] < 0xF0) {
        if (end - p >= 3
            && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80)
        {
            cp = ((lxb_codepoint_t) (p[0] & 0x0F) << 12)
                 | ((lxb_codepoint_t) (p[1] & 0x3F) << 6) | (p[2] & 0x3F);

            if (cp >= 0x0800 && (cp < 0xD800 || cp > 0xDFFF)) {
                *data = p + 3;

                return cp;
            }
        }
    }
    else if (p[0] < 0xF5) {
        if (end - p >= 4 && (p[1] & 0xC0) == 0x80
            && (p[2] & 0xC0) == 0x80 && (p[3] & 0xC0) == 0x80)
        {
            cp = ((lxb_codepoint_t) (p[0] & 0x07) << 18)
                 | ((lxb_codepoint_t) (p[1] & 0x3F) << 12)
                 | ((lxb_codepoint_t) (p[2] & 0x3F) << 6) | (p[3] & 0x3F);

            if (cp >= 0x10000 && cp <= LXB_ENCODING_MAX_CODEPOINT) {
                *data = p + 4;

                return cp;
            }
        }
    }

    return lxb_url_decode_utf_8_error(data, end);
}

lxb_inline lxb_codepoint_t
lxb_url_decode_utf_8(const lxb_char_t **data, const lxb_char_t *end)
{
    if (**data < 0x80) {
        return *(*data)++;
    }

    return lxb_url_decode_utf_8_seq(data, end);
}

#if defined(LEXBOR_SIMD)

lxb_inline bool
lxb_url_simd_has_control(const lxb_char_t *p, const lxb_char_t *end)
{
    lexbor_simd_t v;

    if (end - p < LEXBOR_SIMD_SIZE) {
        v = lexbor_simd_load_part(p, end - p);

        return lexbor_simd_mask(lexbor_simd_range(v, 0x01, 0x0D)) != 0;
    }

    v = lexbor_simd_load(end - LEXBOR_SIMD_SIZE);

    while (end - p > LEXBOR_SIMD_SIZE) {
        v = lexbor_simd_min(v, lexbor_simd_load(p));
        p += LEXBOR_SIMD_SIZE;
    }

    return lexbor_simd_mask(lexbor_simd_range(v, 0x00, 0x0D)) != 0;
}

lxb_inline lexbor_simd_t
lxb_url_simd_load(const lxb_char_t *data, const lxb_char_t *p,
                  const lxb_char_t *end)
{
    if (end - p >= LEXBOR_SIMD_SIZE) {
        return lexbor_simd_load(p);
    }

    if (end - data >= LEXBOR_SIMD_SIZE) {
        return lexbor_simd_load_tail(p, end);
    }

    return lexbor_simd_load_part(p, end - p);
}

lxb_inline uint64_t
lxb_url_simd_eq(lexbor_simd_t v, lxb_char_t c)
{
    return lexbor_simd_mask(lexbor_simd_eq(v, c));
}

lxb_inline lexbor_simd_t
lxb_url_simd_unit_stop(lexbor_simd_t v)
{
#if defined(LEXBOR_SIMD_NEON)
    static const lxb_char_t low[16] =
    {
        0x13, 0x01, 0x03, 0x03, 0x01, 0x03, 0x01, 0x01,
        0x01, 0x01, 0x01, 0x29, 0x2d, 0x29, 0x0d, 0x25
    };

    static const lxb_char_t high[16] =
    {
        0x01, 0x01, 0x02, 0x04, 0x00, 0x08, 0x10, 0x20,
        0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01
    };

    return lexbor_simd_class(v, low, high);
#else
    lexbor_simd_t stop;

    stop = lexbor_simd_range(v, 0x7F, 0x20);
    stop = lexbor_simd_or(stop, lexbor_simd_range(v, 0x22, 0x23));
    stop = lexbor_simd_or(stop, lexbor_simd_eq(v, '%'));
    stop = lexbor_simd_or(stop, lexbor_simd_eq(v, '<'));
    stop = lexbor_simd_or(stop, lexbor_simd_range(v, '>', '?'));
    stop = lexbor_simd_or(stop, lexbor_simd_range(v, '[', '^'));
    stop = lexbor_simd_or(stop, lexbor_simd_eq(v, '`'));

    return lexbor_simd_or(stop, lexbor_simd_range(v, '{', '}'));
#endif
}

lxb_inline uint64_t
lxb_url_simd_host_stop(lexbor_simd_t v, lexbor_simd_t lower, uint64_t allowed)
{
    lexbor_simd_t set;

#if defined(LEXBOR_SIMD_NEON)
    static const lxb_char_t low[16] =
    {
        0x0b, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
        0x03, 0x03, 0x07, 0x17, 0x17, 0x15, 0x15, 0x17
    };

    static const lxb_char_t high[16] =
    {
        0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x08, 0x10,
        0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01
    };

    set = lexbor_simd_class(v, low, high);

    return lexbor_simd_mask(set) & ~allowed;
#else
    set = lexbor_simd_or(lexbor_simd_range(lower, 'a', 'z'),
                         lexbor_simd_range(v, '0', '9'));

    return (lexbor_simd_mask(set) | allowed) ^ LEXBOR_SIMD_ONES;
#endif
}

lxb_inline uint64_t
lxb_url_simd_percent(lexbor_simd_t v, uint64_t percent, uint64_t stop)
{
    uint64_t hex;
    lexbor_simd_t digit, alpha;

    digit = lexbor_simd_range(v, '0', '9');
    alpha = lexbor_simd_range(lexbor_simd_or(v, lexbor_simd_set(0x20)),
                              'a', 'f');

    hex = lexbor_simd_mask(lexbor_simd_or(digit, alpha));
    hex = (hex >> LEXBOR_SIMD_STEP) & (hex >> (2 * LEXBOR_SIMD_STEP));

    return stop & ~(percent & hex);
}

lxb_inline bool
lxb_url_simd_percent_cut(const lxb_char_t *p, const lxb_char_t *end,
                         unsigned index)
{
    return index >= LEXBOR_SIMD_SIZE - 2 && p < end && *p == '%';
}

lxb_inline const lxb_char_t *
lxb_url_host_run(const lxb_char_t *data, const lxb_char_t *p,
                 const lxb_char_t *end, lxb_char_t *d, bool *valid, bool *ace)
{
    unsigned index;
    uint64_t stop, dot, minus, under, start, before, wrong, four;
    uint64_t start_prev, minus_prev, third_prev;
    lexbor_simd_t v, lower;

    wrong = 0;
    four = 0;
    start_prev = 1;
    minus_prev = 0;
    third_prev = 0;

    while (true) {
        v = lxb_url_simd_load(data, p, end);

        lower = lexbor_simd_and(lexbor_simd_range(v, 'A', 'Z'),
                                lexbor_simd_set(0x20));
        lower = lexbor_simd_or(v, lower);
        lexbor_simd_store(d, lower);

        dot = lxb_url_simd_eq(v, '.');
        minus = lxb_url_simd_eq(v, '-');
        under = lxb_url_simd_eq(v, '_');
        stop = lxb_url_simd_host_stop(v, lower, dot | minus | under);

        before = lexbor_simd_before(stop);
        start = (dot << LEXBOR_SIMD_STEP) | start_prev;
        minus_prev |= minus << LEXBOR_SIMD_STEP;

        wrong |= ((start & (dot | minus)) | (dot & minus_prev) | under)
                 & before;
        four |= minus & minus_prev
                & ((start << (3 * LEXBOR_SIMD_STEP)) | third_prev) & before;

        if (stop != 0) {
            break;
        }

        start_prev = dot >> (15 * LEXBOR_SIMD_STEP);
        minus_prev = minus >> (15 * LEXBOR_SIMD_STEP);
        third_prev = (start & LEXBOR_SIMD_ONES) >> (13 * LEXBOR_SIMD_STEP);

        p += LEXBOR_SIMD_SIZE;
        d += LEXBOR_SIMD_SIZE;
    }

    index = lexbor_simd_first(stop);
    stop &= 0 - stop;

    *valid = wrong == 0 && ((start | minus_prev) & stop) == 0;
    *ace = four != 0;

    return p + index;
}

lxb_inline const lxb_char_t *
lxb_url_path_run(const lxb_char_t *data, const lxb_char_t *p,
                 const lxb_char_t *end, lxb_char_t **dst, size_t *count,
                 bool begin)
{
    size_t slashes;
    unsigned index;
    uint64_t stop, slash, start, percent, dot;
    lxb_char_t *d;
    lexbor_simd_t v;

    d = *dst;
    start = begin;
    slashes = 0;

    while (true) {
        v = lxb_url_simd_load(data, p, end);
        lexbor_simd_store(d, v);

        slash = lxb_url_simd_eq(v, '/');
        start |= slash << LEXBOR_SIMD_STEP;

        stop = lexbor_simd_mask(lxb_url_simd_unit_stop(v))
               | (start & lxb_url_simd_eq(v, '.'));

        if (stop != 0) {
            percent = lxb_url_simd_eq(v, '%');

            if (percent != 0) {
                dot = lxb_url_simd_eq(v, '2') >> LEXBOR_SIMD_STEP;
                dot &= (lxb_url_simd_eq(v, 'e') | lxb_url_simd_eq(v, 'E'))
                       >> (2 * LEXBOR_SIMD_STEP);

                stop = lxb_url_simd_percent(v, percent, stop)
                       | (percent & start & dot);
            }

            if (stop != 0) {
                index = lexbor_simd_first(stop);

                p += index;
                d += index;
                slashes += lexbor_simd_count(slash
                                             & lexbor_simd_before(stop));

                if (!lxb_url_simd_percent_cut(p, end, index)) {
                    break;
                }

                start = d[-1] == '/';
                continue;
            }
        }

        start = slash >> (15 * LEXBOR_SIMD_STEP);
        slashes += lexbor_simd_count(slash);

        p += LEXBOR_SIMD_SIZE;
        d += LEXBOR_SIMD_SIZE;
    }

    *dst = d;
    *count += slashes;

    return p;
}

lxb_inline const lxb_char_t *
lxb_url_units_run(const lxb_char_t *data, const lxb_char_t *p,
                  const lxb_char_t *end, lxb_char_t **dst,
                  lxb_url_map_type_t enmap)
{
    unsigned index;
    uint64_t stop, percent;
    lxb_char_t *d;
    lexbor_simd_t v, vstop;

    d = *dst;

    while (true) {
        v = lxb_url_simd_load(data, p, end);
        lexbor_simd_store(d, v);

        vstop = lxb_url_simd_unit_stop(v);

        if (enmap != LXB_URL_MAP_C0) {
            vstop = lexbor_simd_and(vstop,
                                    lexbor_simd_not(lexbor_simd_eq(v, '?')));
        }

        if (enmap == LXB_URL_MAP_SPECIAL_QUERY) {
            vstop = lexbor_simd_or(vstop, lexbor_simd_eq(v, '\''));
        }

        stop = lexbor_simd_mask(vstop);

        if (stop != 0) {
            percent = lxb_url_simd_eq(v, '%');

            if (percent != 0) {
                stop = lxb_url_simd_percent(v, percent, stop);
            }

            if (stop != 0) {
                index = lexbor_simd_first(stop);

                p += index;
                d += index;

                if (!lxb_url_simd_percent_cut(p, end, index)) {
                    break;
                }

                continue;
            }
        }

        p += LEXBOR_SIMD_SIZE;
        d += LEXBOR_SIMD_SIZE;
    }

    *dst = d;

    return p;
}

#else

lxb_inline bool
lxb_url_is_percent_encoded(const lxb_char_t *p, const lxb_char_t *end)
{
    return end - p >= 3 && lexbor_str_res_map_hex[p[1]] != 0xff
           && lexbor_str_res_map_hex[p[2]] != 0xff;
}

lxb_inline const lxb_char_t *
lxb_url_host_run(const lxb_char_t *data, const lxb_char_t *p,
                 const lxb_char_t *end, lxb_char_t *d, bool *valid, bool *ace)
{
    size_t length;
    lxb_char_t c, *label;

    label = d;
    *valid = true;
    *ace = false;

    while (true) {
        while (p < end && (c = lxb_url_map_domain_ldh[*p]) != 0x00) {
            *d++ = c;
            p += 1;
        }

        if (p < end && *p == '_') {
            *d++ = *p++;
            *valid = false;
            continue;
        }

        length = d - label;

        if (length == 0 || label[0] == '-' || d[-1] == '-') {
            *valid = false;
        }

        if (length > 3 && label[2] == '-' && label[3] == '-') {
            *ace = true;
        }

        if (p >= end || *p != '.') {
            return p;
        }

        *d++ = *p++;
        label = d;
    }
}

lxb_inline const lxb_char_t *
lxb_url_path_run(const lxb_char_t *data, const lxb_char_t *p,
                 const lxb_char_t *end, lxb_char_t **dst, size_t *count,
                 bool begin)
{
    lxb_char_t c, *d;

    d = *dst;

    while (p < end) {
        c = *p;

        if (lxb_url_map_scan[c] & LXB_URL_SCAN_PATH) {
            if (c == '/') {
                *count += 1;
            }
            else if (c == '%') {
                if (!lxb_url_is_percent_encoded(p, end)
                    || (d[-1] == '/' && p[1] == '2'
                        && (p[2] == 'e' || p[2] == 'E')))
                {
                    break;
                }
            }
            else if (c != '.' || d[-1] == '/') {
                break;
            }
        }

        *d++ = c;
        p += 1;
    }

    *dst = d;

    return p;
}

lxb_inline const lxb_char_t *
lxb_url_units_run(const lxb_char_t *data, const lxb_char_t *p,
                  const lxb_char_t *end, lxb_char_t **dst,
                  lxb_url_map_type_t enmap)
{
    lxb_char_t c, *d;
    lxb_url_scan_t scan;

    d = *dst;
    scan = (enmap == LXB_URL_MAP_C0) ? LXB_URL_SCAN_OPAQUE_PATH
                                     : LXB_URL_SCAN_QUERY;

    while (p < end) {
        c = *p;

        if ((lxb_url_map_scan[c] & scan)
            && (c != '%' || !lxb_url_is_percent_encoded(p, end)))
        {
            break;
        }

        *d++ = c;
        p += 1;
    }

    *dst = d;

    return p;
}

#endif /* LEXBOR_SIMD */

lxb_inline bool
lxb_url_is_ascii_unit(const lxb_char_t *p, const lxb_char_t *end,
                      lxb_url_map_type_t enmap)
{
    if (*p == '%') {
        return end - p >= 3 && lexbor_str_res_map_hex[p[1]] != 0xff
               && lexbor_str_res_map_hex[p[2]] != 0xff;
    }

    return lxb_url_codepoint_alphanumeric[*p] != 0xff
           && (*p != '?' || enmap != LXB_URL_MAP_PATH);
}

static const lxb_char_t *
lxb_url_unit_append(lxb_url_parser_t *parser, const lxb_char_t *p,
                    const lxb_char_t *end, lexbor_str_t *str,
                    lexbor_mraw_t *mraw, lxb_url_room_t *room,
                    lxb_char_t **dst, lxb_url_map_type_t enmap)
{
    bool valid;
    size_t size;
    lxb_char_t c, *d;
    lxb_status_t status;
    lxb_codepoint_t cp;
    const lxb_char_t *next, *seq, *seq_end;

    c = *p;
    seq = p;
    next = p + 1;

    if (c >= 0x80) {
        next = p;
        cp = lxb_url_decode_utf_8_seq(&next, end);
        seq_end = next;

        if (cp == LXB_ENCODING_DECODE_ERROR) {
            valid = true;
            seq = lxb_url_replacement;
            seq_end = seq + sizeof(lxb_url_replacement);
        }
        else {
            valid = lxb_url_is_url_codepoint(cp);
        }
    }
    else {
        seq_end = next;
        valid = lxb_url_is_ascii_unit(p, end, enmap);
    }

    if (!valid) {
        status = lxb_url_log_append(parser, p,
                                    LXB_URL_ERROR_TYPE_INVALID_URL_UNIT);
        if (status != LXB_STATUS_OK) {
            return NULL;
        }
    }

    d = *dst;
    size = (seq_end - seq) * 3 + (end - next) + LXB_URL_STR_RESERVE;

    if (size > lexbor_str_size(str) - (d - str->data)) {
        str->length = d - str->data;

        status = lxb_url_str_reserve(str, mraw, room, size);
        if (status != LXB_STATUS_OK) {
            return NULL;
        }

        d = str->data + str->length;
    }

    while (seq < seq_end) {
        d = lxb_url_percent_encode_byte(d, *seq++, lxb_url_map, enmap, false);
    }

    *dst = d;

    return next;
}

static const lxb_char_t *
lxb_url_units_rest(lxb_url_parser_t *parser, const lxb_char_t *data,
                   const lxb_char_t *p, const lxb_char_t *end,
                   lexbor_str_t *str, lexbor_mraw_t *mraw,
                   lxb_url_room_t *room, lxb_char_t **dst,
                   lxb_url_map_type_t enmap, lxb_url_scan_t scan,
                   lxb_url_scan_t until)
{
    size_t size;
    lxb_char_t *d;
    lxb_status_t status;

    d = *dst;
    size = lexbor_str_size(str);

    do {
        do {
            if (*p < 0x80 && size - (d - str->data)
                             >= (size_t) (end - p) + 2 + LXB_URL_STR_RESERVE)
            {
                if (!lxb_url_is_ascii_unit(p, end, enmap)) {
                    status = lxb_url_log_append(parser, p,
                                           LXB_URL_ERROR_TYPE_INVALID_URL_UNIT);
                    if (status != LXB_STATUS_OK) {
                        return NULL;
                    }
                }

                d = lxb_url_percent_encode_byte(d, *p++, lxb_url_map, enmap,
                                                false);
                continue;
            }

            p = lxb_url_unit_append(parser, p, end, str, mraw, room, &d,
                                    enmap);
            if (p == NULL) {
                return NULL;
            }

            size = lexbor_str_size(str);
        }
        while (p < end && (lxb_url_map_scan[*p] & (scan | until)) == scan);

        p = lxb_url_units_run(data, p, end, &d, enmap);
    }
    while (p < end && (lxb_url_map_scan[*p] & until) == 0);

    *dst = d;

    return p;
}

lxb_inline const lxb_char_t *
lxb_url_units_append(lxb_url_parser_t *parser, const lxb_char_t *data,
                     const lxb_char_t *p, const lxb_char_t *end,
                     lexbor_str_t *str, lexbor_mraw_t *mraw,
                     lxb_url_room_t *room, lxb_url_map_type_t enmap,
                     lxb_url_scan_t scan, lxb_url_scan_t until)
{
    lxb_char_t *d;

    d = lxb_url_str_begin(str, mraw, room, (end - p) + LXB_URL_STR_RESERVE);
    if (d == NULL) {
        return NULL;
    }

    p = lxb_url_units_run(data, p, end, &d, enmap);

    if (p < end && (lxb_url_map_scan[*p] & until) == 0) {
        p = lxb_url_units_rest(parser, data, p, end, str, mraw, room, &d, enmap,
                               scan, until);
        if (p == NULL) {
            return NULL;
        }
    }

    /* Encode only the space immediately before a query or fragment. */
    if (enmap == LXB_URL_MAP_C0 && p < end && p[-1] == ' ') {
        memcpy(d - 1, "%20", 3);
        d += 2;
    }

    lxb_url_str_end(str, room, d);

    return p;
}

lxb_inline const lxb_char_t *
lxb_url_scan_plain(const lxb_char_t *p, const lxb_char_t *end,
                   lxb_url_scan_t scan)
{
    while (p < end && (lxb_url_map_scan[*p] & scan) == 0) {
        p += 1;
    }

    return p;
}

static const lxb_char_t *
lxb_url_scan_units(lxb_url_parser_t *parser, const lxb_char_t *p,
                   const lxb_char_t *end, lxb_url_scan_t scan,
                   lxb_url_scan_t until, bool *well_formed)
{
    bool wf, valid;
    lxb_char_t c;
    lxb_status_t status;
    lxb_codepoint_t cp;
    const lxb_char_t *next;

    wf = true;

    while (true) {
        p = lxb_url_scan_plain(p, end, scan);

        if (p >= end || (lxb_url_map_scan[*p] & until)) {
            break;
        }

        c = *p;
        next = p + 1;

        if (c >= 0x80) {
            next = p;
            cp = lxb_url_decode_utf_8_seq(&next, end);

            if (cp == LXB_ENCODING_DECODE_ERROR) {
                wf = false;
                valid = true;
            }
            else {
                valid = lxb_url_is_url_codepoint(cp);
            }
        }
        else {
            if (c == '%') {
                valid = end - next >= 2
                        && lexbor_str_res_map_hex[next[0]] != 0xff
                        && lexbor_str_res_map_hex[next[1]] != 0xff;
            }
            else {
                valid = lxb_url_codepoint_alphanumeric[c] != 0xff;
            }
        }

        if (!valid) {
            status = lxb_url_log_append(parser, p,
                                        LXB_URL_ERROR_TYPE_INVALID_URL_UNIT);
            if (status != LXB_STATUS_OK) {
                return NULL;
            }
        }

        p = next;
    }

    *well_formed = wf;

    return p;
}

bool
lxb_url_is_special(const lxb_url_t *url)
{
    return url->scheme.type != LXB_URL_SCHEMEL_TYPE__UNKNOWN;
}

lxb_inline const lxb_url_scheme_data_t *
lxb_url_scheme_by_type(lxb_url_scheme_type_t type)
{
    return &lxb_url_scheme_res[type];
}

lxb_inline bool
lxb_url_scheme_is_special(const lxb_url_scheme_data_t *scheme)
{
    return scheme->type != LXB_URL_SCHEMEL_TYPE__UNKNOWN;
}

lxb_inline bool
lxb_url_scheme_is_equal(const lxb_url_scheme_t *first,
                        const lxb_url_scheme_t *second)
{
    if (first->type != second->type) {
        return false;
    }

    if (first->type == LXB_URL_SCHEMEL_TYPE__UNKNOWN) {
        if (first->name.length != second->name.length) {
            return false;
        }

        return memcmp(first->name.data, second->name.data,
                      first->name.length) == 0;
    }

    return true;
}

lxb_inline bool
lxb_url_scheme_equal_port(lxb_url_scheme_type_t type, uint16_t port)
{
    return lxb_url_scheme_res[type].port == port;
}

static lxb_status_t
lxb_url_scheme_copy(const lxb_url_scheme_t *src, lxb_url_scheme_t *dst,
                    lexbor_mraw_t *dst_mraw, lxb_url_room_t *room)
{
    dst->type = src->type;

    return lxb_url_str_copy(&src->name, &dst->name, dst_mraw, room);
}

static lxb_status_t
lxb_url_scheme_copy_special(const lxb_url_scheme_data_t *src,
                            lxb_url_scheme_t *dst, lexbor_mraw_t *dst_mraw,
                            lxb_url_room_t *room)
{
    dst->type = src->type;

    return lxb_url_str_copy(&src->name, &dst->name, dst_mraw, room);
}

static void
lxb_url_path_clear(lxb_url_room_t *room, lxb_url_path_t *path)
{
    if (path->str.data == NULL) {
        return;
    }

    lxb_url_str_destroy(room, &path->str);

    path->length = 0;
    path->opaque = false;
}

void
lxb_url_path_set_null(lxb_url_t *url)
{
    lxb_url_room_t room;

    lxb_url_room_init(&room, url);
    lxb_url_path_clear(&room, &url->path);
}

static lxb_status_t
lxb_url_path_copy(const lxb_url_t *src, lxb_url_t *dst, lxb_url_room_t *room)
{
    lexbor_str_t *to;
    const lexbor_str_t *str;

    lxb_url_str_destroy(room, &dst->path.str);

    dst->path.length = 0;
    dst->path.opaque = src->path.opaque;

    if (src->path.str.data == NULL) {
        return LXB_STATUS_OK;
    }

    dst->path.length = src->path.length;

    str = &src->path.str;
    to = &dst->path.str;

    if (lxb_url_str_begin(to, dst->mraw, room, str->length + 1) == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    /* +1 == '\0' */
    memcpy(to->data, str->data, str->length + 1);

    to->length = str->length;

    return LXB_STATUS_OK;
}

static void
lxb_url_path_shorten(lxb_url_t *url)
{
    lexbor_str_t *str;
    lxb_char_t *p, *begin;

    str = &url->path.str;

    if (url->scheme.type == LXB_URL_SCHEMEL_TYPE_FILE
        && url->path.length == 1
        && lxb_url_normalized_windows_drive_letter(&str->data[1],
                                                   &str->data[str->length]))
    {
        return;
    }

    if (url->path.length == 0 || str->data == NULL) {
        return;
    }

    url->path.length -= 1;

    begin = str->data;
    p = begin + str->length;

    while (p > begin) {
        p -= 1;

        if (*p == '/') {
            *p = '\0';
            break;
        }
    }

    str->length = p - begin;
}

static lxb_status_t
lxb_url_path_append(lxb_url_t *url, lxb_url_room_t *room,
                    const lxb_char_t *data, size_t length)
{
    lxb_char_t *p;
    lexbor_str_t *str;

    str = &url->path.str;

    p = lxb_url_str_begin(str, url->mraw, room, length + 1);
    if (p == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    memcpy(p, data, length);

    p[length] = '\0';
    str->length += length;

    return LXB_STATUS_OK;
}

lxb_inline lxb_status_t
lxb_url_query_copy(const lexbor_str_t *src, lexbor_str_t *dst,
                   lexbor_mraw_t *dst_mraw, lxb_url_room_t *room)
{
    return lxb_url_str_copy(src, dst, dst_mraw, room);
}

lxb_inline lxb_status_t
lxb_url_username_copy(const lexbor_str_t *src, lexbor_str_t *dst,
                      lexbor_mraw_t *dst_mraw, lxb_url_room_t *room)
{
    return lxb_url_str_copy(src, dst, dst_mraw, room);
}

lxb_inline lxb_status_t
lxb_url_password_copy(const lexbor_str_t *src, lexbor_str_t *dst,
                      lexbor_mraw_t *dst_mraw, lxb_url_room_t *room)
{
    return lxb_url_str_copy(src, dst, dst_mraw, room);
}

static lxb_status_t
lxb_url_host_copy(const lxb_url_host_t *src, lxb_url_host_t *dst,
                  lexbor_mraw_t *dst_mraw, lxb_url_room_t *room)
{
    if (dst->type != LXB_URL_HOST_TYPE__UNDEF) {
        if (src->type == LXB_URL_HOST_TYPE__UNDEF) {
            if (dst->type <= LXB_URL_HOST_TYPE_OPAQUE) {
                lxb_url_str_destroy(room, &dst->u.domain);
            }

            dst->type = LXB_URL_HOST_TYPE__UNDEF;

            return LXB_STATUS_OK;
        }

        if (dst->type <= LXB_URL_HOST_TYPE_OPAQUE) {
            if (src->type <= LXB_URL_HOST_TYPE_OPAQUE) {
                dst->type = src->type;

                return lxb_url_str_copy(&src->u.domain, &dst->u.domain,
                                        dst_mraw, room);
            }

            lxb_url_str_destroy(room, &dst->u.domain);
        }
    }

    dst->type = src->type;

    if (src->type == LXB_URL_HOST_TYPE__UNDEF
        || src->type == LXB_URL_HOST_TYPE_EMPTY)
    {
        return LXB_STATUS_OK;
    }

    if (src->type <= LXB_URL_HOST_TYPE_OPAQUE) {
        return lxb_url_str_copy(&src->u.domain, &dst->u.domain,
                                dst_mraw, room);
    }

    if (src->type == LXB_URL_HOST_TYPE_IPV6) {
        memcpy(dst->u.ipv6, src->u.ipv6, sizeof(src->u.ipv6));
    }
    else {
        dst->u.ipv4 = src->u.ipv4;
    }

    return LXB_STATUS_OK;
}

lxb_inline void
lxb_url_host_destroy(lxb_url_host_t *host, lexbor_mraw_t *mraw)
{
    if (host->type != LXB_URL_HOST_TYPE__UNDEF) {
        if (host->type <= LXB_URL_HOST_TYPE_OPAQUE) {
            (void) lexbor_str_destroy(&host->u.domain, mraw, false);
        }
    }
}

void
lxb_url_host_set_empty(lxb_url_host_t *host, lexbor_mraw_t *mraw)
{
    lxb_url_host_destroy(host, mraw);

    host->type = LXB_URL_HOST_TYPE_EMPTY;
}

static void
lxb_url_host_clear(lxb_url_room_t *room, lxb_url_host_t *host)
{
    if (host->type == LXB_URL_HOST_TYPE_DOMAIN
        || host->type == LXB_URL_HOST_TYPE_OPAQUE)
    {
        lxb_url_str_destroy(room, &host->u.domain);
    }

    host->type = LXB_URL_HOST_TYPE_EMPTY;
}

lxb_inline bool
lxb_url_host_is_empty(const lxb_url_host_t *host)
{
    if (host->type == LXB_URL_HOST_TYPE_EMPTY) {
        return true;
    }

    if (host->type == LXB_URL_HOST_TYPE_DOMAIN) {
        return host->u.domain.length == 0;
    }

    if (host->type == LXB_URL_HOST_TYPE_OPAQUE) {
        return host->u.opaque.length == 0;
    }

    return false;
}

static bool
lxb_url_host_eq(lxb_url_host_t *host, const lxb_char_t *data, size_t length)
{
    lexbor_str_t *str;

    if (host->type != LXB_URL_HOST_TYPE__UNDEF) {
        if (host->type <= LXB_URL_HOST_TYPE_OPAQUE) {
            str = &host->u.domain;

            return str->length == length
                   && memcmp(data, str->data, length) == 0;
        }
    }

    return false;
}

lxb_inline void
lxb_url_port_set(lxb_url_t *url, uint16_t port)
{
    url->port = port;
    url->has_port = true;
}

void
lxb_url_query_set_null(lxb_url_t *url)
{
    lxb_url_room_t room;

    lxb_url_room_init(&room, url);
    lxb_url_str_destroy(&room, &url->query);
}

void
lxb_url_fragment_set_null(lxb_url_t *url)
{
    lxb_url_room_t room;

    lxb_url_room_init(&room, url);
    lxb_url_str_destroy(&room, &url->fragment);
}

lxb_inline bool
lxb_url_includes_credentials(const lxb_url_t *url)
{
    return url->username.length != 0 || url->password.length != 0;
}

lxb_inline void
lxb_url_encoding_init(const lxb_encoding_data_t *encoding,
                      lxb_encoding_encode_t *encode)
{
    (void) lxb_encoding_encode_init_single(encode, encoding);
}

/*
 * https://encoding.spec.whatwg.org/#get-an-output-encoding
 */
lxb_inline lxb_encoding_t
lxb_url_output_encoding(lxb_encoding_t encoding)
{
    switch (encoding) {
        case LXB_ENCODING_DEFAULT:
        case LXB_ENCODING_AUTO:
        case LXB_ENCODING_UNDEFINED:
        case LXB_ENCODING_REPLACEMENT:
        case LXB_ENCODING_UTF_16BE:
        case LXB_ENCODING_UTF_16LE:
            return LXB_ENCODING_UTF_8;

        default:
            return encoding;
    }
}

lxb_inline const lxb_char_t *
lxb_url_find_tab_newline(const lxb_char_t *p, const lxb_char_t *end)
{
    size_t bytes, matches;
    lxb_char_t c;

#if defined(LEXBOR_SIMD)
    if (!lxb_url_simd_has_control(p, end)) {
        return end;
    }
#endif

    if (LEXBOR_SWAR_IS_LITTLE_ENDIAN) {
        while (p + sizeof(size_t) <= end) {
            memcpy(&bytes, p, sizeof(size_t));

            matches = (bytes - LEXBOR_SWAR_REPEAT(0x0e)) & ~bytes
                      & LEXBOR_SWAR_REPEAT(0x80);

            if (matches != 0) {
                p += ((((matches - 1) & LEXBOR_SWAR_ONES) * LEXBOR_SWAR_ONES)
                      >> (sizeof(size_t) * 8 - 8)) - 1;
                c = *p;

                if (c == '\n' || c == '\r' || c == '\t') {
                    return p;
                }

                p += 1;
                continue;
            }

            p += sizeof(size_t);
        }
    }

    while (p < end) {
        c = *p;

        if (c == '\n' || c == '\r' || c == '\t') {
            return p;
        }

        p += 1;
    }

    return end;
}

lxb_inline bool
lxb_url_is_ipv4_last(lxb_char_t c)
{
    return lexbor_str_res_map_hex[c] != 0xff || c == 'x' || c == '.';
}

lxb_inline bool
lxb_url_host_is_end(const lxb_char_t *p, const lxb_char_t *end)
{
    if (p < end && *p == ':') {
        do {
            p += 1;
        }
        while (p < end && *p >= '0' && *p <= '9');
    }

    return p >= end || *p == '/' || *p == '?' || *p == '#' || *p == '\\';
}

lxb_inline bool
lxb_url_path_is_end(const lxb_char_t *p, const lxb_char_t *end, bool special,
                    bool bqs)
{
    return p >= end || *p == '/' || (*p == '\\' && special)
           || ((*p == '?' || *p == '#') && bqs);
}

static bool
lxb_url_start_windows_drive_letter(const lxb_char_t *data,
                                   const lxb_char_t *end)
{
    size_t length = end - data;

    if (length < 2) {
        return false;
    }

    if (!lxb_url_is_windows_letter(data[0])
        || (data[1] != ':' && data[1] != '|'))
    {
        return false;
    }

    if (length > 2 && !(   data[2] == '/' || data[2] == '\\'
                        || data[2] == '?' || data[2] == '#'))
    {
        return false;
    }

    return true;
}

static bool
lxb_url_windows_drive_letter(const lxb_char_t *data, const lxb_char_t *end)
{
    size_t length = end - data;

    if (length != 2) {
        return false;
    }

    return lxb_url_is_windows_letter(data[0])
           && (data[1] == ':' || data[1] == '|');
}

static bool
lxb_url_normalized_windows_drive_letter(const lxb_char_t *data,
                                        const lxb_char_t *end)
{
    size_t length = end - data;

    if (length != 2) {
        return false;
    }

    return lxb_url_is_windows_letter(data[0]) && data[1] == ':';
}

static bool
lxb_url_cannot_have_user_pass_port(lxb_url_t *url)
{
    return lxb_url_host_is_empty(&url->host)
    || url->host.type == LXB_URL_HOST_TYPE__UNDEF
    || url->scheme.type == LXB_URL_SCHEMEL_TYPE_FILE;
}

static const lxb_char_t *
lxb_url_path_dots(const lxb_char_t *p, const lxb_char_t *end, bool special,
                  bool bqs, unsigned *count)
{
    unsigned dots;

    dots = 0;

    while (p < end) {
        if (*p == '.') {
            p += 1;
        }
        else if (*p == '%' && end - p >= 3 && p[1] == '2'
                 && (p[2] == 'e' || p[2] == 'E'))
        {
            p += 3;
        }
        else {
            break;
        }

        dots += 1;
    }

    if (dots == 0 || dots > 2) {
        return NULL;
    }

    *count = dots;

    return lxb_url_path_is_end(p, end, special, bqs) ? p : NULL;
}

static const lxb_char_t *
lxb_url_path_rest(lxb_url_parser_t *parser, lxb_url_t *url,
                  const lxb_char_t *data, const lxb_char_t *p,
                  const lxb_char_t *end, lxb_url_room_t *room,
                  lxb_char_t **dst, size_t *segments, bool bqs)
{
    bool file, special;
    size_t count;
    unsigned dots;
    lxb_char_t c, *d;
    lexbor_str_t *str;
    lxb_status_t status;
    const lxb_char_t *next;

    d = *dst;
    str = &url->path.str;
    count = *segments;
    special = lxb_url_is_special(url);
    file = url->scheme.type == LXB_URL_SCHEMEL_TYPE_FILE;

    for (; p < end; p = lxb_url_path_run(data, p, end, &d, &count,
                                         d[-1] == '/')) {
        c = *p;

        if ((c == '?' || c == '#') && bqs) {
            break;
        }

        if (d[-1] == '/' && (c == '.' || c == '%')) {
            next = lxb_url_path_dots(p, end, special, bqs, &dots);

            if (next != NULL) {
                if (dots == 2 && count > 1
                    && !(file && count == 2
                         && lxb_url_normalized_windows_drive_letter(
                                                    str->data + 1, d - 1)))
                {
                    count -= 1;

                    do {
                        d -= 1;
                    }
                    while (d[-1] != '/');
                }

                p = next;

                if (p >= end || *p == '?' || *p == '#') {
                    continue;
                }

                if (*p == '\\') {
                    status = lxb_url_log_append(parser, p,
                                   LXB_URL_ERROR_TYPE_INVALID_REVERSE_SOLIDUS);
                    if (status != LXB_STATUS_OK) {
                        return NULL;
                    }
                }

                p += 1;
                continue;
            }
        }

        if (c == '.') {
            *d++ = c;
            p += 1;
            continue;
        }

        if (c == '\\' && special) {
            status = lxb_url_log_append(parser, p,
                                   LXB_URL_ERROR_TYPE_INVALID_REVERSE_SOLIDUS);
            if (status != LXB_STATUS_OK) {
                return NULL;
            }

            *d++ = '/';
            p += 1;
            count += 1;
            continue;
        }

        next = p;

        do {
            next = lxb_url_unit_append(parser, next, end, str, url->mraw, room,
                                       &d, LXB_URL_MAP_PATH);
            if (next == NULL) {
                return NULL;
            }
        }
        while (next < end && *next >= 0x80);

        if (c == '|' && file && count == 1 && d - str->data == 3
            && lxb_url_is_windows_letter(d[-2])
            && lxb_url_path_is_end(next, end, special, bqs))
        {
            d[-1] = ':';
        }

        p = next;
    }

    *dst = d;
    *segments = count;

    return p;
}

lxb_inline const lxb_char_t *
lxb_url_path_parse(lxb_url_parser_t *parser, lxb_url_t *url,
                   const lxb_char_t *data, const lxb_char_t *p,
                   const lxb_char_t *end, lxb_url_room_t *room, bool bqs)
{
    size_t count;
    lxb_char_t *d;
    lexbor_str_t *str;

    str = &url->path.str;

    /* +1 == '/' */
    d = lxb_url_str_begin(str, url->mraw, room,
                          (end - p) + 1 + LXB_URL_STR_RESERVE);
    if (d == NULL) {
        return NULL;
    }

    *d++ = '/';

    count = url->path.length + 1;
    p = lxb_url_path_run(data, p, end, &d, &count, true);

    if (p < end && ((*p != '?' && *p != '#') || !bqs)) {
        p = lxb_url_path_rest(parser, url, data, p, end, room, &d, &count, bqs);
        if (p == NULL) {
            return NULL;
        }
    }

    lxb_url_str_end(str, room, d);

    url->path.length = count;

    return p;
}

lxb_url_t *
lxb_url_parse(lxb_url_parser_t *parser, const lxb_url_t *base_url,
              const lxb_char_t *data, size_t length)
{
    (void) lxb_url_parse_full(parser, base_url, data, length,
                              LXB_ENCODING_AUTO);
    return parser->url;
}

lxb_status_t
lxb_url_parse_basic(lxb_url_parser_t *parser, lxb_url_t *url,
                    const lxb_url_t *base_url,
                    const lxb_char_t *data, size_t length,
                    lxb_url_state_t override_state, lxb_encoding_t encoding)
{
    lxb_status_t status;

    if (url == NULL && override_state == LXB_URL_STATE__UNDEF) {
        return lxb_url_parse_full(parser, base_url, data, length, encoding);
    }

    status = lxb_url_parse_basic_h(parser, url, base_url, data,
                                   length, override_state, encoding);
    if (status != LXB_STATUS_OK) {
        if (parser->url != url) {
            parser->url = lxb_url_destroy(parser->url);
        }

        return status;
    }

    return LXB_STATUS_OK;
}

lxb_inline lxb_char_t *
lxb_url_str_take(lexbor_str_t *str, lxb_char_t *data, lxb_char_t *end)
{
    size_t size;

    *end = '\0';

    str->data = data;
    str->length = end - data;

    size = lexbor_mem_align(str->length + 1);
    lexbor_mraw_data_size_set(data, size);

    return data + size + lexbor_mraw_meta_size();
}

static size_t
lxb_url_base_length(const lxb_url_t *base, const lxb_char_t *data,
                    size_t length)
{
    size_t size;
    lxb_char_t c;

    c = (length != 0) ? *data : '#';
    size = base->scheme.name.length;

    if (lxb_url_includes_credentials(base)) {
        size += base->username.length + base->password.length
                + 2 * LXB_URL_ROOM_STR_SIZE;
    }

    if (base->host.type == LXB_URL_HOST_TYPE_DOMAIN
        || base->host.type == LXB_URL_HOST_TYPE_OPAQUE)
    {
        size += base->host.u.domain.length;
    }

    if (c != '/' && c != '\\') {
        size += base->path.str.length;
    }

    if (c == '#') {
        size += base->query.length;
    }

    return size;
}

lxb_inline bool
lxb_url_ipv4_decimal(const lxb_char_t *p, const lxb_char_t *end,
                     uint32_t *ipv4)
{
    unsigned i;
    uint32_t num, addr;
    const lxb_char_t *begin;

    addr = 0;

    for (i = 0; i < 4; i++) {
        if (i != 0 && (p >= end || *p++ != '.')) {
            return false;
        }

        num = 0;
        begin = p;

        while (p < end && *p >= '0' && *p <= '9') {
            num = num * 10 + (*p++ - '0');

            if (num > 255 || (*begin == '0' && p - begin > 1)) {
                return false;
            }
        }

        if (p == begin) {
            return false;
        }

        addr = (addr << 8) | num;
    }

    if (p != end) {
        return false;
    }

    *ipv4 = addr;

    return true;
}

static bool
lxb_url_start_over(lxb_url_parser_t *parser, lxb_url_start_t *start,
                   lxb_char_t *begin, lxb_char_t *last, const lxb_char_t *p,
                   const lxb_char_t *end)
{
    start->room.data = begin;
    start->room.last = last;

    if (lxb_url_find_tab_newline(p, end) == end) {
        return false;
    }

    lxb_url_room_free(&start->room);

    start->url = NULL;
    parser->url = lxb_url_destroy(parser->url);

    return true;
}

lxb_inline lxb_status_t
lxb_url_parse_tail(lxb_url_parser_t *parser, lxb_url_t *url,
                   const lexbor_str_t *query, const lxb_char_t *data,
                   const lxb_char_t *p, const lxb_char_t *end,
                   lxb_char_t *begin, lxb_char_t *last, size_t length,
                   size_t count, lxb_encoding_t encoding,
                   lxb_url_start_t *start)
{
    lxb_char_t *d;
    lexbor_str_t *str;
    lexbor_mraw_t *mraw;
    lxb_url_room_t *room;

    mraw = url->mraw;
    room = &start->room;

    d = begin + length;
    str = &url->path.str;

    p = lxb_url_path_run(data, p, end, &d, &count, true);

    if (p < end && *p != '?' && *p != '#') {
        if (lxb_url_start_over(parser, start, begin, last, p, end)) {
            return LXB_STATUS_CONTINUE;
        }

        lxb_url_room_open(room, str);

        p = lxb_url_path_rest(parser, url, data, p, end, room, &d, &count,
                              true);
        if (p == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }

        url->path.length = count;
        lxb_url_str_end(str, room, d);

        goto resume;
    }

    url->path.length = count;
    last = begin;
    begin = lxb_url_str_take(str, last, d);
    mraw->ref_count++;

    if (query != NULL && query->data != NULL) {
        lxb_url_copy(begin, query->data, query->length);

        last = begin;
        begin = lxb_url_str_take(&url->query, last, last + query->length);
        mraw->ref_count++;
    }

    if (p < end && *p == '?') {
        if (lxb_url_output_encoding(encoding) != LXB_ENCODING_UTF_8) {
            if (lxb_url_start_over(parser, start, begin, last, p, end)) {
                return LXB_STATUS_CONTINUE;
            }

            goto resume;
        }

        p += 1;
        d = begin;
        str = &url->query;

        p = lxb_url_units_run(data, p, end, &d, LXB_URL_MAP_SPECIAL_QUERY);

        if (p < end && *p != '#') {
            if (lxb_url_start_over(parser, start, begin, last, p, end)) {
                return LXB_STATUS_CONTINUE;
            }

            lxb_url_room_open(room, str);

            p = lxb_url_units_rest(parser, data, p, end, str, mraw, room, &d,
                                   LXB_URL_MAP_SPECIAL_QUERY,
                                   LXB_URL_SCAN_QUERY, LXB_URL_SCAN_HASH);
            if (p == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }

            lxb_url_str_end(str, room, d);

            goto resume;
        }

        last = begin;
        begin = lxb_url_str_take(str, last, d);
        mraw->ref_count++;
    }

    if (p < end) {
        p += 1;
        d = begin;
        str = &url->fragment;

        p = lxb_url_units_run(data, p, end, &d, LXB_URL_MAP_FRAGMENT);

        if (p < end) {
            if (lxb_url_start_over(parser, start, begin, last, p, end)) {
                return LXB_STATUS_CONTINUE;
            }

            lxb_url_room_open(room, str);

            p = lxb_url_units_rest(parser, data, p, end, str, mraw, room, &d,
                                   LXB_URL_MAP_FRAGMENT, LXB_URL_SCAN_FRAGMENT,
                                   LXB_URL_SCAN_UNDEF);
            if (p == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }

            lxb_url_str_end(str, room, d);

            goto resume;
        }

        last = begin;
        (void) lxb_url_str_take(str, last, d);
        mraw->ref_count++;
    }

    lexbor_mraw_data_size_set(last, room->end - last);

    return LXB_STATUS_OK;

resume:

    if (p >= end) {
        lxb_url_room_free(room);
        return LXB_STATUS_OK;
    }

    start->state = (*p == '?') ? LXB_URL_STATE_QUERY_STATE
                               : LXB_URL_STATE_FRAGMENT_STATE;
    start->pos = p + 1;

    return LXB_STATUS_CONTINUE;
}

static lxb_status_t
lxb_url_parse_special(lxb_url_parser_t *parser, const lxb_char_t *data,
                      size_t length, lxb_encoding_t encoding,
                      lxb_url_start_t *start)
{
    bool valid, ace;
    size_t len;
    uint32_t port;
    lxb_char_t *begin, *last;
    lxb_url_t *url;
    lxb_status_t status;
    lexbor_mraw_t *mraw;
    lxb_url_room_t *room;
    const lxb_char_t *p, *pos, *end;
    lxb_url_scheme_type_t type;

    if (length <= 8) {
        return LXB_STATUS_CONTINUE;
    }

    if (memcmp(data, "https://", 8) == 0) {
        len = 5;
        type = LXB_URL_SCHEMEL_TYPE_HTTPS;
    }
    else if (memcmp(data, "http://", 7) == 0) {
        len = 4;
        type = LXB_URL_SCHEMEL_TYPE_HTTP;
    }
    else if (memcmp(data, "wss://", 6) == 0) {
        len = 3;
        type = LXB_URL_SCHEMEL_TYPE_WSS;
    }
    else if (memcmp(data, "ws://", 5) == 0) {
        len = 2;
        type = LXB_URL_SCHEMEL_TYPE_WS;
    }
    else if (memcmp(data, "ftp://", 6) == 0) {
        len = 3;
        type = LXB_URL_SCHEMEL_TYPE_FTP;
    }
    else {
        return LXB_STATUS_CONTINUE;
    }

    end = data + length;

    room = &start->room;
    mraw = parser->mraw;

    url = lxb_url_room_create(room, mraw, length);
    if (url == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    parser->url = url;
    start->url = url;
    url->scheme.type = type;

    last = room->data;

    memcpy(last, data, 8);
    begin = lxb_url_str_take(&url->scheme.name, last, last + len);
    mraw->ref_count++;

    /* +3 == '://' */
    p = data + len + 3;
    start->pos = p;
    start->state = LXB_URL_STATE_SPECIAL_AUTHORITY_IGNORE_SLASHES_STATE;

    pos = lxb_url_host_run(data, p, end, begin, &valid, &ace);
    len = pos - p;

    if (len == 0 || len > LXB_URL_LABEL_MAX || ace) {
        goto unusual;
    }

    port = 0;
    p = pos;

    if (p < end && *p == ':') {
        p += 1;

        while (p < end && *p >= '0' && *p <= '9') {
            port = port * 10 + (*p++ - '0');

            if (port > 65535) {
                goto unusual;
            }
        }
    }

    if (p < end && *p != '/' && *p != '?' && *p != '#') {
        goto unusual;
    }

    if (lxb_url_is_ipv4_last(begin[len - 1])
        && lxb_url_is_ipv4(parser, begin, begin + len))
    {
        if (!lxb_url_ipv4_decimal(begin, begin + len, &url->host.u.ipv4)) {
            goto unusual;
        }

        url->host.type = LXB_URL_HOST_TYPE_IPV4;
    }
    else {
        url->host.type = LXB_URL_HOST_TYPE_DOMAIN;
        last = begin;
        begin = lxb_url_str_take(&url->host.u.domain, last, last + len);
        mraw->ref_count++;

        if (!valid) {
            if (lxb_url_start_over(parser, start, begin, last, p, end)) {
                return LXB_STATUS_CONTINUE;
            }

            status = lxb_url_log_append(parser, start->pos,
                                        LXB_URL_ERROR_TYPE_DOMAIN_TO_ASCII);
            if (status != LXB_STATUS_OK) {
                goto done;
            }
        }
    }

    if (p - pos > 1 && !lxb_url_scheme_equal_port(type, port)) {
        lxb_url_port_set(url, port);
    }

    if (p < end && *p == '/') {
        p += 1;
    }

    *begin = '/';

    return lxb_url_parse_tail(parser, url, NULL, data, p, end, begin, last, 1,
                              1, encoding, start);

done:

    lexbor_mraw_data_size_set(last, room->end - last);

    return status;

unusual:

    (void) lxb_url_start_over(parser, start, begin, last, pos, end);

    return LXB_STATUS_CONTINUE;
}

static bool
lxb_url_is_relative(const lxb_url_t *base, const lxb_char_t *p,
                    const lxb_char_t *end)
{
    if (!lxb_url_is_special(base)
        || base->scheme.type == LXB_URL_SCHEMEL_TYPE_FILE
        || base->host.type == LXB_URL_HOST_TYPE_OPAQUE
        || base->host.type == LXB_URL_HOST_TYPE_EMPTY
        || base->host.type == LXB_URL_HOST_TYPE__UNDEF
        || base->username.data != NULL || base->password.data != NULL
        || base->path.str.length == 0 || base->path.opaque)
    {
        return false;
    }

    if (p >= end) {
        return true;
    }

    if (*p == '\\'
        || (*p == '/' && end - p > 1 && (p[1] == '/' || p[1] == '\\')))
    {
        return false;
    }

    if (lexbor_str_res_alpha_character[*p] != 0xff) {
        do {
            p += 1;
        }
        while (p < end && (lexbor_str_res_alphanumeric_character[*p] != 0xff
                           || *p == '+' || *p == '-' || *p == '.'));

        return p >= end || *p != ':';
    }

    return true;
}

static lxb_status_t
lxb_url_parse_relative(lxb_url_parser_t *parser, const lxb_url_t *base,
                       const lxb_char_t *data, size_t length,
                       lxb_encoding_t encoding, lxb_url_start_t *start)
{
    size_t len, count;
    lxb_url_t *url;
    lxb_char_t c, *begin, *last;
    lexbor_mraw_t *mraw;
    const lexbor_str_t *str, *query;
    const lxb_char_t *p, *end;

    p = data;
    end = data + length;

    if (!lxb_url_is_relative(base, p, end)) {
        return LXB_STATUS_CONTINUE;
    }

    mraw = parser->mraw;

    url = lxb_url_room_create(&start->room, mraw,
                              length + lxb_url_base_length(base, data, length));
    if (url == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    parser->url = url;
    start->url = url;

    url->host = base->host;
    url->port = base->port;
    url->has_port = base->has_port;
    url->scheme.type = base->scheme.type;

    str = &base->scheme.name;
    last = start->room.data;

    lxb_url_copy(last, str->data, str->length);
    begin = lxb_url_str_take(&url->scheme.name, last, last + str->length);
    mraw->ref_count++;

    if (base->host.type == LXB_URL_HOST_TYPE_DOMAIN) {
        str = &base->host.u.domain;
        last = begin;

        lxb_url_copy(last, str->data, str->length);
        begin = lxb_url_str_take(&url->host.u.domain, last,
                                 last + str->length);
        mraw->ref_count++;
    }

    c = (p < end) ? *p : '#';
    query = NULL;

    if (c == '/') {
        *begin = '/';
        p += 1;
        len = 1;
        count = 1;
    }
    else {
        str = &base->path.str;
        len = str->length;
        count = base->path.length;

        if (c == '#') {
            query = &base->query;
        }
        else if (c != '?') {
            while (str->data[len - 1] != '/') {
                len -= 1;
            }
        }

        lxb_url_copy(begin, str->data, len);
    }

    return lxb_url_parse_tail(parser, url, query, data, p, end, begin, last,
                              len, count, encoding, start);
}

static lxb_status_t
lxb_url_parse_basic_h(lxb_url_parser_t *parser, lxb_url_t *url,
                      const lxb_url_t *base_url,
                      const lxb_char_t *data, size_t length,
                      lxb_url_state_t override_state, lxb_encoding_t encoding)
{
    lxb_status_t status;
    lxb_url_start_t start;

    start.url = NULL;

    if (url == NULL) {
        parser->url = NULL;

        if (length != 0 && (data[0] <= 0x20 || data[length - 1] <= 0x20)) {
            status = lxb_url_leading_trailing(parser, &data, &length);
            if (status != LXB_STATUS_OK) {
                return status;
            }
        }
    }

    return lxb_url_parse_states(parser, url, base_url, data, length,
                                override_state, encoding, &start);
}

static lxb_status_t
lxb_url_parse_full(lxb_url_parser_t *parser, const lxb_url_t *base_url,
                   const lxb_char_t *data, size_t length,
                   lxb_encoding_t encoding)
{
    lxb_status_t status;
    lxb_url_start_t start;

    start.url = NULL;
    parser->url = NULL;

    if (length != 0 && (data[0] <= 0x20 || data[length - 1] <= 0x20)) {
        status = lxb_url_leading_trailing(parser, &data, &length);
        if (status != LXB_STATUS_OK) {
            return status;
        }
    }

    status = lxb_url_parse_special(parser, data, length, encoding, &start);

    if (status == LXB_STATUS_CONTINUE) {
        if (start.url == NULL && base_url != NULL) {
            status = lxb_url_parse_relative(parser, base_url, data, length,
                                            encoding, &start);
        }

        if (status == LXB_STATUS_CONTINUE) {
            status = lxb_url_parse_states(parser, NULL, base_url, data, length,
                                          LXB_URL_STATE__UNDEF, encoding,
                                          &start);
        }
    }

    if (status != LXB_STATUS_OK) {
        parser->url = lxb_url_destroy(parser->url);
    }

    return status;
}

static lxb_status_t
lxb_url_parse_states(lxb_url_parser_t *parser, lxb_url_t *url,
                     const lxb_url_t *base_url,
                     const lxb_char_t *data, size_t length,
                     lxb_url_state_t override_state, lxb_encoding_t encoding,
                     const lxb_url_start_t *start)
{
    bool at_sign, bracket, inside_bracket, well_formed, valid, ace;
    size_t len;
    uint32_t port;
    lxb_status_t status;
    lexbor_str_t *str;
    lxb_url_state_t state;
    const lxb_char_t *p, *begin, *end, *tmp, *pswd, *colon, *buf, *orig_data;
    lxb_char_t c;
    lxb_url_room_t room;
    lxb_url_map_type_t map_type;
    const lxb_url_scheme_data_t *schm;
    const lxb_encoding_data_t *enc;
    lxb_url_host_opt_t opt;

    static const lexbor_str_t slash = lexbor_str("/");
    static const lexbor_str_t lh_str = lexbor_str("localhost");

    lxb_url_room_init(&room, url);

    if (start->url != NULL) {
        url = start->url;
        room = start->room;
    }
    else if (url == NULL) {
        len = length;

        if (base_url != NULL) {
            len += lxb_url_base_length(base_url, data, length);
        }

        url = lxb_url_room_create(&room, parser->mraw, len);
        if (url == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }
    }

    parser->url = url;
    orig_data = data;
    buf = data;

    if (start->url == NULL) {
        buf = lxb_url_remove_tab_newline(parser, data, &length);
        if (buf == NULL) {
            lxb_url_parse_return(data, data,
                                 LXB_STATUS_ERROR_MEMORY_ALLOCATION);
        }

        data = buf;
    }

    enc = NULL;
    encoding = lxb_url_output_encoding(encoding);

    if (encoding != LXB_ENCODING_UTF_8) {
        enc = lxb_encoding_data(encoding);
        if (enc == NULL) {
            lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR_WRONG_ARGS);
        }
    }

    inside_bracket = false;

    p = data;
    end = data + length;

    /* And go. */

    state = LXB_URL_STATE_SCHEME_START_STATE;

    if (start->url != NULL) {
        p = start->pos;
        state = start->state;
    }
    else if (override_state != LXB_URL_STATE__UNDEF) {
        state = override_state;
    }

again:

    switch (state) {
    case LXB_URL_STATE_SCHEME_START_STATE:
        if (p >= end || lexbor_str_res_alpha_character[*p] == 0xff) {
            if (override_state == LXB_URL_STATE__UNDEF) {
                state = LXB_URL_STATE_NO_SCHEME_STATE;
                goto again;
            }

            lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR_UNEXPECTED_DATA);
        }

        /* Fall through. */

    case LXB_URL_STATE_SCHEME_STATE:
        do {
            p++;
        }
        while (p < end && (lexbor_str_res_alphanumeric_character[*p] != 0xff
                           || *p == '+' || *p == '-' || *p == '.'));

        if (p >= end || *p != ':') {
            if (override_state == LXB_URL_STATE__UNDEF) {
                p = data;

                state = LXB_URL_STATE_NO_SCHEME_STATE;
                goto again;
            }
            else if (p < end || override_state != LXB_URL_STATE_SCHEME_START_STATE) {
                lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR_UNEXPECTED_DATA);
            }
        }

        schm = lxb_url_scheme_find(data, p - data);

        if (override_state != LXB_URL_STATE__UNDEF) {
            if (lxb_url_is_special(url) != lxb_url_scheme_is_special(schm)) {
                lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
            }

            if (url->has_port || lxb_url_includes_credentials(url)) {
                if (schm->type == LXB_URL_SCHEMEL_TYPE_FILE) {
                    lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
                }
            }

            if (url->scheme.type == LXB_URL_SCHEMEL_TYPE_FILE
                && url->host.type == LXB_URL_HOST_TYPE_EMPTY)
            {
                lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
            }
        }

        url->scheme.type = schm->type;
        url->scheme.name.length = 0;

        if (lxb_url_str_begin(&url->scheme.name, url->mraw, &room,
                              (p - data) + 1) == NULL)
        {
            lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR_MEMORY_ALLOCATION);
        }

        (void) lexbor_str_append_lowercase(&url->scheme.name, url->mraw,
                                           data, p - data);

        lxb_url_room_cut(&room, &url->scheme.name);

        p += 1;

        if (override_state != LXB_URL_STATE__UNDEF) {
            if (url->has_port && lxb_url_is_special(url)
                && lxb_url_scheme_equal_port(url->scheme.type, url->port))
            {
                url->port = 0;
                url->has_port = false;
            }

            lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
        }

        if (schm->type == LXB_URL_SCHEMEL_TYPE_FILE) {
            if (end - p < 2 || p[0] != '/' || p[1] != '/') {
                status = lxb_url_log_append(parser, p,
                  LXB_URL_ERROR_TYPE_SPECIAL_SCHEME_MISSING_FOLLOWING_SOLIDUS);
                if (status != LXB_STATUS_OK) {
                    lxb_url_parse_return(orig_data, buf, status);
                }
            }

            state = LXB_URL_STATE_FILE_STATE;
            goto again;
        }

        if (lxb_url_scheme_is_special(schm)) {
            if (base_url != NULL
                && lxb_url_scheme_is_equal(&url->scheme, &base_url->scheme))
            {
                state = LXB_URL_STATE_SPECIAL_RELATIVE_OR_AUTHORITY_STATE;
            }
            else {
                state = LXB_URL_STATE_SPECIAL_AUTHORITY_SLASHES_STATE;
            }

            goto again;
        }

        if (p < end && *p == '/') {
            p += 1;
            state = LXB_URL_STATE_PATH_OR_AUTHORITY_STATE;
            goto again;
        }

        lxb_url_path_clear(&room, &url->path);

        state = LXB_URL_STATE_OPAQUE_PATH_STATE;
        goto again;

    case LXB_URL_STATE_NO_SCHEME_STATE:
        if (base_url == NULL) {
            goto failed_non_relative_url;
        }

        if (base_url->path.opaque) {
            if (p >= end || *p != '#') {
                goto failed_non_relative_url;
            }

            p += 1;

            status = lxb_url_scheme_copy(&base_url->scheme,
                                         &url->scheme, url->mraw, &room);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            status = lxb_url_path_copy(base_url, url, &room);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            lxb_url_room_cut(&room, &url->path.str);

            status = lxb_url_query_copy(&base_url->query, &url->query,
                                        url->mraw, &room);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            lxb_url_str_destroy(&room, &url->fragment);

            state = LXB_URL_STATE_FRAGMENT_STATE;
            goto again;
        }

        if (base_url->scheme.type != LXB_URL_SCHEMEL_TYPE_FILE) {
            state = LXB_URL_STATE_RELATIVE_STATE;
            goto again;
        }

        state = LXB_URL_STATE_FILE_STATE;
        goto again;

    case LXB_URL_STATE_SPECIAL_RELATIVE_OR_AUTHORITY_STATE:
        if (end - p > 1 && p[0] == '/' && p[1] == '/') {
            p += 2;
            state = LXB_URL_STATE_SPECIAL_AUTHORITY_IGNORE_SLASHES_STATE;
            goto again;
        }

        status = lxb_url_log_append(parser, p,
                  LXB_URL_ERROR_TYPE_SPECIAL_SCHEME_MISSING_FOLLOWING_SOLIDUS);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        state = LXB_URL_STATE_RELATIVE_STATE;
        goto again;

    case LXB_URL_STATE_PATH_OR_AUTHORITY_STATE:
        if (p < end && *p == '/') {
            p += 1;
            state = LXB_URL_STATE_AUTHORITY_STATE;
        }
        else {
            state = LXB_URL_STATE_PATH_STATE;
        }

        goto again;

    case LXB_URL_STATE_RELATIVE_STATE:
        status = lxb_url_scheme_copy(&base_url->scheme, &url->scheme,
                                     url->mraw, &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        if (end - p >= 1) {
            if (*p == '/') {
                p += 1;
                state = LXB_URL_STATE_RELATIVE_SLASH_STATE;
                goto again;
            }

            if (lxb_url_is_special(url) && *p == '\\') {
                p += 1;

                status = lxb_url_log_append(parser, p,
                                   LXB_URL_ERROR_TYPE_INVALID_REVERSE_SOLIDUS);
                if (status != LXB_STATUS_OK) {
                    lxb_url_parse_return(orig_data, buf, status);
                }

                state = LXB_URL_STATE_RELATIVE_SLASH_STATE;
                goto again;
            }
        }

        status = lxb_url_username_copy(&base_url->username, &url->username,
                                       url->mraw, &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        status = lxb_url_password_copy(&base_url->password, &url->password,
                                       url->mraw, &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        status = lxb_url_host_copy(&base_url->host, &url->host, url->mraw,
                                   &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        if (base_url->has_port) {
            lxb_url_port_set(url, base_url->port);
        }

        status = lxb_url_path_copy(base_url, url, &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        if (p >= end || *p == '#') {
            lxb_url_room_cut(&room, &url->path.str);

            status = lxb_url_query_copy(&base_url->query, &url->query,
                                        url->mraw, &room);
            if (status != LXB_STATUS_OK || p >= end) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            p += 1;

            lxb_url_str_destroy(&room, &url->fragment);

            state = LXB_URL_STATE_FRAGMENT_STATE;
            goto again;
        }

        lxb_url_str_destroy(&room, &url->query);

        if (*p == '?') {
            p += 1;

            lxb_url_room_cut(&room, &url->path.str);

            state = LXB_URL_STATE_QUERY_STATE;
            goto again;
        }

        lxb_url_path_shorten(url);

        state = LXB_URL_STATE_PATH_STATE;
        goto again;

    case LXB_URL_STATE_RELATIVE_SLASH_STATE:
        c = (end - p >= 1) ? *p : '\0';

        if (lxb_url_is_special(url) && (c == '/' || c == '\\')) {
            if (c == '\\') {
                status = lxb_url_log_append(parser, p,
                                   LXB_URL_ERROR_TYPE_INVALID_REVERSE_SOLIDUS);
                if (status != LXB_STATUS_OK) {
                    lxb_url_parse_return(orig_data, buf, status);
                }
            }

            p += 1;
            state = LXB_URL_STATE_SPECIAL_AUTHORITY_IGNORE_SLASHES_STATE;
            goto again;
        }

        if (c == '/') {
            p += 1;
            state = LXB_URL_STATE_AUTHORITY_STATE;
            goto again;
        }

        status = lxb_url_username_copy(&base_url->username, &url->username,
                                       url->mraw, &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        status = lxb_url_password_copy(&base_url->password, &url->password,
                                       url->mraw, &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        status = lxb_url_host_copy(&base_url->host, &url->host, url->mraw,
                                   &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        if (base_url->has_port) {
            lxb_url_port_set(url, base_url->port);
        }

        state = LXB_URL_STATE_PATH_STATE;

        goto again;

    case LXB_URL_STATE_SPECIAL_AUTHORITY_SLASHES_STATE:
        state = LXB_URL_STATE_SPECIAL_AUTHORITY_IGNORE_SLASHES_STATE;

        if (end - p > 1 && p[0] == '/' && p[1] == '/') {
            p += 2;
        }
        else {
            status = lxb_url_log_append(parser, p,
                  LXB_URL_ERROR_TYPE_SPECIAL_SCHEME_MISSING_FOLLOWING_SOLIDUS);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }
        }

        goto again;

    case LXB_URL_STATE_SPECIAL_AUTHORITY_IGNORE_SLASHES_STATE:
        if (p >= end || (*p != '/' && *p != '\\')) {
            goto authority;
        }

        status = lxb_url_log_append(parser, p,
                  LXB_URL_ERROR_TYPE_SPECIAL_SCHEME_MISSING_FOLLOWING_SOLIDUS);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        p += 1;
        goto again;

    case LXB_URL_STATE_AUTHORITY_STATE:
    authority:

        begin = p;

        if (room.data != NULL && lxb_url_is_special(url)
            && (size_t) (room.end - room.data)
               >= (size_t) (end - p) + LXB_URL_STR_RESERVE)
        {
            tmp = lxb_url_host_run(data, p, end, room.data, &valid, &ace);

            if (lxb_url_host_is_end(tmp, end)) {
                len = tmp - p;
                p = tmp;
                opt = LXB_URL_HOST_OPT_UNDEF;

                if (len == 0 || len > LXB_URL_LABEL_MAX || ace
                    || (lxb_url_is_ipv4_last(room.data[len - 1])
                        && lxb_url_is_ipv4(parser, room.data,
                                           room.data + len)))
                {
                    if (p < end && *p == ':') {
                        goto host_port;
                    }

                    goto host_done;
                }

                str = &url->host.u.domain;

                lxb_url_room_open(&room, str);
                lxb_url_str_end(str, &room, str->data + len);

                url->host.type = LXB_URL_HOST_TYPE_DOMAIN;

                if (!valid) {
                    status = lxb_url_log_append(parser, begin,
                                           LXB_URL_ERROR_TYPE_DOMAIN_TO_ASCII);
                    if (status != LXB_STATUS_OK) {
                        lxb_url_parse_return(orig_data, buf, status);
                    }
                }

                if (p < end && *p == ':') {
                    p += 1;
                    state = LXB_URL_STATE_PORT_STATE;
                    goto again;
                }

                goto path_start;
            }
        }

        pswd = NULL;
        colon = NULL;
        at_sign = false;
        bracket = false;
        opt = !lxb_url_is_special(url);

        while (p < end) {
            c = *p;

            if ((lxb_url_map_scan[c] & LXB_URL_SCAN_AUTHORITY) == 0) {
                p += 1;
                continue;
            }

            if (c >= 0x80) {
                if (colon == NULL) {
                    opt |= LXB_URL_HOST_OPT_IDNA;
                }

                p += 1;
                continue;
            }

            switch (c) {
                case '@':
                    colon = NULL;
                    bracket = false;
                    opt = !lxb_url_is_special(url);

                    status = lxb_url_log_append(parser, p,
                                                LXB_URL_ERROR_TYPE_INVALID_CREDENTIALS);
                    if (status != LXB_STATUS_OK) {
                        lxb_url_parse_return(orig_data, buf, status);
                    }

                    if (p == begin) {
                        at_sign = true;
                        break;
                    }

                    tmp = (pswd != NULL) ? pswd - 1 : p;
                    if (tmp > begin) {
                        lxb_url_room_open(&room, &url->username);

                        status = lxb_url_percent_encode_after_utf_8(begin, tmp,
                                                    &url->username, url->mraw,
                                                    &room, lxb_url_map,
                                                    LXB_URL_MAP_USERINFO,
                                                    false, false);
                        if (status != LXB_STATUS_OK) {
                            lxb_url_parse_return(orig_data, buf, status);
                        }

                        lxb_url_room_cut(&room, &url->username);
                    }

                    if (pswd != NULL && p > pswd) {
                        lxb_url_room_open(&room, &url->password);

                        status = lxb_url_percent_encode_after_utf_8(pswd, p,
                                        &url->password, url->mraw, &room,
                                        lxb_url_map,
                                        LXB_URL_MAP_USERINFO, false, false);
                        if (status != LXB_STATUS_OK) {
                            lxb_url_parse_return(orig_data, buf, status);
                        }

                        lxb_url_room_cut(&room, &url->password);

                        pswd = p;
                    }

                    at_sign = true;
                    begin = p;

                    break;

                case ':':
                    if (colon == NULL) {
                        colon = p;
                    }

                    if (pswd == NULL) {
                        pswd = p + 1;
                    }

                    break;

                case '[':
                    bracket = true;
                    break;

                case '%':
                    if (colon == NULL) {
                        opt |= LXB_URL_HOST_OPT_DECODE;
                    }

                    break;

                case '/':
                case '\\':
                case '?':
                case '#':
                    if (c == '\\') {
                        if (!lxb_url_is_special(url)) {
                            p += 1;
                            continue;
                        }
                    }

                    goto authority_done;

                default:
                    break;
            }

            p += 1;
        }

    authority_done:

        if (at_sign) {
            if (begin == p || begin == p - 1) {
                status = lxb_url_log_append(parser, p,
                                            LXB_URL_ERROR_TYPE_HOST_MISSING);
                if (status != LXB_STATUS_OK) {
                    lxb_url_parse_return(orig_data, buf, status);
                }

                lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR_UNEXPECTED_DATA);
            }

            /* Skip '@'. */
            begin += 1;
        }

        if (colon == NULL) {
            goto host_done;
        }

        if (!bracket) {
            p = colon;
            goto host_port;
        }

        p = begin;

        state = LXB_URL_STATE_HOST_STATE;
        goto again;

    case LXB_URL_STATE_HOST_STATE:
    case LXB_URL_STATE_HOSTNAME_STATE:
        begin = p;

        if (override_state != LXB_URL_STATE__UNDEF
            && url->scheme.type == LXB_URL_SCHEMEL_TYPE_FILE)
        {
            state = LXB_URL_STATE_FILE_HOST_STATE;
            goto again;
        }

        opt = !lxb_url_is_special(url);

        for (; p < end; p++) {
            c = *p;

            if (lxb_url_map_host_delimiter[c] == 0x00) {
                continue;
            }

            if (c >= 0x80) {
                opt |= LXB_URL_HOST_OPT_IDNA;
                continue;
            }

            switch (c) {
                case '/':
                case '?':
                case '#':
                    goto host_done;

                case '\\':
                    if (!lxb_url_is_special(url)) {
                        break;
                    }

                    goto host_done;

                case ':':
                    if (inside_bracket) {
                        break;
                    }

                    goto host_port;

                case '[':
                    inside_bracket = true;
                    break;

                case ']':
                    inside_bracket = false;
                    break;

                case '%':
                    opt |= LXB_URL_HOST_OPT_DECODE;
                    break;

                default:
                    break;
            }
        }

        goto host_done;

    host_port:

        if (p == begin) {
            goto failed_host;
        }

        if (override_state == LXB_URL_STATE_HOSTNAME_STATE) {
            lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR);
        }

        status = lxb_url_host_parse(parser, begin, p, &url->host,
                                    url->mraw, opt, &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        p += 1;

        state = LXB_URL_STATE_PORT_STATE;
        goto again;

    host_done:

        if (begin == p && lxb_url_is_special(url)) {
            goto failed_host;
        }

        if (override_state != LXB_URL_STATE__UNDEF && begin == p
            && (lxb_url_includes_credentials(url) || url->has_port))
        {
            lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR);
        }

        status = lxb_url_host_parse(parser, begin, p, &url->host,
                                    url->mraw, opt, &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        if (override_state != LXB_URL_STATE__UNDEF) {
            lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
        }

        state = LXB_URL_STATE_PATH_START_STATE;
        goto again;

    case LXB_URL_STATE_PORT_STATE:
        begin = p;

        while (true) {
            c = (p < end) ? *p : '\0';

            if (c >= '0' && c <= '9') {
                p += 1;
                continue;
            }

            if (p >= end || c == '/' || c == '?' || c == '#'
                || (lxb_url_is_special(url) && c == '\\')
                || override_state != LXB_URL_STATE__UNDEF)
            {
                if (begin == p) {
                    if (override_state != LXB_URL_STATE__UNDEF) {
                        lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR);
                    }

                    state = LXB_URL_STATE_PATH_START_STATE;
                    goto again;
                }

                port = 0;

                while (begin < p) {
                    port = lexbor_str_res_map_num[*begin++] + port * 10;

                    if (port > 65535) {
                        status = lxb_url_log_append(parser, p,
                                          LXB_URL_ERROR_TYPE_PORT_OUT_OF_RANGE);
                        if (status != LXB_STATUS_OK) {
                            lxb_url_parse_return(orig_data, buf, status);
                        }

                        lxb_url_parse_return(orig_data, buf,
                                             LXB_STATUS_ERROR_UNEXPECTED_DATA);
                    }
                }

                if (!lxb_url_is_special(url)
                    || !lxb_url_scheme_equal_port(url->scheme.type, port))
                {
                    url->port = port;
                    url->has_port = true;
                }
                else {
                    url->port = 0;
                    url->has_port = false;
                }

                if (override_state != LXB_URL_STATE__UNDEF) {
                    lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
                }

                state = LXB_URL_STATE_PATH_START_STATE;
                goto again;
            }

            status = lxb_url_log_append(parser, p,
                                        LXB_URL_ERROR_TYPE_PORT_INVALID);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR_UNEXPECTED_DATA);
        }

        break;

    case LXB_URL_STATE_FILE_STATE:
        schm = lxb_url_scheme_by_type(LXB_URL_SCHEMEL_TYPE_FILE);

        status = lxb_url_scheme_copy_special(schm, &url->scheme, url->mraw,
                                             &room);
        if (status != LXB_STATUS_OK) {
            lxb_url_parse_return(orig_data, buf, status);
        }

        lxb_url_host_clear(&room, &url->host);

        c = (p < end) ? *p : '\0';

        if (c == '/' || c == '\\') {
            if (c == '\\') {
                status = lxb_url_log_append(parser, p,
                                   LXB_URL_ERROR_TYPE_INVALID_REVERSE_SOLIDUS);
                if (status != LXB_STATUS_OK) {
                    lxb_url_parse_return(orig_data, buf, status);
                }
            }

            p += 1;

            state = LXB_URL_STATE_FILE_SLASH_STATE;
            goto again;
        }

        if (base_url != NULL
            && base_url->scheme.type == LXB_URL_SCHEMEL_TYPE_FILE)
        {
            status = lxb_url_host_copy(&base_url->host, &url->host, url->mraw,
                                       &room);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            status = lxb_url_path_copy(base_url, url, &room);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            if (p >= end || c == '#') {
                lxb_url_room_cut(&room, &url->path.str);

                status = lxb_url_query_copy(&base_url->query, &url->query,
                                            url->mraw, &room);
                if (status != LXB_STATUS_OK || p >= end) {
                    lxb_url_parse_return(orig_data, buf, status);
                }

                p += 1;

                lxb_url_str_destroy(&room, &url->fragment);

                state = LXB_URL_STATE_FRAGMENT_STATE;
                goto again;
            }

            lxb_url_str_destroy(&room, &url->query);

            if (c == '?') {
                p += 1;

                lxb_url_room_cut(&room, &url->path.str);

                state = LXB_URL_STATE_QUERY_STATE;
                goto again;
            }

            if (!lxb_url_start_windows_drive_letter(p, end)) {
                lxb_url_path_shorten(url);
            }
            else {
                status = lxb_url_log_append(parser, p,
                          LXB_URL_ERROR_TYPE_FILE_INVALID_WINDOWS_DRIVE_LETTER);
                if (status != LXB_STATUS_OK) {
                    lxb_url_parse_return(orig_data, buf, status);
                }

                lxb_url_path_clear(&room, &url->path);
            }
        }

        state = LXB_URL_STATE_PATH_STATE;
        goto again;

    case LXB_URL_STATE_FILE_SLASH_STATE:
        c = (p < end) ? *p : '\0';

        if (c == '/' || c == '\\') {
            if (c == '\\') {
                status = lxb_url_log_append(parser, p,
                                   LXB_URL_ERROR_TYPE_INVALID_REVERSE_SOLIDUS);
                if (status != LXB_STATUS_OK) {
                    lxb_url_parse_return(orig_data, buf, status);
                }
            }

            p += 1;

            state = LXB_URL_STATE_FILE_HOST_STATE;
            goto again;
        }

        if (base_url != NULL
            && base_url->scheme.type == LXB_URL_SCHEMEL_TYPE_FILE)
        {
            status = lxb_url_host_copy(&base_url->host, &url->host, url->mraw,
                                       &room);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            if (!lxb_url_start_windows_drive_letter(p, end)
                && !base_url->path.opaque && base_url->path.length >= 1)
            {
                tmp = lxb_url_path_part_by_index(base_url,
                                       base_url->path.str.data[0] == '/', &len);

                if (tmp != NULL
                    && lxb_url_normalized_windows_drive_letter(tmp, tmp + len))
                {
                    len = (tmp + len) - base_url->path.str.data;

                    status = lxb_url_path_append(url, &room,
                                                 base_url->path.str.data, len);
                    if (status != LXB_STATUS_OK) {
                        lxb_url_parse_return(orig_data, buf, status);
                    }

                    url->path.length += 1;
                }
            }
        }

        state = LXB_URL_STATE_PATH_STATE;
        goto again;

    case LXB_URL_STATE_FILE_HOST_STATE:
        begin = p;
        opt = !lxb_url_is_special(url);

        while (true) {
            if (p < end) {
                switch (*p) {
                    case '/':
                    case '\\':
                    case '?':
                    case '#':
                        break;

                    case '%':
                        p += 1;
                        opt |= LXB_URL_HOST_OPT_DECODE;
                        continue;

                    default:
                        if (*p >= 0x80) {
                            opt |= LXB_URL_HOST_OPT_IDNA;
                        }

                        p += 1;
                        continue;
                }
            }

            if (override_state == LXB_URL_STATE__UNDEF && p - begin == 2
                && lxb_url_windows_drive_letter(begin, p))
            {
                status = lxb_url_log_append(parser, begin,
                    LXB_URL_ERROR_TYPE_FILE_INVALID_WINDOWS_DRIVE_LETTER_HOST);
                if (status != LXB_STATUS_OK) {
                    lxb_url_parse_return(orig_data, buf, status);
                }

                p = begin;

                state = LXB_URL_STATE_PATH_STATE;
                goto again;
            }

            if (p == begin) {
                lxb_url_host_clear(&room, &url->host);

                if (override_state != LXB_URL_STATE__UNDEF) {
                    lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
                }

                state = LXB_URL_STATE_PATH_START_STATE;
                goto again;
            }

            status = lxb_url_host_parse(parser, begin, p, &url->host,
                                        url->mraw, opt, &room);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            if (lxb_url_host_eq(&url->host, lh_str.data, lh_str.length)) {
                lxb_url_host_clear(&room, &url->host);
            }

            if (override_state != LXB_URL_STATE__UNDEF) {
                lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
            }

            state = LXB_URL_STATE_PATH_START_STATE;
            goto again;
        }

        break;

    case LXB_URL_STATE_PATH_START_STATE:
    path_start:

        c = (p < end) ? *p : '\0';

        if (lxb_url_is_special(url)) {
            if (c == '\\') {
                status = lxb_url_log_append(parser, p,
                                   LXB_URL_ERROR_TYPE_INVALID_REVERSE_SOLIDUS);
                if (status != LXB_STATUS_OK) {
                    lxb_url_parse_return(orig_data, buf, status);
                }

                p += 1;
            }
            else if (c == '/') {
                p += 1;
            }

            goto path;
        }

        if (override_state == LXB_URL_STATE__UNDEF) {
            if (c == '?') {
                p += 1;
                state = LXB_URL_STATE_QUERY_STATE;
                goto again;
            }

            if (c == '#') {
                p += 1;
                state = LXB_URL_STATE_FRAGMENT_STATE;
                goto again;
            }
        }

        if (p < end) {
            if (c == '/') {
                p += 1;
            }

            state = LXB_URL_STATE_PATH_STATE;
            goto again;
        }

        if (override_state != LXB_URL_STATE__UNDEF
            && url->host.type == LXB_URL_HOST_TYPE__UNDEF)
        {
            status = lxb_url_path_append(url, &room, slash.data, slash.length);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            url->path.length += 1;

            lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
        }

        lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);

    case LXB_URL_STATE_PATH_STATE:
    path:

        p = lxb_url_path_parse(parser, url, data, p, end, &room,
                               override_state == LXB_URL_STATE__UNDEF);
        if (p == NULL) {
            lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR_MEMORY_ALLOCATION);
        }

        if (p >= end) {
            lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
        }

        c = *p++;

        if (c == '?') {
            goto query;
        }

        goto fragment;

    case LXB_URL_STATE_OPAQUE_PATH_STATE:
        str = &url->path.str;
        url->path.opaque = true;

        p = lxb_url_units_append(parser, data, p, end, str, url->mraw, &room,
                                 LXB_URL_MAP_C0, LXB_URL_SCAN_OPAQUE_PATH,
                                 LXB_URL_SCAN_HASH | LXB_URL_SCAN_QUESTION);
        if (p == NULL) {
            lxb_url_parse_return(orig_data, buf,
                                 LXB_STATUS_ERROR_MEMORY_ALLOCATION);
        }

        if (p >= end) {
            lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);
        }

        if (*p == '#') {
            state = LXB_URL_STATE_FRAGMENT_STATE;
        }
        else {
            state = LXB_URL_STATE_QUERY_STATE;
        }

        p += 1;
        goto again;

    case LXB_URL_STATE_QUERY_STATE:
    query:

        if (encoding != LXB_ENCODING_UTF_8
            && (!lxb_url_is_special(url)
                || url->scheme.type == LXB_URL_SCHEMEL_TYPE_WS
                || url->scheme.type == LXB_URL_SCHEMEL_TYPE_WSS))
        {
            encoding = LXB_ENCODING_UTF_8;
        }

        if (lxb_url_is_special(url)) {
            map_type = LXB_URL_MAP_SPECIAL_QUERY;
        }
        else {
            map_type = LXB_URL_MAP_QUERY;
        }

        if (encoding == LXB_ENCODING_UTF_8) {
            p = lxb_url_units_append(parser, data, p, end, &url->query,
                                     url->mraw, &room, map_type,
                                     LXB_URL_SCAN_QUERY,
                                     (override_state == LXB_URL_STATE__UNDEF)
                                     ? LXB_URL_SCAN_HASH : LXB_URL_SCAN_UNDEF);
            if (p == NULL) {
                lxb_url_parse_return(orig_data, buf,
                                     LXB_STATUS_ERROR_MEMORY_ALLOCATION);
            }
        }
        else {
            begin = p;

            lxb_url_room_open(&room, &url->query);

            p = lxb_url_scan_units(parser, p, end, LXB_URL_SCAN_QUERY,
                                   (override_state == LXB_URL_STATE__UNDEF)
                                   ? LXB_URL_SCAN_HASH : LXB_URL_SCAN_UNDEF,
                                   &well_formed);
            if (p == NULL) {
                lxb_url_parse_return(orig_data, buf,
                                     LXB_STATUS_ERROR_MEMORY_ALLOCATION);
            }

            status = lxb_url_percent_encode_after_encoding(begin, p,
                                                           &url->query,
                                                           url->mraw, &room,
                                                           lxb_url_map, enc,
                                                           map_type, false,
                                                           well_formed);
            if (status != LXB_STATUS_OK) {
                lxb_url_parse_return(orig_data, buf, status);
            }

            lxb_url_room_cut(&room, &url->query);
        }

        if (p < end) {
            p += 1;
            goto fragment;
        }

        lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);

    case LXB_URL_STATE_FRAGMENT_STATE:
    fragment:

        p = lxb_url_units_append(parser, data, p, end, &url->fragment,
                                 url->mraw, &room, LXB_URL_MAP_FRAGMENT,
                                 LXB_URL_SCAN_FRAGMENT, LXB_URL_SCAN_UNDEF);
        if (p == NULL) {
            lxb_url_parse_return(orig_data, buf,
                                 LXB_STATUS_ERROR_MEMORY_ALLOCATION);
        }

        lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);

    default:
        lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR);
    }

    lxb_url_parse_return(orig_data, buf, LXB_STATUS_OK);

failed_non_relative_url:

    status = lxb_url_log_append(parser, p,
                           LXB_URL_ERROR_TYPE_MISSING_SCHEME_NON_RELATIVE_URL);
    if (status != LXB_STATUS_OK) {
        lxb_url_parse_return(orig_data, buf, status);
    }

    lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR_UNEXPECTED_DATA);

failed_host:

    status = lxb_url_log_append(parser, p,
                                LXB_URL_ERROR_TYPE_HOST_MISSING);
    if (status != LXB_STATUS_OK) {
        lxb_url_parse_return(orig_data, buf, status);
    }

    lxb_url_parse_return(orig_data, buf, LXB_STATUS_ERROR_UNEXPECTED_DATA);
}

static lxb_status_t
lxb_url_leading_trailing(lxb_url_parser_t *parser,
                         const lxb_char_t **data, size_t *length)
{
    lxb_status_t status;
    const lxb_char_t *p, *end;

    p = *data;
    end = p + *length;

    while (p < end && *p <= 0x20) {
        p += 1;
    }

    if (p != *data) {
        status = lxb_url_log_append(parser, *data,
                                    LXB_URL_ERROR_TYPE_INVALID_URL_UNIT);
        if (status != LXB_STATUS_OK) {
            return status;
        }
    }

    while (end > p && end[-1] <= 0x20) {
        end -= 1;
    }

    if (end != *data + *length) {
        status = lxb_url_log_append(parser, end,
                                    LXB_URL_ERROR_TYPE_INVALID_URL_UNIT);
        if (status != LXB_STATUS_OK) {
            return status;
        }
    }

    *data = p;
    *length = end - p;

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_url_copy_runs_grow(lxb_url_copy_t *copy)
{
    size_t size;
    lxb_url_copy_run_t *runs;

    if (copy->runs_size > SIZE_MAX / 2 / sizeof(lxb_url_copy_run_t)) {
        return LXB_STATUS_ERROR_OVERFLOW;
    }

    size = copy->runs_size * 2;

    if (copy->runs == copy->runs_inline) {
        runs = lexbor_malloc(size * sizeof(lxb_url_copy_run_t));
        if (runs == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }

        memcpy(runs, copy->runs_inline, sizeof(copy->runs_inline));
    }
    else {
        runs = lexbor_realloc(copy->runs, size * sizeof(lxb_url_copy_run_t));
        if (runs == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }
    }

    copy->runs = runs;
    copy->runs_size = size;

    return LXB_STATUS_OK;
}

static void
lxb_url_copy_destroy(lxb_url_parser_t *parser, const lxb_char_t *data,
                     const lxb_char_t *buf)
{
    size_t i, run, next, offset, last, removed, length;
    lxb_url_copy_t *copy;
    const lxb_char_t *buf_end;
    lexbor_plog_entry_t *entry;
    const lxb_url_copy_run_t *runs;

    copy = (lxb_url_copy_t *) buf - 1;

    runs = copy->runs;
    buf_end = buf + copy->length;

    run = 0;
    last = 0;
    removed = 0;
    next = runs[0].offset;
    length = lexbor_plog_length(parser->log);

    for (i = copy->from; i < length; i++) {
        entry = lexbor_array_obj_get(&parser->log->list, i);

        if (entry->data < buf || entry->data > buf_end) {
            continue;
        }

        offset = entry->data - buf;

        if (offset < last) {
            run = 0;
            removed = 0;
            next = runs[0].offset;
        }

        while (next <= offset) {
            removed = runs[run].removed;
            run += 1;
            next = runs[run].offset;
        }

        last = offset;
        entry->data = data + offset + removed;
    }

    if (copy->runs != copy->runs_inline) {
        lexbor_free(copy->runs);
    }

    lexbor_free(copy);
}

static const lxb_char_t *
lxb_url_remove_tab_newline(lxb_url_parser_t *parser,
                           const lxb_char_t *data, size_t *length)
{
    const lxb_char_t *p, *end;

    end = data + *length;
    p = lxb_url_find_tab_newline(data, end);

    if (p >= end) {
        return data;
    }

    return lxb_url_remove_tab_newline_copy(parser, data, p, length);
}

const lxb_char_t *
lxb_url_remove_tab_newline_copy(lxb_url_parser_t *parser,
                                const lxb_char_t *data, const lxb_char_t *p,
                                size_t *length)
{
    size_t len, removed, bytes, matches;
    lxb_char_t c, *buf, *p_buf;
    lxb_status_t status;
    lxb_url_copy_t *copy;
    const lxb_char_t *end;

    end = data + *length;

    status = lxb_url_log_append(parser, p,
                                LXB_URL_ERROR_TYPE_INVALID_URL_UNIT);
    if (status != LXB_STATUS_OK) {
        return NULL;
    }

    copy = lexbor_malloc(sizeof(lxb_url_copy_t) + *length + 1);
    if (copy == NULL) {
        return NULL;
    }

    copy->runs = copy->runs_inline;
    copy->runs_length = 0;
    copy->runs_size = sizeof(copy->runs_inline) / sizeof(lxb_url_copy_run_t);
    copy->from = lexbor_plog_length(parser->log);

    buf = (lxb_char_t *) (copy + 1);

    len = p - data;
    memcpy(buf, data, len);

    p_buf = buf + len;
    removed = 0;

    for (;;) {
        do {
            removed += 1;
            p += 1;
        }
        while (p < end && (*p == '\n' || *p == '\r' || *p == '\t'));

        if (copy->runs_length == copy->runs_size) {
            status = lxb_url_copy_runs_grow(copy);
            if (status != LXB_STATUS_OK) {
                goto failed;
            }
        }

        copy->runs[copy->runs_length].offset = p_buf - buf;
        copy->runs[copy->runs_length].removed = removed;
        copy->runs_length += 1;

        if (LEXBOR_SWAR_IS_LITTLE_ENDIAN) {
            while (p + sizeof(size_t) <= end) {
                memcpy(&bytes, p, sizeof(size_t));
                memcpy(p_buf, &bytes, sizeof(size_t));

                matches = (bytes - LEXBOR_SWAR_REPEAT(0x0e)) & ~bytes
                          & LEXBOR_SWAR_REPEAT(0x80);

                if (matches != 0) {
                    len = ((((matches - 1) & LEXBOR_SWAR_ONES) * LEXBOR_SWAR_ONES)
                           >> (sizeof(size_t) * 8 - 8)) - 1;

                    p += len;
                    p_buf += len;
                    c = *p;

                    if (c == '\n' || c == '\r' || c == '\t') {
                        break;
                    }

                    p += 1;
                    p_buf += 1;
                    continue;
                }

                p += sizeof(size_t);
                p_buf += sizeof(size_t);
            }
        }

        while (p < end) {
            c = *p;

            if (c == '\n' || c == '\r' || c == '\t') {
                break;
            }

            *p_buf++ = c;
            p += 1;
        }

        if (p >= end) {
            break;
        }
    }

    if (copy->runs_length == copy->runs_size) {
        status = lxb_url_copy_runs_grow(copy);
        if (status != LXB_STATUS_OK) {
            goto failed;
        }
    }

    copy->runs[copy->runs_length].offset = SIZE_MAX;

    *length = p_buf - buf;
    copy->length = *length;

    buf[*length] = '\0';

    return buf;

failed:

    if (copy->runs != copy->runs_inline) {
        lexbor_free(copy->runs);
    }

    lexbor_free(copy);

    return NULL;
}


static const lxb_url_scheme_data_t *
lxb_url_scheme_find(const lxb_char_t *data, size_t length)
{
    const lxb_url_scheme_data_t *schm;

    for (size_t i = LXB_URL_SCHEMEL_TYPE__UNKNOWN + 1;
         i < lxb_url_scheme_length; i++)
    {
        schm = &lxb_url_scheme_res[i];

        if (schm->name.length == length) {
            if (lexbor_str_data_ncasecmp(schm->name.data, data, length)) {
                return schm;
            }
        }
    }

    return &lxb_url_scheme_res[LXB_URL_SCHEMEL_TYPE__UNKNOWN];
}

lxb_status_t
lxb_url_percent_encode_encoding(const lxb_char_t *data, size_t length,
                                lexbor_str_t *str, lexbor_mraw_t *mraw,
                                const uint8_t *url_map,
                                const lxb_encoding_data_t *encoding,
                                lxb_url_map_type_t enmap,
                                bool space_as_plus)
{
    return lxb_url_percent_encode_after_encoding(data, data + length, str, mraw,
                                                 NULL, url_map, encoding, enmap,
                                                 space_as_plus, false);
}

static lxb_status_t
lxb_url_percent_encode_bytes(const lxb_char_t *data, const lxb_char_t *end,
                             lexbor_str_t *str, lexbor_mraw_t *mraw,
                             const uint8_t *url_map, lxb_url_map_type_t enmap,
                             bool space_as_plus)
{
    lxb_char_t c, percent[3];

    percent[0] = '%';

    while (data < end) {
        c = *data++;

        if (space_as_plus && c == ' ') {
            if (lexbor_str_append_one(str, mraw, '+') == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }
        }
        else if (url_map[c] & enmap) {
            percent[1] = lexbor_str_res_char_to_two_hex_value[c][0];
            percent[2] = lexbor_str_res_char_to_two_hex_value[c][1];

            if (lexbor_str_append(str, mraw, percent, 3) == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }
        }
        else {
            if (lexbor_str_append_one(str, mraw, c) == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }
        }
    }

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_url_percent_encode_error(lxb_encoding_encode_t *encode, lxb_codepoint_t cp,
                             lexbor_str_t *str, lexbor_mraw_t *mraw,
                             const uint8_t *url_map, lxb_url_map_type_t enmap,
                             bool space_as_plus)
{
    size_t size;
    lxb_status_t status;
    lxb_char_t *buf, buffer[24];

    static const lexbor_str_t esc_str = lexbor_str("%26%23");
    static const lexbor_str_t semicolon_str = lexbor_str("%3B");

    buf = buffer;

    (void) lxb_encoding_encode_error_single(encode, &buf,
                                            buffer + sizeof(buffer), cp, &cp);

    status = lxb_url_percent_encode_bytes(buffer, buf, str, mraw, url_map,
                                          enmap, space_as_plus);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    size = lexbor_conv_int64_to_data((int64_t) cp, buffer, sizeof(buffer));

    if (lexbor_str_append(str, mraw, esc_str.data, esc_str.length) == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    if (lexbor_str_append(str, mraw, buffer, size) == NULL) {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    if (lexbor_str_append(str, mraw, semicolon_str.data,
                          semicolon_str.length) == NULL)
    {
        return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
    }

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_url_percent_encode_after_encoding(const lxb_char_t *data,
                                      const lxb_char_t *end, lexbor_str_t *str,
                                      lexbor_mraw_t *mraw, lxb_url_room_t *room,
                                      const uint8_t *url_map,
                                      const lxb_encoding_data_t *encoding,
                                      lxb_url_map_type_t enmap,
                                      bool space_as_plus, bool well_formed)
{
    int8_t len;
    size_t length;
    lxb_status_t status;
    lxb_codepoint_t cp;
    const lxb_char_t *p, *pb;
    lxb_encoding_encode_t encode;
    lxb_char_t c, buffer[128], percent[3];
    lxb_char_t *buf = buffer;
    const lxb_char_t *buf_end = buf + sizeof(buffer);

    if (lxb_url_output_encoding(encoding->encoding) == LXB_ENCODING_UTF_8) {
        return lxb_url_percent_encode_after_utf_8(data, end, str, mraw, room,
                                                  url_map, enmap,
                                                  space_as_plus, well_formed);
    }

    lxb_url_encoding_init(encoding, &encode);

    p = data;
    length = end - p;

    /* Only valid for UTF-8. */

    while (p < end) {
        if (url_map[*p++] & enmap) {
            length += 2;
        }
    }

    status = lxb_url_str_reserve(str, mraw, room, length + 1);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    p = data;
    percent[0] = '%';

    while (p < end) {
        cp = lxb_url_decode_utf_8(&p, end);
        if (cp == LXB_ENCODING_DECODE_ERROR) {
            cp = LXB_ENCODING_REPLACEMENT_CODEPOINT;
        }

        len = encoding->encode_single(&encode, &buf, buf_end, cp);

        if (len < LXB_ENCODING_ENCODE_OK) {
            if (room != NULL) {
                status = lxb_url_str_reserve(str, mraw, room,
                                             LXB_URL_ENCODE_ERROR_SIZE);
                if (status != LXB_STATUS_OK) {
                    return status;
                }
            }

            status = lxb_url_percent_encode_error(&encode, cp, str, mraw,
                                                  url_map, enmap,
                                                  space_as_plus);
            if (status != LXB_STATUS_OK) {
                return status;
            }

            continue;
        }

    iso_2022_jp:

        if (room != NULL) {
            status = lxb_url_str_reserve(str, mraw, room,
                                         (buf - buffer) * 3 + 1);
            if (status != LXB_STATUS_OK) {
                return status;
            }
        }

        pb = buffer;

        while (pb < buf) {
            c = *pb;

            if (space_as_plus && c == ' ') {
                pb += 1;

                if (lexbor_str_append_one(str, mraw, '+') == NULL) {
                    return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                }
            }
            else if (url_map[c] & enmap) {
                percent[1] = lexbor_str_res_char_to_two_hex_value[c][0];
                percent[2] = lexbor_str_res_char_to_two_hex_value[c][1];

                if (lexbor_str_append(str, mraw, percent, 3) == NULL) {
                    return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                }
            }
            else {
                if (lexbor_str_append_one(str, mraw, c) == NULL) {
                    return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                }
            }

            pb++;
        }

        buf = buffer;
    }

    if (encoding->encoding == LXB_ENCODING_ISO_2022_JP) {
        len = lxb_encoding_encode_iso_2022_jp_eof_single(&encode,
                                                         &buf, buf_end);
        if (len != 0) {
            goto iso_2022_jp;
        }
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_url_percent_encode_utf_8(const lxb_char_t *data, size_t length,
                             lexbor_str_t *str, lexbor_mraw_t *mraw,
                             const uint8_t *url_map, lxb_url_map_type_t enmap,
                             bool space_as_plus)
{
    return lxb_url_percent_encode_after_utf_8(data, data + length, str, mraw,
                                              NULL, url_map, enmap,
                                              space_as_plus, false);
}

lxb_inline lxb_char_t *
lxb_url_percent_encode_byte(lxb_char_t *pd, lxb_char_t c,
                            const uint8_t *url_map, lxb_url_map_type_t enmap,
                            bool space_as_plus)
{
    if (space_as_plus && c == ' ') {
        *pd++ = '+';
    }
    else if (url_map[c] & enmap) {
        *pd++ = '%';
        *pd++ = lexbor_str_res_char_to_two_hex_value[c][0];
        *pd++ = lexbor_str_res_char_to_two_hex_value[c][1];
    }
    else {
        *pd++ = c;
    }

    return pd;
}

static lxb_status_t
lxb_url_percent_encode_after_utf_8(const lxb_char_t *data,
                                   const lxb_char_t *end, lexbor_str_t *str,
                                   lexbor_mraw_t *mraw, lxb_url_room_t *room,
                                   const uint8_t *url_map,
                                   lxb_url_map_type_t enmap,
                                   bool space_as_plus, bool well_formed)
{
    size_t length;
    lxb_status_t status;
    lxb_codepoint_t cp;
    const lxb_char_t *p, *seq, *seq_end;
    lxb_char_t *pd;

    p = data;
    length = end - p;

    if (well_formed) {
        while (p < end) {
            if (url_map[*p++] & enmap) {
                length += 2;
            }
        }
    }
    else {
        well_formed = true;

        while (p < end) {
            if (*p < 0x80) {
                if (url_map[*p++] & enmap) {
                    length += 2;
                }

                continue;
            }

            seq = p;
            seq_end = p;

            cp = lxb_url_decode_utf_8_seq(&seq_end, end);

            p = seq_end;

            if (cp == LXB_ENCODING_DECODE_ERROR) {
                well_formed = false;
                length -= seq_end - seq;

                seq = lxb_url_replacement;
                seq_end = seq + sizeof(lxb_url_replacement);

                length += sizeof(lxb_url_replacement);
            }

            while (seq < seq_end) {
                if (url_map[*seq++] & enmap) {
                    length += 2;
                }
            }
        }
    }

    status = lxb_url_str_reserve(str, mraw, room, length + 1);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    pd = &str->data[str->length];

    if (well_formed) {
        p = data;

        while (p < end) {
            pd = lxb_url_percent_encode_byte(pd, *p++, url_map, enmap,
                                             space_as_plus);
        }
    }
    else {
        pd = lxb_url_percent_encode_ill_formed(pd, data, end, url_map, enmap,
                                               space_as_plus);
    }

    *pd = '\0';
    str->length += pd - &str->data[str->length];

    return LXB_STATUS_OK;
}

static lxb_char_t *
lxb_url_percent_encode_ill_formed(lxb_char_t *pd, const lxb_char_t *p,
                                  const lxb_char_t *end, const uint8_t *url_map,
                                  lxb_url_map_type_t enmap, bool space_as_plus)
{
    lxb_codepoint_t cp;
    const lxb_char_t *seq, *seq_end;

    while (p < end) {
        if (*p < 0x80) {
            pd = lxb_url_percent_encode_byte(pd, *p++, url_map, enmap,
                                             space_as_plus);
            continue;
        }

        seq = p;
        seq_end = p;

        cp = lxb_url_decode_utf_8_seq(&seq_end, end);

        p = seq_end;

        if (cp == LXB_ENCODING_DECODE_ERROR) {
            seq = lxb_url_replacement;
            seq_end = seq + sizeof(lxb_url_replacement);
        }

        while (seq < seq_end) {
            pd = lxb_url_percent_encode_byte(pd, *seq++, url_map, enmap,
                                             space_as_plus);
        }
    }

    return pd;
}

const uint8_t *
lxb_url_get_percent_encoding_map(void)
{
    return lxb_url_map;
}

lxb_inline void
lxb_url_domain_label(lxb_url_domain_t *dm, const lxb_char_t *end)
{
    size_t length;
    const lxb_char_t *p;

    p = dm->label;
    length = end - p;
    dm->label = end + 1;

    if (length == 0 || length > LXB_URL_LABEL_MAX || p[0] == '-'
        || end[-1] == '-')
    {
        dm->valid = false;
    }
    else if (length > 3 && p[2] == '-' && p[3] == '-') {
        if (p[0] != 'x' || p[1] != 'n' || !dm->valid
            || lxb_unicode_idna_ace_label(p + 4, length - 4,
                                          LXB_URL_IDNA_STRICT_FLAGS,
                                          &dm->bidi) != LXB_STATUS_OK)
        {
            dm->valid = false;
        }
    }
    else if (p[0] <= '9') {
        dm->bidi.failed = true;

        if (dm->bidi.rtl) {
            dm->valid = false;
        }
    }
}

static void
lxb_url_host_lowercase(lexbor_str_t *domain, const lxb_char_t *data,
                       const lxb_char_t *end, lxb_url_domain_t *dm)
{
    lxb_char_t c, *dp;

    dp = domain->data;
    domain->length = end - data;

    while (true) {
        while (data < end) {
            c = lxb_url_map_domain_ldh[*data];

            if (c == 0x00) {
                break;
            }

            *dp++ = c;
            data += 1;
        }

        if (data >= end) {
            break;
        }

        c = *data;

        if (c == '.') {
            lxb_url_domain_label(dm, dp);
        }
        else {
            c = lxb_url_map_domain_lowercase[c];

            if (c == 0x00) {
                dm->forbidden = true;
                return;
            }

            dm->valid = false;
        }

        *dp++ = c;
        data += 1;
    }

    *dp = '\0';
}

static bool
lxb_url_host_forbidden(const lexbor_str_t *domain)
{
    const lxb_char_t *p, *end;

    p = domain->data;
    end = p + domain->length;

    while (p < end) {
        if (lxb_url_map_domain_lowercase[*p] == 0x00) {
            return true;
        }

        p += 1;
    }

    return false;
}

static lxb_status_t
lxb_url_host_log_append(lxb_url_parser_t *parser, lxb_url_host_pos_t *hp,
                        const lxb_char_t *pos, lxb_url_error_type_t type)
{
    size_t offset, decoded;
    const lxb_char_t *p;

    if (hp->opt & LXB_URL_HOST_OPT_IDNA) {
        return lxb_url_log_append(parser, hp->data, type);
    }

    offset = pos - hp->domain;

    if (!(hp->opt & LXB_URL_HOST_OPT_DECODE)) {
        return lxb_url_log_append(parser, hp->data + offset, type);
    }

    p = hp->p;
    decoded = hp->decoded;

    if (offset < decoded) {
        p = hp->data;
        decoded = 0;
    }

    while (decoded < offset) {
        p += (*p == '%') ? 3 : 1;
        decoded += 1;
    }

    hp->p = p;
    hp->decoded = decoded;

    return lxb_url_log_append(parser, p, type);
}

static lxb_status_t
lxb_url_host_to_ascii(lxb_url_parser_t *parser, lexbor_str_t *domain,
                      lexbor_mraw_t *mraw, lxb_url_room_t *room,
                      const lxb_char_t *pos)
{
    lxb_status_t status;
    lxb_url_idna_ctx_t context;

    if (parser->idna == NULL) {
        parser->idna = lxb_unicode_idna_create();
        status = lxb_unicode_idna_init(parser->idna);
        if (status != LXB_STATUS_OK) {
            parser->idna = lxb_unicode_idna_destroy(parser->idna, true);
            return status;
        }
    }

    context.str = domain;
    context.mraw = mraw;
    context.room = room;

    status = lxb_unicode_idna_to_ascii(parser->idna,
                                       domain->data, domain->length,
                                       lxb_url_host_idna_cb, &context,
                                       LXB_URL_IDNA_STRICT_FLAGS);

    lxb_unicode_idna_clean(parser->idna);

    if (status == LXB_STATUS_OK
        || status == LXB_STATUS_ERROR_MEMORY_ALLOCATION)
    {
        return status;
    }

    status = lxb_url_log_append(parser, pos,
                                LXB_URL_ERROR_TYPE_DOMAIN_TO_ASCII);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    status = lxb_unicode_idna_to_ascii(parser->idna,
                                       domain->data, domain->length,
                                       lxb_url_host_idna_cb, &context,
                                       LXB_URL_IDNA_FLAGS);

    lxb_unicode_idna_clean(parser->idna);

    return status;
}

static lxb_status_t
lxb_url_host_parse(lxb_url_parser_t *parser, const lxb_char_t *data,
                   const lxb_char_t *end, lxb_url_host_t *host,
                   lexbor_mraw_t *mraw, lxb_url_host_opt_t opt,
                   lxb_url_room_t *room)
{
    uint32_t ipv4;
    lxb_status_t status;
    lexbor_str_t *domain;
    lxb_url_host_pos_t hp;
    lxb_url_domain_t dm;
    const lxb_char_t *domain_end;

    if (data < end && *data == '[') {
        if (end[-1] != ']') {
            status = lxb_url_log_append(parser, &end[-1],
                                        LXB_URL_ERROR_TYPE_IPV6_UNCLOSED);
            if (status != LXB_STATUS_OK) {
                return status;
            }

            return LXB_STATUS_ERROR_UNEXPECTED_DATA;
        }

        data += 1;
        end -= 1;

        status = lxb_url_ipv6_parse(parser, data, end, host->u.ipv6);
        if (status != LXB_STATUS_OK) {
            return status;
        }

        host->type = LXB_URL_HOST_TYPE_IPV6;

        return LXB_STATUS_OK;
    }

    if (opt & LXB_URL_HOST_OPT_NOT_SPECIAL) {
        return lxb_url_opaque_host_parse(parser, data, end, host, mraw, room);
    }

    domain = &host->u.domain;

    lxb_url_room_open(room, domain);

    dm.valid = true;
    dm.forbidden = false;
    dm.bidi.rtl = false;
    dm.bidi.failed = false;

    if (opt & LXB_URL_HOST_OPT_DECODE) {
        status = lxb_url_percent_decode(data, end, domain, mraw, room, &opt,
                                        &dm);
        if (status != LXB_STATUS_OK) {
            goto failed;
        }
    }
    else {
        status = lxb_url_str_reserve(domain, mraw, room, (end - data) + 1);
        if (status != LXB_STATUS_OK) {
            goto failed;
        }

        if (opt & LXB_URL_HOST_OPT_IDNA) {
            domain->length = end - data;

            memcpy(domain->data, data, domain->length);
            domain->data[domain->length] = '\0';
        }
        else {
            dm.label = domain->data;
            lxb_url_host_lowercase(domain, data, end, &dm);
        }
    }

    if (opt & LXB_URL_HOST_OPT_IDNA) {
        status = lxb_url_host_to_ascii(parser, domain, mraw, room, data);
        if (status != LXB_STATUS_OK) {
            goto failed;
        }

        dm.forbidden = lxb_url_host_forbidden(domain);
    }
    else {
        if (!dm.forbidden) {
            lxb_url_domain_label(&dm, domain->data + domain->length);
        }

        if (!dm.valid || dm.forbidden || domain->length > LXB_URL_DOMAIN_MAX) {
            status = lxb_url_log_append(parser, data,
                                        LXB_URL_ERROR_TYPE_DOMAIN_TO_ASCII);
            if (status != LXB_STATUS_OK) {
                goto failed;
            }
        }
    }

    if (domain->length == 0 || dm.forbidden) {
        status = LXB_STATUS_ERROR_UNEXPECTED_DATA;
        goto failed;
    }

    domain_end = domain->data + domain->length;

    if (lxb_url_is_ipv4(parser, domain->data, domain_end)) {
        hp.data = data;
        hp.domain = domain->data;
        hp.p = data;
        hp.decoded = 0;
        hp.opt = opt;

        status = lxb_url_ipv4_parse(parser, domain->data, domain_end, &ipv4,
                                    &hp);

        lxb_url_str_destroy(room, domain);

        if (status != LXB_STATUS_OK) {
            return status;
        }

        host->u.ipv4 = ipv4;
        host->type = LXB_URL_HOST_TYPE_IPV4;

        return status;
    }

    host->type = LXB_URL_HOST_TYPE_DOMAIN;

    lxb_url_room_cut(room, domain);

    return LXB_STATUS_OK;

failed:

    lxb_url_str_destroy(room, domain);

    return status;
}

static lxb_status_t
lxb_url_host_idna_cb(const lxb_char_t *data, size_t len, void *ctx)
{
    lxb_status_t status;
    lxb_url_idna_ctx_t *idna = ctx;

    idna->str->length = 0;

    status = lxb_url_str_reserve(idna->str, idna->mraw, idna->room, len + 1);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    memcpy(idna->str->data, data, len);

    idna->str->length = len;
    idna->str->data[len] = 0x00;

    return LXB_STATUS_OK;
}

lxb_inline lxb_status_t
lxb_url_ipv4_append(lxb_url_parser_t *parser, const lxb_char_t *data,
                    const lxb_char_t *end, uint64_t *ipv,
                    const lxb_char_t **out_of, unsigned i,
                    lxb_url_host_pos_t *hp)
{
    lxb_status_t status;
    lxb_url_error_type_t type;

    status = lxb_url_ipv4_number_parse(data, end, &ipv[i]);

    if (status != LXB_STATUS_OK) {
        if (status == LXB_STATUS_ERROR) {
            type = LXB_URL_ERROR_TYPE_IPV4_NON_NUMERIC_PART;
            goto failed;
        }

        status = lxb_url_host_log_append(parser, hp, data,
                                    LXB_URL_ERROR_TYPE_IPV4_NON_DECIMAL_PART);
        if (status != LXB_STATUS_OK) {
            return status;
        }
    }

    if (ipv[i] > 255 && *out_of == NULL) {
        *out_of = data;
    }

    return LXB_STATUS_OK;

failed:

    status = lxb_url_host_log_append(parser, hp, data, type);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    return LXB_STATUS_ERROR_UNEXPECTED_DATA;
}

static lxb_status_t
lxb_url_ipv4_parse(lxb_url_parser_t *parser, const lxb_char_t *data,
                   const lxb_char_t *end, uint32_t *ipv4,
                   lxb_url_host_pos_t *hp)
{
    uint32_t ip;
    uint64_t parts[5];
    unsigned i;
    lxb_status_t status;
    const lxb_char_t *p, *begin, *out_of;
    lxb_url_error_type_t type;

    static const uint64_t st[] = {0, 256, 65536, 16777216, 4294967296, 0};

    if (data >= end) {
        return LXB_STATUS_ERROR;
    }

    i = 0;
    p = data;
    begin = data;
    out_of = NULL;

    /* Let's make the compiler happy. */

    parts[0] = 0;

    while (p < end) {
        if (*p == '.') {
            if (i == 4) {
                type = LXB_URL_ERROR_TYPE_IPV4_TOO_MANY_PARTS;
                goto failed;
            }

            status = lxb_url_ipv4_append(parser, begin, p, parts, &out_of,
                                         ++i, hp);
            if (status != LXB_STATUS_OK) {
                return status;
            }

            begin = p + 1;
        }

        p += 1;
    }

    if (begin < p) {
        if (i == 4) {
            type = LXB_URL_ERROR_TYPE_IPV4_TOO_MANY_PARTS;
            goto failed;
        }

        status = lxb_url_ipv4_append(parser, begin, p, parts, &out_of,
                                         ++i, hp);
        if (status != LXB_STATUS_OK) {
            return status;
        }
    }
    else if (p[-1] == '.') {
        status = lxb_url_host_log_append(parser, hp, begin,
                                    LXB_URL_ERROR_TYPE_IPV4_EMPTY_PART);
        if (status != LXB_STATUS_OK) {
            return status;
        }
    }

    if (out_of != NULL) {
        status = lxb_url_host_log_append(parser, hp, out_of,
                                    LXB_URL_ERROR_TYPE_IPV4_OUT_OF_RANGE_PART);
        if (status != LXB_STATUS_OK) {
            return status;
        }
    }

    if (parts[i] >= st[5 - i]) {
        return LXB_STATUS_ERROR_OVERFLOW;
    }

    ip = (uint32_t) parts[i--];

    for (unsigned j = 1; j <= i; j++)  {
        if (parts[j] > 255) {
            return LXB_STATUS_ERROR_OVERFLOW;
        }

        ip += parts[j] * st[3 - (j - 1)];
    }

    *ipv4 = ip;

    return LXB_STATUS_OK;

failed:

    status = lxb_url_host_log_append(parser, hp, begin, type);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    return LXB_STATUS_ERROR_UNEXPECTED_DATA;
}

static lxb_status_t
lxb_url_ipv4_number_parse(const lxb_char_t *data,
                          const lxb_char_t *end, uint64_t *num)
{
    uint64_t n;
    unsigned r;
    lxb_char_t c;
    lxb_status_t status;
    const lxb_char_t *str_map;

    if (data >= end) {
        goto failed;
    }

    r = 10;
    str_map = lexbor_str_res_map_num;
    status = LXB_STATUS_OK;

    if (data + 1 < end) {
        if (data[0] == '0') {
            if ((data[1] == 'x' || data[1] == 'X')) {
                data += 2;
                r = 16;
                str_map = lexbor_str_res_map_hex;
            }
            else {
                data += 1;
                r = 8;
                str_map = lxb_url_map_num_8;
            }

            if (data >= end) {
                *num = 0;
                return LXB_STATUS_WARNING;
            }

            status = LXB_STATUS_WARNING;
        }
    }

    n = 0;

    while (data < end) {
        c = *data++;

        if (str_map[c] == 0xff) {
            goto failed;
        }

        if (n <= UINT32_MAX) {
            n = str_map[c] + n * r;
        }
    }

    *num = n;

    return status;

failed:

    *num = 0;

    return LXB_STATUS_ERROR;
}

static bool
lxb_url_is_ipv4(lxb_url_parser_t *parser, const lxb_char_t *data,
                const lxb_char_t *end)
{
    bool isit, first;
    uint64_t num;
    lxb_char_t c;
    lxb_status_t status;
    const lxb_char_t *p = end;

    if (data >= end) {
        return false;
    }

    isit = true;
    first = true;

    do {
        p -= 1;
        c = *p;

        if (lexbor_str_res_map_hex[c] == 0xff) {
            if (c == '.') {
                if (p == end - 1) {
                    if (first) {
                        end = p;
                        first = false;
                        continue;
                    }

                    return false;
                }

                p += 1;
                break;
            }
            else if (c != 'x' && c != 'X') {
                return false;
            }
        }

        if (c < '0' || c > '9') {
            isit = false;
        }
    }
    while (p > data);

    if (p == end) {
        return false;
    }

    if (isit) {
        return true;
    }

    if (*p < '0' || *p > '9') {
        return false;
    }

    status = lxb_url_ipv4_number_parse(p, end, &num);

    return status != LXB_STATUS_ERROR;
}

lxb_status_t
lxb_url_parse_host_ipv6(lxb_url_parser_t *parser, const lxb_char_t *data,
                        size_t length, uint16_t *ipv6)
{
    lxb_status_t status;
    lxb_url_parser_t self_parser;

    if (parser == NULL) {
        parser = &self_parser;

        parser->log = NULL;
        parser->idna = NULL;
    }

    if (data < data + length && *data == '[') {
        if (data[length - 1] != ']') {
            (void) lxb_url_log_append(parser, &data[length - 1],
                                      LXB_URL_ERROR_TYPE_IPV6_UNCLOSED);

            status = LXB_STATUS_ERROR_UNEXPECTED_DATA;

            goto done;
        }

        data += 1;
        length -= 2;
    }

    status = lxb_url_ipv6_parse(parser, data, data + length, ipv6);

done:

    if (parser == &self_parser) {
        lxb_url_parser_destroy(parser, false);
    }

    return status;
}

static lxb_status_t
lxb_url_ipv6_parse(lxb_url_parser_t *parser, const lxb_char_t *data,
                   const lxb_char_t *end, uint16_t *ipv6)
{
    size_t i, idx;
    uint16_t *piece, *compress, num, swap;
    lxb_char_t c;
    lxb_status_t status;
    const lxb_char_t *p;
    lxb_url_error_type_t err_type;

    memset(ipv6, 0x00, sizeof(uint16_t) * 8);

    piece = ipv6;
    compress = NULL;
    p = data;

    if (p >= end) {
        goto done;
    }

    if (*p == ':') {
        if (p + 1 >= end || p[1] != ':') {
            p = (p + 1 >= end) ? p : &p[1];

            err_type = LXB_URL_ERROR_TYPE_IPV6_INVALID_COMPRESSION;
            goto failed;
        }

        p += 2;

        piece += 1;
        compress = piece;
    }

    while (p < end) {
        if (piece == &ipv6[8]) {
            err_type = LXB_URL_ERROR_TYPE_IPV6_TOO_MANY_PIECES;
            goto failed;
        }

        if (*p == ':') {
            if (compress != NULL) {
                err_type = LXB_URL_ERROR_TYPE_IPV6_MULTIPLE_COMPRESSION;
                goto failed;
            }

            p += 1;

            piece += 1;
            compress = piece;

            continue;
        }

        num = 0;
        i = 0;

        while (i < 4 && p < end) {
            c = lexbor_str_res_map_hex[*p];
            if (c == 0xff) {
                break;
            }

            num = num << 4 | c;

            p += 1;
            i += 1;
        }

        if (p >= end) {
            *piece++ = num;
            break;
        }

        if (*p == '.') {
            if (i == 0) {
                err_type = LXB_URL_ERROR_TYPE_IPV4_IN_IPV6_INVALID_CODE_POINT;
                goto failed;
            }

            p -= i;

            if (piece > &ipv6[6]) {
                err_type = LXB_URL_ERROR_TYPE_IPV4_IN_IPV6_TOO_MANY_PIECES;
                goto failed;
            }

            status = lxb_url_ipv4_in_ipv6_parse(parser, &p, end, &piece);
            if (status != LXB_STATUS_OK) {
                return status;
            }

            break;
        }

        if (*p == ':') {
            p += 1;

            if (p >= end) {
                err_type = LXB_URL_ERROR_TYPE_IPV6_INVALID_CODE_POINT;
                goto failed;
            }
        }
        else if (p < end) {
            err_type = LXB_URL_ERROR_TYPE_IPV6_INVALID_CODE_POINT;
            goto failed;
        }

        *piece++ = num;
    }

done:

    if (compress != NULL) {
        num = piece - compress;
        i = 7;

        while (i != 0 && num > 0) {
            idx = (compress - ipv6) + num - 1;
            swap = ipv6[idx];

            ipv6[idx] = ipv6[i];
            ipv6[i] = swap;

            i -= 1;
            num -= 1;
        }
    }
    else if (piece - ipv6 != 8) {
        err_type = LXB_URL_ERROR_TYPE_IPV6_TOO_FEW_PIECES;
        goto failed;
    }

    return LXB_STATUS_OK;

failed:

    status = lxb_url_log_append(parser, p, err_type);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    return LXB_STATUS_ERROR_UNEXPECTED_DATA;
}

static lxb_status_t
lxb_url_ipv4_in_ipv6_parse(lxb_url_parser_t *parser, const lxb_char_t **data,
                           const lxb_char_t *end, uint16_t **pieces)
{
    int16_t ipv4;
    uint16_t *piece;
    lxb_char_t c;
    lxb_status_t status;
    unsigned int seen;
    const lxb_char_t *p;
    lxb_url_error_type_t err_type;

    piece = *pieces;
    seen = 0;
    p = *data;

    while (p < end) {
        ipv4 = -1;

        if (seen > 0) {
            if (*p == '.' && seen < 4) {
                p += 1;

                if (p >= end) {
                    break;
                }
            }
            else {
                err_type = LXB_URL_ERROR_TYPE_IPV4_IN_IPV6_INVALID_CODE_POINT;
                goto failed;
            }
        }

        do {
            c = *p;

            if (c < '0' || c > '9') {
                if (ipv4 == -1) {
                    err_type = LXB_URL_ERROR_TYPE_IPV4_IN_IPV6_INVALID_CODE_POINT;
                    goto failed;
                }

                break;
            }

            if (ipv4 == -1) {
                ipv4 = lexbor_str_res_map_num[c];
            }
            else if (ipv4 == 0) {
                err_type = LXB_URL_ERROR_TYPE_IPV4_IN_IPV6_INVALID_CODE_POINT;
                goto failed;
            }
            else {
                ipv4 = ipv4 * 10 + lexbor_str_res_map_num[c];
            }

            if (ipv4 > 255) {
                err_type = LXB_URL_ERROR_TYPE_IPV4_IN_IPV6_OUT_OF_RANGE_PART;
                goto failed;
            }

            p += 1;
        }
        while (p < end);

        *piece = *piece * 0x100 + ipv4;

        seen += 1;

        if (seen == 2 || seen == 4) {
            piece += 1;
        }
    }

    if (seen != 4) {
        err_type = LXB_URL_ERROR_TYPE_IPV4_IN_IPV6_TOO_FEW_PARTS;
        goto failed;
    }

    *pieces = piece;
    *data = p;

    return LXB_STATUS_OK;

failed:

    status = lxb_url_log_append(parser, p, err_type);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    return LXB_STATUS_ERROR_UNEXPECTED_DATA;
}

static lxb_status_t
lxb_url_opaque_host_parse(lxb_url_parser_t *parser, const lxb_char_t *data,
                          const lxb_char_t *end, lxb_url_host_t *host,
                          lexbor_mraw_t *mraw, lxb_url_room_t *room)
{
    bool ascii;
    lxb_char_t c;
    lxb_status_t status;
    const lxb_char_t *p;

    if (data == end) {
        lxb_url_host_clear(room, host);
        return LXB_STATUS_OK;
    }

    p = data;
    ascii = true;

    while (p < end) {
        c = *p++;

        if (c >= 0x80) {
            ascii = false;
        }
        else if (lxb_url_map_forbidden_host_cp[c] != 0xff) {
            status = lxb_url_log_append(parser, p - 1,
                                   LXB_URL_ERROR_TYPE_HOST_INVALID_CODE_POINT);
            if (status != LXB_STATUS_OK) {
                return status;
            }

            return LXB_STATUS_ERROR_UNEXPECTED_DATA;
        }
    }

    lxb_url_room_open(room, &host->u.opaque);

    status = lxb_url_percent_encode_after_utf_8(data, end, &host->u.opaque,
                                                mraw, room, lxb_url_map,
                                                LXB_URL_MAP_C0, false, ascii);
    if (status != LXB_STATUS_OK) {
        lxb_url_str_destroy(room, &host->u.opaque);
        return status;
    }

    host->type = LXB_URL_HOST_TYPE_OPAQUE;

    lxb_url_room_cut(room, &host->u.opaque);

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_url_percent_decode(const lxb_char_t *data, const lxb_char_t *end,
                       lexbor_str_t *str, lexbor_mraw_t *mraw,
                       lxb_url_room_t *room, lxb_url_host_opt_t *opt,
                       lxb_url_domain_t *dm)
{
    lxb_char_t c, lc, *dp;
    lxb_status_t status;
    const lxb_char_t *p;

    status = lxb_url_str_reserve(str, mraw, room, (end - data) + 1);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    p = data;
    dp = str->data;
    dm->label = dp;

    while (p < end) {
        c = *p++;

        if (c != '%') {
            lc = lxb_url_map_domain_ldh[c];

            if (lc != 0x00) {
                *dp++ = lc;
                continue;
            }
        }
        else if (p + 2 <= end
                 && lexbor_str_res_map_hex[p[0]] != 0xff
                 && lexbor_str_res_map_hex[p[1]] != 0xff)
        {
            c = lexbor_str_res_map_hex[p[0]] << 4 | lexbor_str_res_map_hex[p[1]];
            p += 2;

            if (c >= 0x80) {
                *opt |= LXB_URL_HOST_OPT_IDNA;
            }
        }

        lc = lxb_url_map_domain_lowercase[c];

        if (lc == 0x00) {
            dm->forbidden = true;
            lc = c;
        }
        else if (c == '.') {
            lxb_url_domain_label(dm, dp);
        }
        else if (lxb_url_map_domain_ldh[c] == 0x00) {
            dm->valid = false;
        }

        *dp++ = lc;
    }

    *dp = '\0';
    str->length = dp - str->data;

    return LXB_STATUS_OK;
}

lxb_inline lxb_char_t
lxb_url_percent_decode_plus_char(const lxb_char_t **data,
                                 const lxb_char_t *end)
{
    lxb_char_t c;
    const lxb_char_t *p;

    p = *data;
    c = *p++;

    if (c == '%') {
        if (p + 2 <= end && lexbor_str_res_map_hex[p[0]] != 0xff
            && lexbor_str_res_map_hex[p[1]] != 0xff)
        {
            c = lexbor_str_res_map_hex[p[0]] << 4
                | lexbor_str_res_map_hex[p[1]];
            p += 2;
        }
    }
    else if (c == '+') {
        c = ' ';
    }

    *data = p;

    return c;
}

static lxb_char_t *
lxb_url_percent_decode_replacement(lexbor_str_t *str, lexbor_mraw_t *mraw,
                                   lxb_char_t *dp, size_t rest)
{
    size_t length, size;
    lxb_char_t *data;

    length = dp - str->data;

    if (rest > SIZE_MAX - length - 4) {
        return NULL;
    }

    size = length + rest + 4;

    if (size > lexbor_str_size(str)) {
        if (lexbor_str_size(str) <= SIZE_MAX / 2
            && size < lexbor_str_size(str) * 2)
        {
            size = lexbor_str_size(str) * 2;
        }

        data = lexbor_str_realloc(str, mraw, size);
        if (data == NULL) {
            return NULL;
        }

        dp = data + length;
    }

    *dp++ = 0xEF;
    *dp++ = 0xBF;
    *dp++ = 0xBD;

    return dp;
}

static lxb_status_t
lxb_url_percent_decode_plus_utf_8(const lxb_char_t *p, const lxb_char_t *end,
                                  lexbor_str_t *str, lexbor_mraw_t *mraw,
                                  lxb_char_t *dp, lxb_char_t c)
{
    size_t need;
    lxb_char_t lower, upper, *seq;

    goto again;

    while (p < end) {
        c = lxb_url_percent_decode_plus_char(&p, end);

    again:

        if (c < 0x80) {
            *dp++ = c;
            continue;
        }

        lower = 0x80;
        upper = 0xBF;

        if (c >= 0xC2 && c <= 0xDF) {
            need = 1;
        }
        else if (c >= 0xE0 && c <= 0xEF) {
            if (c == 0xE0) {
                lower = 0xA0;
            }
            else if (c == 0xED) {
                upper = 0x9F;
            }

            need = 2;
        }
        else if (c >= 0xF0 && c <= 0xF4) {
            if (c == 0xF0) {
                lower = 0x90;
            }
            else if (c == 0xF4) {
                upper = 0x8F;
            }

            need = 3;
        }
        else {
            dp = lxb_url_percent_decode_replacement(str, mraw, dp, end - p);
            if (dp == NULL) {
                return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            }

            continue;
        }

        seq = dp;
        *dp++ = c;

        do {
            if (p >= end) {
                dp = lxb_url_percent_decode_replacement(str, mraw, seq, 0);
                if (dp == NULL) {
                    return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                }

                break;
            }

            c = lxb_url_percent_decode_plus_char(&p, end);

            if (c < lower || c > upper) {
                dp = lxb_url_percent_decode_replacement(str, mraw, seq,
                                                        (end - p) + 1);
                if (dp == NULL) {
                    return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                }

                goto again;
            }

            *dp++ = c;

            lower = 0x80;
            upper = 0xBF;
            need -= 1;
        }
        while (need != 0);
    }

    *dp = '\0';
    str->length = dp - str->data;

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_url_percent_decode_plus(const lxb_char_t *data, const lxb_char_t *end,
                            lexbor_str_t *str, lexbor_mraw_t *mraw)
{
    lxb_char_t c, *dp;
    lxb_status_t status;
    const lxb_char_t *p;

    status = lxb_url_str_init(str, mraw, (end - data) + 1);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    p = data;
    dp = str->data;

    while (p < end) {
        c = lxb_url_percent_decode_plus_char(&p, end);

        if (c >= 0x80) {
            return lxb_url_percent_decode_plus_utf_8(p, end, str, mraw, dp, c);
        }

        *dp++ = c;
    }

    *dp = '\0';
    str->length = dp - str->data;

    return LXB_STATUS_OK;
}

lxb_inline size_t
lxb_url_blocks_add(lexbor_mraw_t *mraw, lxb_char_t **blocks, size_t count,
                   lxb_char_t *data)
{
    size_t i;

    if (data == NULL) {
        return count;
    }

    for (i = 0; i < count; i++) {
        if (lexbor_mraw_join(mraw, blocks[i], data)) {
            return count;
        }
    }

    blocks[count] = data;

    return count + 1;
}

lxb_inline lxb_char_t *
lxb_url_block_next(lxb_char_t *next, const lexbor_str_t *str, size_t *count)
{
    if (str->data == NULL) {
        return next;
    }

    if (str->data != next) {
        return NULL;
    }

    *count += 1;

    return next + lexbor_mraw_data_size(next) + lexbor_mraw_meta_size();
}

static lxb_char_t *
lxb_url_strings_free(lxb_url_t *url)
{
    size_t count;
    lexbor_mraw_t *mraw;
    lxb_char_t *data, *next, *blocks[LXB_URL_STRINGS];

    mraw = url->mraw;
    data = url->scheme.name.data;

    if (data != NULL) {
        count = 0;

        next = data + lexbor_mraw_data_size(data) + lexbor_mraw_meta_size();
        next = lxb_url_block_next(next, &url->username, &count);
        next = lxb_url_block_next(next, &url->password, &count);

        if (url->host.type == LXB_URL_HOST_TYPE_DOMAIN
            || url->host.type == LXB_URL_HOST_TYPE_OPAQUE)
        {
            next = lxb_url_block_next(next, &url->host.u.domain, &count);
        }

        next = lxb_url_block_next(next, &url->path.str, &count);
        next = lxb_url_block_next(next, &url->query, &count);
        next = lxb_url_block_next(next, &url->fragment, &count);

        if (next != NULL) {
            lexbor_mraw_data_size_set(data, (next - data)
                                            - lexbor_mraw_meta_size());
            mraw->ref_count -= count;

            return data;
        }
    }

    count = lxb_url_blocks_add(mraw, blocks, 0, url->scheme.name.data);
    count = lxb_url_blocks_add(mraw, blocks, count, url->username.data);
    count = lxb_url_blocks_add(mraw, blocks, count, url->password.data);

    if (url->host.type == LXB_URL_HOST_TYPE_DOMAIN
        || url->host.type == LXB_URL_HOST_TYPE_OPAQUE)
    {
        count = lxb_url_blocks_add(mraw, blocks, count,
                                   url->host.u.domain.data);
    }

    count = lxb_url_blocks_add(mraw, blocks, count, url->path.str.data);
    count = lxb_url_blocks_add(mraw, blocks, count, url->query.data);
    count = lxb_url_blocks_add(mraw, blocks, count, url->fragment.data);

    if (count == 0) {
        return NULL;
    }

    while (count > 1) {
        count -= 1;
        (void) lexbor_mraw_free_last(mraw, blocks[count]);
    }

    return blocks[0];
}

void
lxb_url_erase(lxb_url_t *url)
{
    lxb_char_t *data;

    if (url == NULL) {
        return;
    }

    data = lxb_url_strings_free(url);

    if (data != NULL) {
        (void) lexbor_mraw_free_last(url->mraw, data);
    }

    if (url->host.type == LXB_URL_HOST_TYPE_DOMAIN
        || url->host.type == LXB_URL_HOST_TYPE_OPAQUE)
    {
        lxb_url_str_null(&url->host.u.domain);
    }

    lxb_url_str_null(&url->scheme.name);
    lxb_url_str_null(&url->username);
    lxb_url_str_null(&url->password);
    lxb_url_str_null(&url->path.str);
    lxb_url_str_null(&url->query);
    lxb_url_str_null(&url->fragment);
}

lxb_url_t *
lxb_url_destroy(lxb_url_t *url)
{
    lxb_char_t *data;
    lexbor_mraw_t *mraw;
    lexbor_mem_chunk_t *chunk;

    if (url == NULL) {
        return NULL;
    }

    mraw = url->mraw;
    data = lxb_url_strings_free(url);

    if (data != NULL) {
        chunk = mraw->mem->chunk;

        if (data + lexbor_mraw_data_size(data) != &chunk->data[chunk->length]
            || !lexbor_mraw_join(mraw, url, data))
        {
            (void) lexbor_mraw_free_last(mraw, data);
        }
    }

    return lexbor_mraw_free_last(mraw, url);
}

void
lxb_url_memory_destroy(lxb_url_t *url)
{
    (void) lexbor_mraw_destroy(url->mraw, true);
}

static const lxb_char_t *
lxb_url_path_part_by_index(const lxb_url_t *url, size_t index,
                           size_t *out_length)
{
    size_t i, length, begin;
    const lxb_char_t *data;

    data = url->path.str.data;
    length = url->path.str.length;

    i = 0;
    begin = 0;

    while (i < length) {
        if (data[i] == '/') {
            if (index == 0) {
                *out_length = i - begin;
                return &data[begin];
            }

            index -= 1;
            begin = i + 1;
        }

        i += 1;
    }

    if (index == 0) {
        *out_length = length - begin;
        return &data[begin];
    }

    *out_length = 0;

    return NULL;
}

static void
lxb_url_str_replaced(lxb_url_t *url, lexbor_str_t *str, lxb_char_t *old)
{
    if (old == NULL) {
        return;
    }

    if (str->data != NULL) {
        lxb_url_memory_release(url, old);
        return;
    }

    old[0] = '\0';

    str->data = old;
    str->length = 0;
}

lxb_status_t
lxb_url_api_href_set(lxb_url_t *url, lxb_url_parser_t *parser,
                     const lxb_char_t *href, size_t length)
{
    lxb_status_t status;
    lexbor_mraw_t *origin_mraw;
    lxb_url_parser_t self_parser;
    const lxb_char_t tmp[1] = "";

    if (href == NULL) {
        href = tmp;
        length = 0;
    }

    if (parser == NULL) {
        parser = &self_parser;

        parser->log = NULL;
        parser->idna = NULL;
    }

    origin_mraw = parser->mraw;
    parser->mraw = url->mraw;

    status = lxb_url_parse_full(parser, NULL, href, length, LXB_ENCODING_AUTO);

    parser->mraw = origin_mraw;

    if (status == LXB_STATUS_OK) {
        lxb_url_erase(url);

        *url = *parser->url;

        (void) lexbor_mraw_free_last(url->mraw, parser->url);

        parser->url = url;
    }

    if (parser == &self_parser) {
        lxb_url_parser_destroy(parser, false);
    }

    return status;
}

lxb_status_t
lxb_url_api_protocol_set(lxb_url_t *url, lxb_url_parser_t *parser,
                         const lxb_char_t *protocol, size_t length)
{
    lxb_status_t status;
    lxb_url_parser_t self_parser;
    const lxb_char_t tmp[1] = "";

    if (protocol == NULL) {
        protocol = tmp;
        length = 0;
    }

    if (parser == NULL) {
        parser = &self_parser;

        parser->log = NULL;
        parser->idna = NULL;
    }

    status = lxb_url_parse_basic_h(parser, url, NULL, protocol, length,
                                   LXB_URL_STATE_SCHEME_START_STATE,
                                   LXB_ENCODING_AUTO);

    if (parser == &self_parser) {
        lxb_url_parser_destroy(parser, false);
    }

    return status;
}

lxb_status_t
lxb_url_api_username_set(lxb_url_t *url,
                         const lxb_char_t *username, size_t length)
{
    lxb_char_t *old;
    lxb_status_t status;
    lxb_url_room_t room;

    if (lxb_url_cannot_have_user_pass_port(url)) {
        return LXB_STATUS_OK;
    }

    lxb_url_room_init(&room, url);

    if (username == NULL || length == 0) {
        lxb_url_str_destroy(&room, &url->username);
        return LXB_STATUS_OK;
    }

    old = url->username.data;
    lxb_url_str_null(&url->username);

    status = lxb_url_percent_encode_after_utf_8(username, username + length,
                                                &url->username, url->mraw,
                                                &room, lxb_url_map,
                                                LXB_URL_MAP_USERINFO,
                                                false, false);

    lxb_url_str_replaced(url, &url->username, old);

    return status;
}

lxb_status_t
lxb_url_api_password_set(lxb_url_t *url,
                         const lxb_char_t *password, size_t length)
{
    lxb_char_t *old;
    lxb_status_t status;
    lxb_url_room_t room;

    if (lxb_url_cannot_have_user_pass_port(url)) {
        return LXB_STATUS_OK;
    }

    lxb_url_room_init(&room, url);

    if (password == NULL || length == 0) {
        lxb_url_str_destroy(&room, &url->password);
        return LXB_STATUS_OK;
    }

    old = url->password.data;
    lxb_url_str_null(&url->password);

    status = lxb_url_percent_encode_after_utf_8(password, password + length,
                                                &url->password, url->mraw,
                                                &room, lxb_url_map,
                                                LXB_URL_MAP_USERINFO,
                                                false, false);

    lxb_url_str_replaced(url, &url->password, old);

    return status;
}

lxb_status_t
lxb_url_api_host_set(lxb_url_t *url, lxb_url_parser_t *parser,
                     const lxb_char_t *host, size_t length)
{
    return lxb_url_host_set_h(url, parser, host, length,
                              LXB_URL_STATE_HOST_STATE);
}

lxb_status_t
lxb_url_api_hostname_set(lxb_url_t *url, lxb_url_parser_t *parser,
                         const lxb_char_t *hostname, size_t length)
{
    return lxb_url_host_set_h(url, parser, hostname, length,
                              LXB_URL_STATE_HOSTNAME_STATE);
}

static lxb_status_t
lxb_url_host_set_h(lxb_url_t *url, lxb_url_parser_t *parser,
                   const lxb_char_t *host, size_t length,
                   lxb_url_state_t override_state)
{
    lxb_status_t status;
    lxb_url_host_t old;
    lxb_url_parser_t self_parser;
    const lxb_char_t tmp[1] = "";

    /* If this’s URL has an opaque path, then return. */
    if (url->path.opaque) {
        return LXB_STATUS_OK;
    }

    if (host == NULL) {
        host = tmp;
        length = 0;
    }

    if (parser == NULL) {
        parser = &self_parser;

        parser->log = NULL;
        parser->idna = NULL;
    }

    old = url->host;

    memset(&url->host, 0x00, sizeof(lxb_url_host_t));

    status = lxb_url_parse_basic_h(parser, url, NULL, host, length,
                                   override_state, LXB_ENCODING_AUTO);

    if (parser == &self_parser) {
        lxb_url_parser_destroy(parser, false);
    }

    if (url->host.type == LXB_URL_HOST_TYPE__UNDEF) {
        url->host = old;
    }
    else if ((old.type == LXB_URL_HOST_TYPE_DOMAIN
              || old.type == LXB_URL_HOST_TYPE_OPAQUE)
             && old.u.domain.data != NULL)
    {
        lxb_url_memory_release(url, old.u.domain.data);
    }

    return status;
}

lxb_status_t
lxb_url_api_port_set(lxb_url_t *url, lxb_url_parser_t *parser,
                     const lxb_char_t *port, size_t length)
{
    lxb_status_t status;
    lxb_url_parser_t self_parser;

    if (lxb_url_cannot_have_user_pass_port(url)) {
        return LXB_STATUS_OK;
    }

    if (port == NULL || length == 0) {
        url->port = 0;
        url->has_port = false;

        return LXB_STATUS_OK;
    }

    if (parser == NULL) {
        parser = &self_parser;

        parser->log = NULL;
        parser->idna = NULL;
    }

    status = lxb_url_parse_basic_h(parser, url, NULL, port, length,
                                   LXB_URL_STATE_PORT_STATE, LXB_ENCODING_AUTO);

    if (parser == &self_parser) {
        lxb_url_parser_destroy(parser, false);
    }

    return status;
}

lxb_status_t
lxb_url_api_pathname_set(lxb_url_t *url, lxb_url_parser_t *parser,
                         const lxb_char_t *pathname, size_t length)
{
    lxb_char_t *old;
    lxb_status_t status;
    lxb_url_parser_t self_parser;
    const lxb_char_t tmp[1] = "";

    if (url->path.opaque) {
        return LXB_STATUS_OK;
    }

    if (pathname == NULL) {
        pathname = tmp;
        length = 0;
    }

    if (parser == NULL) {
        parser = &self_parser;

        parser->log = NULL;
        parser->idna = NULL;
    }

    old = url->path.str.data;

    url->path.length = 0;
    lxb_url_str_null(&url->path.str);

    status = lxb_url_parse_basic_h(parser, url, NULL, pathname, length,
                                   LXB_URL_STATE_PATH_START_STATE,
                                   LXB_ENCODING_AUTO);

    lxb_url_str_replaced(url, &url->path.str, old);

    if (parser == &self_parser) {
        lxb_url_parser_destroy(parser, false);
    }

    return status;
}

lxb_status_t
lxb_url_api_search_set(lxb_url_t *url, lxb_url_parser_t *parser,
                       const lxb_char_t *search, size_t length)
{
    lxb_char_t *old;
    lxb_status_t status;
    lxb_url_parser_t self_parser;

    if (search == NULL || length == 0) {
        lxb_url_query_set_null(url);
        return LXB_STATUS_OK;
    }

    if (*search == '?') {
        search += 1;
        length -= 1;
    }

    if (parser == NULL) {
        parser = &self_parser;

        parser->log = NULL;
        parser->idna = NULL;
    }

    old = url->query.data;
    lxb_url_str_null(&url->query);

    status = lxb_url_parse_basic_h(parser, url, NULL, search, length,
                                   LXB_URL_STATE_QUERY_STATE,
                                   LXB_ENCODING_AUTO);

    lxb_url_str_replaced(url, &url->query, old);

    if (parser == &self_parser) {
        lxb_url_parser_destroy(parser, false);
    }

    return status;
}

lxb_status_t
lxb_url_api_hash_set(lxb_url_t *url, lxb_url_parser_t *parser,
                     const lxb_char_t *hash, size_t length)
{
    lxb_char_t *old;
    lxb_status_t status;
    lxb_url_parser_t self_parser;

    if (hash == NULL || length == 0) {
        lxb_url_fragment_set_null(url);
        return LXB_STATUS_OK;
    }

    if (*hash == '#') {
        hash += 1;
        length -= 1;
    }

    if (parser == NULL) {
        parser = &self_parser;

        parser->log = NULL;
        parser->idna = NULL;
    }

    old = url->fragment.data;
    lxb_url_str_null(&url->fragment);

    status = lxb_url_parse_basic_h(parser, url, NULL, hash, length,
                                   LXB_URL_STATE_FRAGMENT_STATE,
                                   LXB_ENCODING_AUTO);

    lxb_url_str_replaced(url, &url->fragment, old);

    if (parser == &self_parser) {
        lxb_url_parser_destroy(parser, false);
    }

    return status;
}

static lxb_status_t
lxb_url_write_flush(lxb_url_write_t *write)
{
    size_t length;

    length = write->length;
    write->length = 0;

    if (length == 0) {
        return LXB_STATUS_OK;
    }

    return write->cb(write->data, length, write->ctx);
}

static lxb_status_t
lxb_url_write_long(lxb_url_write_t *write, const lxb_char_t *data,
                   size_t length)
{
    lxb_status_t status;

    status = lxb_url_write_flush(write);
    if (status != LXB_STATUS_OK) {
        return status;
    }

    if (length > sizeof(write->data)) {
        return write->cb(data, length, write->ctx);
    }

    memcpy(write->data, data, length);
    write->length = length;

    return LXB_STATUS_OK;
}

lxb_inline lxb_status_t
lxb_url_write_data(lxb_url_write_t *write, const lxb_char_t *data,
                   size_t length)
{
    if (length > sizeof(write->data) - write->length) {
        return lxb_url_write_long(write, data, length);
    }

    lxb_url_copy(&write->data[write->length], data, length);
    write->length += length;

    return LXB_STATUS_OK;
}

static lxb_status_t
lxb_url_write_cb(const lxb_char_t *data, size_t length, void *ctx)
{
    return lxb_url_write_data(ctx, data, length);
}

static lxb_status_t
lxb_url_serialize_body(lxb_unicode_idna_t *idna, const lxb_url_t *url,
                       lexbor_serialize_cb_f cb, void *ctx,
                       bool exclude_fragment)
{
    lxb_status_t status;
    const lexbor_str_t *str;
    lxb_url_write_t write;

    static const lxb_char_t colon_dsol[] = "://";
    static const lxb_char_t slash_dot[] = "/.";
    static const lxb_char_t at[] = "@";
    static const lxb_char_t question[] = "?";
    static const lxb_char_t hash[] = "#";

    write.cb = cb;
    write.ctx = ctx;
    write.length = 0;

    /* Scheme. */

    str = &url->scheme.name;
    lxb_url_serialize_write(&write, str->data, str->length, status);

    /* Host. */

    if (url->host.type != LXB_URL_HOST_TYPE__UNDEF) {
        lxb_url_serialize_write(&write, colon_dsol, 3, status);

        if (lxb_url_includes_credentials(url)) {
            str = &url->username;
            lxb_url_serialize_write(&write, str->data, str->length, status);

            if (url->password.length != 0) {
                str = &url->password;
                lxb_url_serialize_write(&write, colon_dsol, 1, status);
                lxb_url_serialize_write(&write, str->data, str->length, status);
            }

            lxb_url_serialize_write(&write, at, 1, status);
        }

        if (url->host.type == LXB_URL_HOST_TYPE_DOMAIN && idna == NULL) {
            str = &url->host.u.domain;
            lxb_url_serialize_write(&write, str->data, str->length, status);
        }
        else {
            if (idna != NULL) {
                status = lxb_url_serialize_host_unicode(idna, &url->host,
                                                        lxb_url_write_cb,
                                                        &write);
            }
            else {
                status = lxb_url_serialize_host(&url->host, lxb_url_write_cb,
                                                &write);
            }

            if (status != LXB_STATUS_OK) {
                return status;
            }
        }

        if (url->has_port) {
            lxb_url_serialize_write(&write, colon_dsol, 1, status);

            status = lxb_url_serialize_port(url, lxb_url_write_cb, &write);
            if (status != LXB_STATUS_OK) {
                return status;
            }
        }
    }
    else {
        lxb_url_serialize_write(&write, colon_dsol, 1, status);

        str = &url->path.str;

        if (!url->path.opaque && str->length > 1 && str->data[0] == '/'
            && str->data[1] == '/')
        {
            lxb_url_serialize_write(&write, slash_dot, 2, status);
        }
    }

    str = &url->path.str;
    lxb_url_serialize_write(&write, str->data, str->length, status);

    if (url->query.data != NULL) {
        str = &url->query;
        lxb_url_serialize_write(&write, question, 1, status);
        lxb_url_serialize_write(&write, str->data, str->length, status);
    }

    if (!exclude_fragment && url->fragment.data != NULL) {
        str = &url->fragment;
        lxb_url_serialize_write(&write, hash, 1, status);
        lxb_url_serialize_write(&write, str->data, str->length, status);
    }

    return lxb_url_write_flush(&write);
}

lxb_status_t
lxb_url_serialize(const lxb_url_t *url, lexbor_serialize_cb_f cb, void *ctx,
                  bool exclude_fragment)
{
    return lxb_url_serialize_body(NULL, url, cb, ctx, exclude_fragment);
}

lxb_status_t
lxb_url_serialize_idna(lxb_unicode_idna_t *idna, const lxb_url_t *url, lexbor_serialize_cb_f cb,
                       void *ctx, bool exclude_fragment)
{
    return lxb_url_serialize_body(idna, url, cb, ctx, exclude_fragment);
}

lxb_status_t
lxb_url_serialize_scheme(const lxb_url_t *url,
                         lexbor_serialize_cb_f cb, void *ctx)
{
    const lexbor_str_t *str = &url->scheme.name;

    return cb(str->data, str->length, ctx);
}

lxb_status_t
lxb_url_serialize_username(const lxb_url_t *url,
                           lexbor_serialize_cb_f cb, void *ctx)
{
    if (lxb_url_includes_credentials(url)) {
        return cb(url->username.data, url->username.length, ctx);
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_url_serialize_password(const lxb_url_t *url,
                           lexbor_serialize_cb_f cb, void *ctx)
{
    if (lxb_url_includes_credentials(url)) {
        return cb(url->password.data, url->password.length, ctx);
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_url_serialize_host(const lxb_url_host_t *host,
                       lexbor_serialize_cb_f cb, void *ctx)
{
    lxb_status_t status;

    static const lexbor_str_t ob_str = lexbor_str("[");
    static const lexbor_str_t cb_str = lexbor_str("]");

    switch (host->type) {
        case LXB_URL_HOST_TYPE_DOMAIN:
        case LXB_URL_HOST_TYPE_OPAQUE:
            return cb(host->u.domain.data, host->u.domain.length, ctx);

        case LXB_URL_HOST_TYPE_IPV4:
            return lxb_url_serialize_host_ipv4(host->u.ipv4, cb, ctx);

        case LXB_URL_HOST_TYPE_IPV6:
            lexbor_serialize_write(cb, ob_str.data, ob_str.length,
                                   ctx, status);

            status = lxb_url_serialize_host_ipv6(host->u.ipv6, cb, ctx);
            if (status != LXB_STATUS_OK) {
                return status;
            }

            return cb(cb_str.data, cb_str.length, ctx);

        default:
            break;
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_url_serialize_host_unicode(lxb_unicode_idna_t *idna,
                               const lxb_url_host_t *host,
                               lexbor_serialize_cb_f cb, void *ctx)
{
    lxb_status_t status;
    const lexbor_str_t *str;
    lxb_url_unicode_ctx_t context;

    if (host->type != LXB_URL_HOST_TYPE_DOMAIN) {
        return lxb_url_serialize_host(host, cb, ctx);
    }

    str = &host->u.domain;

    context.cb = cb;
    context.ctx = ctx;
    context.called = false;

    status = lxb_unicode_idna_to_unicode(idna, str->data, str->length,
                                         lxb_url_host_unicode_cb, &context,
                                         LXB_UNICODE_IDNA_FLAG_CHECK_BIDI
                                         | LXB_UNICODE_IDNA_FLAG_CHECK_JOINERS);

    lxb_unicode_idna_clean(idna);

    /*
     * ToUnicode calls the callback only for a result without errors.
     * If an error was recorded, the domain is returned as is.
     */

    if (status == LXB_STATUS_OK || context.called
        || status == LXB_STATUS_ERROR_MEMORY_ALLOCATION)
    {
        return status;
    }

    return cb(str->data, str->length, ctx);
}

static lxb_status_t
lxb_url_host_unicode_cb(const lxb_char_t *data, size_t len, void *ctx)
{
    lxb_url_unicode_ctx_t *context = ctx;

    context->called = true;

    return context->cb(data, len, context->ctx);
}

lxb_status_t
lxb_url_serialize_host_ipv4(uint32_t ipv4,
                            lexbor_serialize_cb_f cb, void *ctx)
{
    lxb_char_t *p, *end;
    lxb_char_t buf[LXB_URL_BUFFER_NUM_SIZE];

    p = buf;
    end = p + LXB_URL_BUFFER_NUM_SIZE;

    p += lexbor_conv_int64_to_data((uint8_t) (ipv4 >> 24), p, end - p);
    *p++ = '.';
    p += lexbor_conv_int64_to_data((uint8_t) (ipv4 >> 16), p, end - p);
    *p++ = '.';
    p += lexbor_conv_int64_to_data((uint8_t) (ipv4 >> 8), p, end - p);
    *p++ = '.';
    p += lexbor_conv_int64_to_data((uint8_t) (ipv4), p, end - p);


    /* By specification. */
    /*
    uint32_t n;

    for (size_t i = 0; i < 4; i++) {
        n = ipv4 % 256;

        p += lexbor_conv_int64_to_data((int64_t) n, p, end - p);

        if (i != 3) {
            *p++ = '.';
        }

        ipv4 = (uint32_t) floor((double) ipv4 / 256.0f);
    }
     */

    *p = '\0';

    return cb(buf, p - buf, ctx);
}

lxb_status_t
lxb_url_serialize_host_ipv6(const uint16_t *ipv6,
                            lexbor_serialize_cb_f cb, void *ctx)
{
    bool ignore;
    size_t i, count, tmp_count;
    const uint16_t *compress, *tmp_compress;
    lxb_char_t *p, *end;
    lxb_char_t buf[LXB_URL_BUFFER_NUM_SIZE];

    p = buf;
    end = p + LXB_URL_BUFFER_NUM_SIZE;

    count = 0;
    tmp_count = (size_t) (ipv6[0] == 0);
    compress = NULL;
    tmp_compress = ipv6;

    for (i = 1; i < 8; i++) {
        if (ipv6[i] == 0) {
            if (ipv6[i - 1] == 0) {
                tmp_count += 1;
            }
            else {
                tmp_count = 1;
                tmp_compress = &ipv6[i];
            }
        }
        else if (tmp_count > count) {
            compress = tmp_compress;
            count = tmp_count;
        }
    }

    if (tmp_count > count) {
        compress = tmp_compress;
        count = tmp_count;
    }

    if (compress == &ipv6[1] && ipv6[0] == 0) {
        compress = ipv6;
    }

    if (count < 2) {
        compress = NULL;
    }

    ignore = false;

    for (i = 0; i < 8; i++) {
        if (ignore) {
            if (ipv6[i] == 0) {
                continue;
            }

            ignore = false;
        }

        if (compress == &ipv6[i]) {
            *p++ = ':';

            if (i == 0) {
                *p++ = ':';
            }

            i += count - 1;
            ignore = true;

            continue;
        }

        p += lexbor_conv_dec_to_hex(ipv6[i], p, end - p, false);

        if (i != 7) {
            *p++ = ':';
        }
    }

    *p = '\0';

    return cb(buf, p - buf, ctx);
}

lxb_status_t
lxb_url_serialize_port(const lxb_url_t *url,
                       lexbor_serialize_cb_f cb, void *ctx)
{
    lxb_char_t *p;
    lxb_char_t buf[LXB_URL_BUFFER_NUM_SIZE];

    if (url->has_port) {
        p = buf + lexbor_conv_int64_to_data((int64_t) url->port,
                                            buf, LXB_URL_BUFFER_NUM_SIZE);
        return cb(buf, p - buf, ctx);
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_url_serialize_path(const lxb_url_path_t *path,
                       lexbor_serialize_cb_f cb, void *ctx)
{
    return cb(path->str.data, path->str.length, ctx);
}

lxb_status_t
lxb_url_serialize_query(const lxb_url_t *url,
                        lexbor_serialize_cb_f cb, void *ctx)
{
    if (url->query.data != NULL) {
        return cb(url->query.data, url->query.length, ctx);
    }

    return LXB_STATUS_OK;
}

lxb_status_t
lxb_url_serialize_fragment(const lxb_url_t *url,
                           lexbor_serialize_cb_f cb, void *ctx)
{
    if (url->fragment.data != NULL) {
        return cb(url->fragment.data, url->fragment.length, ctx);
    }

    return LXB_STATUS_OK;
}

lxb_url_t *
lxb_url_clone(lexbor_mraw_t *mraw, const lxb_url_t *url)
{
    size_t length;
    lxb_url_room_t room;
    lxb_status_t status;
    lxb_url_t *new_url;

    length = lxb_url_base_length(url, NULL, 0) + url->fragment.length;

    new_url = lxb_url_room_create(&room, mraw, length);
    if (new_url == NULL) {
        return NULL;
    }

    status = lxb_url_scheme_copy(&url->scheme, &new_url->scheme, mraw, &room);
    if (status != LXB_STATUS_OK) {
        goto failed;
    }

    status = lxb_url_username_copy(&url->username, &new_url->username, mraw,
                                   &room);
    if (status != LXB_STATUS_OK) {
        goto failed;
    }

    status = lxb_url_password_copy(&url->password, &new_url->password, mraw,
                                   &room);
    if (status != LXB_STATUS_OK) {
        goto failed;
    }

    status = lxb_url_host_copy(&url->host, &new_url->host, mraw, &room);
    if (status != LXB_STATUS_OK) {
        goto failed;
    }

    new_url->port = url->port;
    new_url->has_port = url->has_port;

    status = lxb_url_path_copy(url, new_url, &room);
    if (status != LXB_STATUS_OK) {
        goto failed;
    }

    lxb_url_room_cut(&room, &new_url->path.str);

    status = lxb_url_query_copy(&url->query, &new_url->query, mraw, &room);
    if (status != LXB_STATUS_OK) {
        goto failed;
    }

    status = lxb_url_str_copy(&url->fragment, &new_url->fragment, mraw, &room);
    if (status != LXB_STATUS_OK) {
        goto failed;
    }

    lxb_url_room_free(&room);

    return new_url;

failed:

    lxb_url_room_free(&room);

    lxb_url_destroy(new_url);

    return NULL;
}

lxb_url_search_params_t *
lxb_url_search_params_init(lexbor_mraw_t *mraw,
                           const lxb_char_t *query, size_t length)
{
    lxb_status_t status;
    lxb_url_search_params_t *sp;

    sp = lexbor_mraw_calloc(mraw, sizeof(lxb_url_search_params_t));
    if (sp == NULL) {
        return NULL;
    }

    sp->mraw = mraw;
    sp->length = 0;

    status = lxb_url_search_params_parse(sp, query, length);
    if (status != LXB_STATUS_OK) {
        return lxb_url_search_params_destroy(sp);
    }

    return sp;
}

lxb_inline lxb_url_search_entry_t *
lxb_url_search_params_entry(lxb_url_search_params_t *search_params,
                            lxb_url_search_entry_t *last, lexbor_mraw_t *mraw,
                            const lxb_char_t *query, const lxb_char_t *p,
                            lxb_status_t *status)
{
    lxb_url_search_entry_t *entry;

    entry = lexbor_mraw_calloc(mraw,
                               sizeof(lxb_url_search_entry_t));
    if (entry == NULL) {
        *status = LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        return NULL;
    }

    last->next = entry;
    entry->prev = last;
    entry->next = NULL;

    search_params->length += 1;

    *status = lxb_url_percent_decode_plus(query, p, &entry->name, mraw);

    return entry;
}

static lxb_status_t
lxb_url_search_params_parse(lxb_url_search_params_t *search_params,
                            const lxb_char_t *query, size_t length)
{
    lxb_char_t c;
    lxb_status_t status;
    const lxb_char_t *p, *end;
    lexbor_mraw_t *mraw;
    lxb_url_search_entry_t first, *last, *entry;

    if (query == NULL || length == 0) {
        return LXB_STATUS_OK;
    }

    if (*query == '?') {
        query += 1;
        length -= 1;
    }

    p = query;
    end = p + length;
    mraw = search_params->mraw;
    last = &first;
    last->next = NULL;
    last->prev = NULL;

    while (p < end) {
        c = *p++;

        if (c == '=') {
            entry = lxb_url_search_params_entry(search_params, last, mraw,
                                                query, p - 1, &status);
            if (status != LXB_STATUS_OK) {
                goto failed;
            }

            last = entry;
            query = p;

            while (p < end) {
                c = *p;

                if (c == '&') {
                    break;
                }

                p += 1;
            }

            status = lxb_url_percent_decode_plus(query, p,
                                                 &entry->value, mraw);
            if (status != LXB_STATUS_OK) {
                goto failed;
            }

            p += 1;
            query = p;
        }
        else if (c == '&') {
            if (query < p - 1) {
                entry = lxb_url_search_params_entry(search_params, last, mraw,
                                                    query, p - 1, &status);
                if (status != LXB_STATUS_OK) {
                    goto failed;
                }

                last = entry;

                lexbor_str_init(&entry->value, mraw, 0);
                if (entry->value.data == NULL) {
                    status = LXB_STATUS_ERROR_MEMORY_ALLOCATION;
                    goto failed;
                }
            }

            query = p;
        }
    }

    if (query < p) {
        entry = lxb_url_search_params_entry(search_params, last, mraw,
                                            query, p, &status);
        if (status != LXB_STATUS_OK) {
            goto failed;
        }

        last = entry;

        lexbor_str_init(&entry->value, mraw, 0);
        if (entry->value.data == NULL) {
            status = LXB_STATUS_ERROR_MEMORY_ALLOCATION;
            goto failed;
        }
    }

    search_params->first = first.next;

    if (first.next != NULL) {
        search_params->last = last;
        search_params->first->prev = NULL;
    }
    else {
        search_params->last = NULL;
    }

    return LXB_STATUS_OK;

failed:

    if (first.next != NULL) {
        first.next->prev = NULL;
    }

    search_params->first = first.next;

    return status;
}

lxb_url_search_params_t *
lxb_url_search_params_destroy(lxb_url_search_params_t *search_params)
{
    lxb_url_search_entry_t *entry, *next;
    lexbor_mraw_t *mraw;

    if (search_params == NULL) {
        return NULL;
    }

    entry = search_params->first;
    mraw = search_params->mraw;

    while (entry != NULL) {
        next = entry->next;

        lexbor_str_destroy(&entry->name, mraw, false);
        lexbor_str_destroy(&entry->value, mraw, false);
        lexbor_mraw_free(mraw, entry);

        entry = next;
    }

    return lexbor_mraw_free(mraw, search_params);
}

static void
lxb_url_search_params_entry_destroy(lxb_url_search_params_t *search_params,
                                    lxb_url_search_entry_t *entry)
{
    lexbor_mraw_t *mraw = search_params->mraw;

    lexbor_str_destroy(&entry->name, mraw, false);
    lexbor_str_destroy(&entry->value, mraw, false);
    lexbor_mraw_free(mraw, entry);
}

static lxb_status_t
lxb_url_search_params_to_str(lexbor_str_t *str, lexbor_mraw_t *mraw,
                             const lxb_char_t *data, size_t length)
{
    lxb_char_t *p;

    if (data == NULL || length == 0) {
        p = lexbor_str_init(str, mraw, 0);
    }
    else {
        p = lexbor_str_init_append(str, mraw, data, length);
    }

    return p != NULL ? LXB_STATUS_OK : LXB_STATUS_ERROR_MEMORY_ALLOCATION;
}

lxb_url_search_entry_t *
lxb_url_search_params_append(lxb_url_search_params_t *search_params,
                             const lxb_char_t *name, size_t name_length,
                             const lxb_char_t *value, size_t value_length)
{
    lxb_status_t status;
    lxb_url_search_entry_t *entry;

    entry = lexbor_mraw_calloc(search_params->mraw,
                               sizeof(lxb_url_search_entry_t));
    if (entry == NULL) {
        return NULL;
    }

    status = lxb_url_search_params_to_str(&entry->name, search_params->mraw,
                                          name, name_length);
    if (status != LXB_STATUS_OK) {
        goto failed;
    }

    status = lxb_url_search_params_to_str(&entry->value, search_params->mraw,
                                          value, value_length);
    if (status != LXB_STATUS_OK) {
        goto failed;
    }

    if (search_params->first == NULL) {
        search_params->first = entry;
    }

    if (search_params->last != NULL) {
        search_params->last->next = entry;
    }

    entry->prev = search_params->last;
    entry->next = NULL;
    search_params->last = entry;

    search_params->length += 1;

    return entry;

failed:

    if (entry->name.data != NULL) {
        lexbor_mraw_free(search_params->mraw, entry->name.data);
    }

    if (entry->value.data != NULL) {
        lexbor_mraw_free(search_params->mraw, entry->value.data);
    }

    lexbor_mraw_free(search_params->mraw, entry);

    return NULL;
}

static lexbor_action_t
lxb_url_search_params_delete_cb(lxb_url_search_params_t *sp,
                                lxb_url_search_entry_t *entry, void *ctx)
{
    if (sp->first == entry) {
        sp->first = entry->next;
    }

    if (sp->last == entry) {
        sp->last = entry->prev;
    }

    if (entry->next != NULL) {
        entry->next->prev = entry->prev;
    }

    if (entry->prev != NULL) {
        entry->prev->next = entry->next;
    }

    lxb_url_search_params_entry_destroy(sp, entry);

    sp->length -= 1;

    return LEXBOR_ACTION_OK;
}

void
lxb_url_search_params_delete(lxb_url_search_params_t *search_params,
                             const lxb_char_t *name, size_t name_length,
                             const lxb_char_t *value, size_t value_length)
{
    lxb_url_search_params_match(search_params, name, name_length,
                                value, value_length,
                                lxb_url_search_params_delete_cb, NULL);
}

lxb_url_search_entry_t *
lxb_url_search_params_get_entry(lxb_url_search_params_t *search_params,
                                const lxb_char_t *name, size_t length)
{
    lexbor_str_t *str;
    lxb_url_search_entry_t *entry;

    entry = search_params->first;

    while (entry != NULL) {
        str = &entry->name;

        if (str->length == length
            && memcmp(str->data, name, length) == 0)
        {
            return entry;
        }

        entry = entry->next;
    }

    return NULL;
}

lexbor_str_t *
lxb_url_search_params_get(lxb_url_search_params_t *search_params,
                          const lxb_char_t *name, size_t length)
{
    lxb_url_search_entry_t *entry;

    entry = lxb_url_search_params_get_entry(search_params, name, length);
    if (entry == NULL) {
        return NULL;
    }

    return &entry->value;
}

static lexbor_action_t
lxb_url_search_params_get_all_cb(lxb_url_search_params_t *sp,
                                 lxb_url_search_entry_t *entry, void *context)
{
    lxb_url_search_params_ctx_t *ctx = context;

    if (ctx->out_length >= ctx->out_size) {
        return LEXBOR_ACTION_STOP;
    }

    ctx->out_buf[ctx->out_length] = &entry->value;
    ctx->out_length += 1;

    return LEXBOR_ACTION_OK;
}

size_t
lxb_url_search_params_get_all(lxb_url_search_params_t *search_params,
                              const lxb_char_t *name, size_t length,
                              lexbor_str_t **out_buf, size_t out_size)
{
    lxb_url_search_params_ctx_t ctx;

    ctx.out_buf = out_buf;
    ctx.out_length = 0;
    ctx.out_size = out_size;

    lxb_url_search_params_match(search_params, name, length, NULL, 0,
                                lxb_url_search_params_get_all_cb, &ctx);
    return ctx.out_length;
}

static lexbor_action_t
lxb_url_search_params_get_count_cb(lxb_url_search_params_t *sp,
                                   lxb_url_search_entry_t *entry, void *context)
{
    size_t *count = context;

    *count += 1;

    return LEXBOR_ACTION_OK;
}

size_t
lxb_url_search_params_get_count(lxb_url_search_params_t *search_params,
                                const lxb_char_t *name, size_t length)
{
    size_t count = 0;

    lxb_url_search_params_match(search_params, name, length, NULL, 0,
                                lxb_url_search_params_get_count_cb, &count);
    return count;
}

lxb_url_search_entry_t *
lxb_url_search_params_match_entry(lxb_url_search_params_t *search_params,
                                  const lxb_char_t *name, size_t name_length,
                                  const lxb_char_t *value, size_t value_length,
                                  lxb_url_search_entry_t *entry)
{
    lexbor_str_t *str;

    if (entry == NULL) {
        entry = search_params->first;
    }

    while (entry != NULL) {
        str = &entry->name;

        if (str->length == name_length
            && memcmp(str->data, name, name_length) == 0)
        {
            if (value != NULL) {
                str = &entry->value;

                if (str->length == value_length
                    && memcmp(str->data, value, value_length) == 0)
                {
                    return entry;
                }
            }
            else {
                return entry;
            }
        }

        entry = entry->next;
    }

    return NULL;
}

void
lxb_url_search_params_match(lxb_url_search_params_t *search_params,
                            const lxb_char_t *name, size_t name_length,
                            const lxb_char_t *value, size_t value_length,
                            lxb_url_search_params_match_f cb, void *ctx)
{
    lexbor_str_t *str;
    lexbor_action_t action;
    lxb_url_search_entry_t *entry, *next;

    entry = search_params->first;

    while (entry != NULL) {
        str = &entry->name;
        next = entry->next;

        if (str->length == name_length
            && memcmp(str->data, name, name_length) == 0)
        {
            if (value != NULL) {
                str = &entry->value;

                if (str->length == value_length
                    && memcmp(str->data, value, value_length) == 0)
                {
                    action = cb(search_params, entry, ctx);
                    if (action == LEXBOR_ACTION_STOP) {
                        return;
                    }
                }
            }
            else {
                action = cb(search_params, entry, ctx);
                if (action == LEXBOR_ACTION_STOP) {
                    return;
                }
            }
        }

        entry = next;
    }
}

static lexbor_action_t
lxb_url_search_params_has_cb(lxb_url_search_params_t *sp,
                             lxb_url_search_entry_t *entry, void *ctx)
{
    bool *is = ctx;

    *is = true;

    return LEXBOR_ACTION_STOP;
}

bool
lxb_url_search_params_has(lxb_url_search_params_t *search_params,
                          const lxb_char_t *name, size_t name_length,
                          const lxb_char_t *value, size_t value_length)
{
    bool is = false;

    lxb_url_search_params_match(search_params, name, name_length,
                                value, value_length,
                                lxb_url_search_params_has_cb, &is);
    return is;
}

lxb_url_search_entry_t *
lxb_url_search_params_set(lxb_url_search_params_t *search_params,
                          const lxb_char_t *name, size_t name_length,
                          const lxb_char_t *value, size_t value_length)
{
    bool changed;
    lxb_status_t status;
    lexbor_str_t *str, str_name, str_value;
    lexbor_mraw_t *mraw;
    lxb_url_search_entry_t *entry, *next, *root;

    mraw = search_params->mraw;
    entry = search_params->first;
    changed = false;
    root = NULL;

    while (entry != NULL) {
        str = &entry->name;
        next = entry->next;

        if (str->length == name_length
            && memcmp(str->data, name, name_length) == 0)
        {
            if (changed) {
                lxb_url_search_params_delete_cb(search_params, entry, NULL);
                entry = next;
                continue;
            }

            str_name = entry->name;
            str_value = entry->value;

            status = lxb_url_search_params_to_str(&entry->name, mraw,
                                                  name, name_length);
            if (status != LXB_STATUS_OK) {
                goto failed;
            }

            status = lxb_url_search_params_to_str(&entry->value, mraw,
                                                  value, value_length);
            if (status != LXB_STATUS_OK) {
                lexbor_str_destroy(&entry->name, mraw, false);
                goto failed;
            }

            lexbor_str_destroy(&str_name, mraw, false);
            lexbor_str_destroy(&str_value, mraw, false);

            changed = true;
            root = entry;
        }

        entry = next;
    }

    if (!changed) {
        return lxb_url_search_params_append(search_params, name, name_length,
                                            value, value_length);
    }

    return root;

failed:

    entry->name = str_name;
    entry->value = str_value;

    return NULL;
}

lxb_inline int
lxb_url_search_params_compare(lxb_url_search_entry_t *first,
                              lxb_url_search_entry_t *second)
{
    lxb_char_t a, b;
    const lxb_char_t *p, *s, *end;

    p = first->name.data;
    s = second->name.data;

    if (first->name.length < second->name.length) {
        end = p + first->name.length;
    }
    else {
        end = p + second->name.length;
    }

    while (p < end) {
        if (*p != *s) {
            a = *p;
            b = *s;

            /*
             * Names are sorted by UTF-16 code units. The order of UTF-8
             * bytes is the order of code points, which differs from it only
             * for U+E000 to U+FFFF (lead bytes 0xEE and 0xEF): they follow
             * the code points above U+FFFF (lead bytes 0xF0 to 0xF4), whose
             * surrogates are below 0xE000.
             */
            if (a >= 0xEE && b >= 0xEE && (a >= 0xF0) != (b >= 0xF0)) {
                return (a >= 0xF0) ? -1 : 1;
            }

            return (int) a - (int) b;
        }

        p += 1;
        s += 1;
    }

    if (first->name.length == second->name.length) {
        return 0;
    }

    return (first->name.length < second->name.length) ? -1 : 1;
}

void
lxb_url_search_params_sort(lxb_url_search_params_t *search_params)
{
    size_t runs, count, size, left_size, right_size;
    lxb_url_search_entry_t *list, *tail, *entry, *next, *start, *cur;
    lxb_url_search_entry_t *left, *right;

    entry = search_params->first;

    if (entry == NULL || entry->next == NULL) {
        return;
    }

    list = NULL;
    tail = NULL;
    runs = 0;

    while (entry != NULL) {
        start = tail;
        count = 0;
        runs += 1;

        do {
            next = entry->next;
            cur = tail;

            while (cur != start
                   && lxb_url_search_params_compare(entry, cur) < 0)
            {
                cur = cur->prev;
            }

            if (cur == tail) {
                if (tail != NULL) {
                    tail->next = entry;
                }
                else {
                    list = entry;
                }

                entry->prev = tail;
                tail = entry;
            }
            else {
                right = (cur != NULL) ? cur->next : list;

                entry->prev = cur;
                entry->next = right;
                right->prev = entry;

                if (cur != NULL) {
                    cur->next = entry;
                }
                else {
                    list = entry;
                }
            }

            entry = next;
            count += 1;
        }
        while (count < LXB_URL_SEARCH_PARAMS_SORT_RUN && entry != NULL);
    }

    tail->next = NULL;

    /*
     * Merge adjacent runs of the given size into runs of twice that size
     * until one run is left. Taking the left entry on equal names keeps
     * the order of equal names.
     */
    size = LXB_URL_SEARCH_PARAMS_SORT_RUN;

    while (runs > 1) {
        left = list;
        list = NULL;
        tail = NULL;
        runs = 0;

        while (left != NULL) {
            runs += 1;

            right = left;
            left_size = 0;

            do {
                left_size += 1;
                right = right->next;
            }
            while (left_size < size && right != NULL);

            right_size = size;

            while (left_size != 0 || (right_size != 0 && right != NULL)) {
                if (left_size == 0) {
                    entry = right;
                    right = right->next;
                    right_size -= 1;
                }
                else if (right_size == 0 || right == NULL
                         || lxb_url_search_params_compare(left, right) <= 0)
                {
                    entry = left;
                    left = left->next;
                    left_size -= 1;
                }
                else {
                    entry = right;
                    right = right->next;
                    right_size -= 1;
                }

                if (tail != NULL) {
                    tail->next = entry;
                }
                else {
                    list = entry;
                }

                entry->prev = tail;
                tail = entry;
            }

            left = right;
        }

        tail->next = NULL;
        size *= 2;
    }

    search_params->first = list;
    search_params->last = tail;
}

static size_t
lxb_url_search_params_length(const lexbor_str_t *str)
{
    size_t length;
    const lxb_char_t *p, *end;

    p = str->data;
    end = p + str->length;
    length = str->length;

    while (p < end) {
        if (lxb_url_map[*p++] & LXB_URL_MAP_X_WWW_FORM) {
            length += 2;
        }
    }

    return length;
}

static lxb_char_t *
lxb_url_search_params_to_buf(const lexbor_str_t *str, lxb_char_t *buf)
{
    lxb_char_t c;
    const lxb_char_t *p, *end;

    p = str->data;
    end = p + str->length;

    while (p < end) {
        c = *p;

        if (c == ' ') {
            *buf++ = '+';
        }
        else if (lxb_url_map[c] & LXB_URL_MAP_X_WWW_FORM) {
            *buf++ = '%';
            *buf++ = lexbor_str_res_char_to_two_hex_value[c][0];
            *buf++ = lexbor_str_res_char_to_two_hex_value[c][1];
        }
        else {
            *buf++ = c;
        }

        p += 1;
    }

    return buf;
}

lxb_status_t
lxb_url_search_params_serialize(lxb_url_search_params_t *search_params,
                                lexbor_callback_f cb, void *ctx)
{
    size_t length;
    lxb_status_t status;
    lxb_char_t *p, *begin;
    lxb_url_search_entry_t *entry;
    lxb_char_t buf[1024];

    entry = search_params->first;

    if (entry == NULL) {
        buf[0] = '\0';
        return cb(buf, 0, ctx);
    }

    /* Calc length. */

    length = 0;

    while (entry != NULL) {
        length += lxb_url_search_params_length(&entry->name);
        length += lxb_url_search_params_length(&entry->value);
        length += 2; /* = and & */

        entry = entry->next;
    }

    if (length < sizeof(buf)) {
        p = buf;
    }
    else {
        p = lexbor_malloc(length);
        if (p == NULL) {
            return LXB_STATUS_ERROR_MEMORY_ALLOCATION;
        }
    }

    /* To buffer. */

    begin = p;
    entry = search_params->first;

    p = lxb_url_search_params_to_buf(&entry->name, p);
    *p++ = '=';
    p = lxb_url_search_params_to_buf(&entry->value, p);

    entry = entry->next;

    while (entry != NULL) {
        *p++ = '&';

        p = lxb_url_search_params_to_buf(&entry->name, p);
        *p++ = '=';
        p = lxb_url_search_params_to_buf(&entry->value, p);

        entry = entry->next;
    }

    *p = '\0';

    status = cb(begin, p - begin, ctx);

    if (buf != begin) {
        lexbor_free(begin);
    }

    return status;
}
