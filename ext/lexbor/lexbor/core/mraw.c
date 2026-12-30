/*
 * Copyright (C) 2018-2019 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include "lexbor/core/mraw.h"


#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    #include <sanitizer/asan_interface.h>
#endif

#ifndef LEXBOR_MRAW_CACHE_SIZE
    #define LEXBOR_MRAW_CACHE_SIZE 64
#endif

/*
 * One bit of uint64_t for each list.
 */
#define LEXBOR_MRAW_LISTS 64


#define lexbor_mraw_meta_set(data, size)                                       \
    do {                                                                       \
        memcpy(data, size, sizeof(size_t));                                    \
    }                                                                          \
    while (0)

#define lexbor_mraw_data_begin(data)                                           \
    &((uint8_t *) (data))[ lexbor_mraw_meta_size() ]


typedef struct {
    lexbor_bst_t bst;

    uint64_t     map;
    void         *lists[LEXBOR_MRAW_LISTS];
}
lexbor_mraw_cache_t;


lxb_inline void *
lexbor_mraw_realloc_tail(lexbor_mraw_t *mraw, void *data, void *begin,
                         size_t size, size_t begin_len, size_t new_size,
                         bool *is_valid);


lexbor_mraw_t *
lexbor_mraw_create(void)
{
    return lexbor_calloc(1, sizeof(lexbor_mraw_t));
}

lxb_status_t
lexbor_mraw_init(lexbor_mraw_t *mraw, size_t chunk_size)
{
    lxb_status_t status;

    if (mraw == NULL) {
        return LXB_STATUS_ERROR_OBJECT_IS_NULL;
    }

    if (chunk_size == 0) {
        return LXB_STATUS_ERROR_WRONG_ARGS;
    }

    /* Init memory */
    mraw->mem = lexbor_mem_create();

    status = lexbor_mem_init(mraw->mem, chunk_size + lexbor_mraw_meta_size());
    if (status) {
        return status;
    }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    ASAN_POISON_MEMORY_REGION(mraw->mem->chunk->data, mraw->mem->chunk->size);
#endif

    /* Cache */
    mraw->cache = lexbor_calloc(1, sizeof(lexbor_mraw_cache_t));

    status = lexbor_bst_init(mraw->cache, LEXBOR_MRAW_CACHE_SIZE);
    if (status) {
        return status;
    }

    mraw->ref_count = 0;

    return LXB_STATUS_OK;
}

void
lexbor_mraw_clean(lexbor_mraw_t *mraw)
{
    lexbor_mraw_cache_t *cache;

    if (mraw != NULL) {
        lexbor_mem_clean(mraw->mem);
        lexbor_bst_clean(mraw->cache);

        cache = (lexbor_mraw_cache_t *) mraw->cache;

        if (cache != NULL && cache->map != 0) {
            cache->map = 0;
            memset(cache->lists, 0x00, sizeof(cache->lists));
        }

        mraw->ref_count = 0;
    }
}

lexbor_mraw_t *
lexbor_mraw_destroy(lexbor_mraw_t *mraw, bool destroy_self)
{
    if (mraw == NULL) {
        return NULL;
    }

    mraw->mem = lexbor_mem_destroy(mraw->mem, true);
    mraw->cache = lexbor_bst_destroy(mraw->cache, true);

    if (destroy_self) {
        return lexbor_free(mraw);
    }

    return mraw;
}

lxb_inline unsigned
lexbor_mraw_first_bit(uint64_t map)
{
#if defined(__GNUC__)
    return (unsigned) __builtin_ctzll(map);
#else
    unsigned bit, step;

    bit = 0;

    for (step = 32; step != 0; step /= 2) {
        if ((map & ((UINT64_C(1) << step) - 1)) == 0) {
            map >>= step;
            bit += step;
        }
    }

    return bit;
#endif
}

static void
lexbor_mraw_cache_insert(lexbor_mraw_t *mraw, void *data, size_t size)
{
    void *meta;
    size_t index;
    lexbor_mraw_cache_t *cache;

    index = size / LEXBOR_MEM_ALIGN_STEP;
    meta = (uint8_t *) data - lexbor_mraw_meta_size();

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    ASAN_UNPOISON_MEMORY_REGION(meta, lexbor_mraw_meta_size());
#endif

    if (index < LEXBOR_MRAW_LISTS) {
        cache = (lexbor_mraw_cache_t *) mraw->cache;

        memcpy(meta, &cache->lists[index], sizeof(void *));

        cache->lists[index] = data;
        cache->map |= UINT64_C(1) << index;
        cache->bst.tree_length++;
    }
    else {
        lexbor_mraw_meta_set(meta, &size);
        lexbor_bst_insert(mraw->cache, lexbor_bst_root_ref(mraw->cache),
                          size, data);
    }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    ASAN_POISON_MEMORY_REGION(meta, size + lexbor_mraw_meta_size());
#endif
}

lxb_inline void *
lexbor_mraw_cache_remove(lexbor_mraw_t *mraw, size_t size)
{
    void *data, *meta;
    size_t index;
    uint64_t map;
    lexbor_mraw_cache_t *cache;

    index = size / LEXBOR_MEM_ALIGN_STEP;

    if (index < LEXBOR_MRAW_LISTS) {
        cache = (lexbor_mraw_cache_t *) mraw->cache;
        map = cache->map >> index;

        if (map != 0) {
            index += lexbor_mraw_first_bit(map);
            size = index * LEXBOR_MEM_ALIGN_STEP;

            data = cache->lists[index];
            meta = (uint8_t *) data - lexbor_mraw_meta_size();

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
            ASAN_UNPOISON_MEMORY_REGION(meta, size + lexbor_mraw_meta_size());
#endif

            memcpy(&cache->lists[index], meta, sizeof(void *));
            lexbor_mraw_meta_set(meta, &size);

            if (cache->lists[index] == NULL) {
                cache->map ^= UINT64_C(1) << index;
            }

            cache->bst.tree_length--;

            return data;
        }
    }

    data = lexbor_bst_remove_close(mraw->cache,
                                   lexbor_bst_root_ref(mraw->cache),
                                   size, NULL);

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    if (data != NULL) {
        meta = (uint8_t *) data - lexbor_mraw_meta_size();

        ASAN_UNPOISON_MEMORY_REGION(meta, lexbor_mraw_meta_size());
        ASAN_UNPOISON_MEMORY_REGION(data, lexbor_mraw_data_size(data));
    }
#endif

    return data;
}

lxb_inline void *
lexbor_mraw_mem_alloc(lexbor_mraw_t *mraw, size_t length)
{
    uint8_t *data;
    lexbor_mem_t *mem = mraw->mem;

    if (length == 0) {
        return NULL;
    }

    if ((mem->chunk->length + length) > mem->chunk->size) {
        lexbor_mem_chunk_t *chunk = mem->chunk;

        if ((SIZE_MAX - mem->chunk_length) == 0) {
            return NULL;
        }

        if (chunk->length == 0) {
            lexbor_mem_chunk_destroy(mem, chunk, false);

            if (lexbor_mem_chunk_init(mem, chunk, length) == NULL) {
                return NULL;
            }

            chunk->length = length;

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
            ASAN_POISON_MEMORY_REGION(chunk->data, chunk->size);
#endif

            return chunk->data;
        }

        size_t diff = lexbor_mem_align_floor(chunk->size - chunk->length);

        /* Save tail to cache */
        if (diff > lexbor_mraw_meta_size()) {
            diff -= lexbor_mraw_meta_size();

            lexbor_mraw_cache_insert(mraw,
                          lexbor_mraw_data_begin(&chunk->data[chunk->length]),
                          diff);

            chunk->length = chunk->size;
        }

        chunk->next = lexbor_mem_chunk_make(mem, length);
        if (chunk->next == NULL) {
            return NULL;
        }

        chunk->next->prev = chunk;
        mem->chunk = chunk->next;

        mem->chunk_length++;

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
        ASAN_POISON_MEMORY_REGION(mem->chunk->data, mem->chunk->size);
#endif
    }

    data = &mem->chunk->data[ mem->chunk->length ];
    mem->chunk->length += length;

    return data;
}

void *
lexbor_mraw_alloc(lexbor_mraw_t *mraw, size_t size)
{
    void *data;

    size = lexbor_mem_align(size);

    if (mraw->cache->tree_length != 0) {
        data = lexbor_mraw_cache_remove(mraw, size);
        if (data != NULL) {
            mraw->ref_count++;

            return data;
        }
    }

    data = lexbor_mraw_mem_alloc(mraw, (size + lexbor_mraw_meta_size()));

    if (data == NULL) {
        return NULL;
    }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    ASAN_UNPOISON_MEMORY_REGION(data, (size + lexbor_mraw_meta_size()));
#endif

    mraw->ref_count++;

    lexbor_mraw_meta_set(data, &size);
    return lexbor_mraw_data_begin(data);
}

void *
lexbor_mraw_calloc(lexbor_mraw_t *mraw, size_t size)
{
    void *data = lexbor_mraw_alloc(mraw, size);

    if (data != NULL) {
        memset(data, 0, lexbor_mraw_data_size(data));
    }

    return data;
}

/*
 * TODO: I don't really like this interface. Perhaps need to simplify.
 */
lxb_inline void *
lexbor_mraw_realloc_tail(lexbor_mraw_t *mraw, void *data, void *begin,
                         size_t size, size_t begin_len, size_t new_size,
                         bool *is_valid)
{
    size_t length;
    uint8_t *tmp;
    lexbor_mem_chunk_t *chunk = mraw->mem->chunk;

    if (chunk->size > (begin_len + new_size)) {
        *is_valid = true;

        if (new_size == 0) {
            mraw->ref_count--;

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
            ASAN_POISON_MEMORY_REGION(begin, size + lexbor_mraw_meta_size());
#endif

            chunk->length = begin_len - lexbor_mraw_meta_size();
            return NULL;
        }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
        ASAN_UNPOISON_MEMORY_REGION(begin, new_size + lexbor_mraw_meta_size());
#endif

        chunk->length = begin_len + new_size;
        memcpy(begin, &new_size, sizeof(size_t));

        return data;
    }

    /*
     * If the tail is short then we increase the current data.
     */
    if (begin_len == lexbor_mraw_meta_size()) {
#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
        ASAN_UNPOISON_MEMORY_REGION(chunk->data, chunk->size);
#endif
        *is_valid = true;

        length = lexbor_mem_align(new_size + lexbor_mraw_meta_size()
                                  + mraw->mem->chunk_min_size);

        tmp = lexbor_realloc(chunk->data, length + LEXBOR_MEM_CHUNK_GUARD);
        if (tmp == NULL) {
            return NULL;
        }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
        ASAN_POISON_MEMORY_REGION(tmp + length, LEXBOR_MEM_CHUNK_GUARD);
#endif

        chunk->data = tmp;
        chunk->size = length;
        chunk->length = new_size + lexbor_mraw_meta_size();

        lexbor_mraw_meta_set(tmp, &new_size);

        return lexbor_mraw_data_begin(tmp);
    }

    *is_valid = false;

    /*
     * Next, this piece will go into the cache.
     */
    size = lexbor_mem_align_floor(size + (chunk->size - chunk->length));
    memcpy(begin, &size, sizeof(size_t));

    chunk->length = chunk->size;

    return NULL;
}

void *
lexbor_mraw_realloc(lexbor_mraw_t *mraw, void *data, size_t new_size)
{
    void *begin;
    size_t size, begin_len;
    lexbor_mem_chunk_t *chunk = mraw->mem->chunk;

    begin = ((uint8_t *) data) - lexbor_mraw_meta_size();
    memcpy(&size, begin, sizeof(size_t));

    new_size = lexbor_mem_align(new_size);

    /*
     * Look, whether there is an opportunity
     * to prolong the current data in chunk?
     */
    if (chunk->length >= size) {
        begin_len = chunk->length - size;

        if (&chunk->data[begin_len] == data) {
            bool is_valid;
            void *ptr = lexbor_mraw_realloc_tail(mraw, data, begin,
                                                 size, begin_len, new_size,
                                                 &is_valid);
            if (is_valid == true) {
                return ptr;
            }
        }
    }

    if (new_size < size) {
        if (new_size == 0) {
            return lexbor_mraw_free(mraw, data);
        }

        size_t diff = lexbor_mem_align_floor(size - new_size);

        if (diff > lexbor_mraw_meta_size()) {
            memcpy(begin, &new_size, sizeof(size_t));

            begin = &((uint8_t *) data)[new_size];
            new_size = diff - lexbor_mraw_meta_size();

            lexbor_mraw_cache_insert(mraw, lexbor_mraw_data_begin(begin),
                                     new_size);
        }

        return data;
    }

    begin = lexbor_mraw_alloc(mraw, new_size);
    if (begin == NULL) {
        return NULL;
    }

    if (size != 0) {
        memcpy(begin, data, sizeof(uint8_t) * size);
    }

    lexbor_mraw_free(mraw, data);

    return begin;
}

void *
lexbor_mraw_free(lexbor_mraw_t *mraw, void *data)
{
    lexbor_mraw_cache_insert(mraw, data, lexbor_mraw_data_size(data));

    mraw->ref_count--;

    return NULL;
}

void *
lexbor_mraw_free_last(lexbor_mraw_t *mraw, void *data)
{
    size_t size;
    lexbor_mem_chunk_t *chunk;

    size = lexbor_mraw_data_size(data);
    chunk = mraw->mem->chunk;

    if (chunk->length < size || &chunk->data[chunk->length - size] != data) {
        return lexbor_mraw_free(mraw, data);
    }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    ASAN_POISON_MEMORY_REGION(((uint8_t *) data) - lexbor_mraw_meta_size(),
                              size + lexbor_mraw_meta_size());
#endif

    chunk->length -= size + lexbor_mraw_meta_size();
    mraw->ref_count--;

    return NULL;
}

/*
 * No inline functions for ABI.
 */
size_t
lexbor_mraw_data_size_noi(void *data)
{
    return lexbor_mraw_data_size(data);
}

void
lexbor_mraw_data_size_set_noi(void *data, size_t size)
{
    lexbor_mraw_data_size_set(data, size);
}

void *
lexbor_mraw_dup_noi(lexbor_mraw_t *mraw, const void *src, size_t size)
{
    return lexbor_mraw_dup(mraw, src, size);
}

bool
lexbor_mraw_join_noi(lexbor_mraw_t *mraw, void *data, void *next)
{
    return lexbor_mraw_join(mraw, data, next);
}
