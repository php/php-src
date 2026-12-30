/*
 * Copyright (C) 2018-2019 Alexander Borisov
 *
 * Author: Alexander Borisov <borisov@lexbor.com>
 */

#include "lexbor/core/dobject.h"


#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    #include <sanitizer/asan_interface.h>
#endif


lexbor_dobject_t *
lexbor_dobject_create(void)
{
    return lexbor_calloc(1, sizeof(lexbor_dobject_t));
}

lxb_status_t
lexbor_dobject_init(lexbor_dobject_t *dobject,
                    size_t chunk_size, size_t struct_size)
{
    lxb_status_t status;

    if (dobject == NULL) {
        return LXB_STATUS_ERROR_OBJECT_IS_NULL;
    }

    if (chunk_size == 0 || struct_size == 0) {
        return LXB_STATUS_ERROR_WRONG_ARGS;
    }

    if (struct_size > lexbor_mem_align_floor(SIZE_MAX)) {
        return LXB_STATUS_ERROR_OVERFLOW;
    }

    struct_size = lexbor_mem_align(struct_size);

    if (chunk_size > SIZE_MAX / struct_size) {
        return LXB_STATUS_ERROR_OVERFLOW;
    }

    /* Set params */
    dobject->allocated = 0UL;
    dobject->struct_size = struct_size;

    /* Init memory */
    dobject->mem = lexbor_mem_create();

    status = lexbor_mem_init(dobject->mem, chunk_size * struct_size);
    if (status) {
        return status;
    }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    ASAN_POISON_MEMORY_REGION(dobject->mem->chunk->data,
                              dobject->mem->chunk->size);
#endif

    /* Array */
    dobject->cache = lexbor_array_create();

    status = lexbor_array_init(dobject->cache, chunk_size);
    if (status)
        return status;

    return LXB_STATUS_OK;
}

void
lexbor_dobject_clean(lexbor_dobject_t *dobject)
{
    if (dobject != NULL) {
        dobject->allocated = 0UL;

        if (dobject->mem != NULL && dobject->mem->chunk != NULL) {
            lexbor_mem_clean(dobject->mem);

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
            ASAN_POISON_MEMORY_REGION(dobject->mem->chunk->data,
                                      dobject->mem->chunk->size);
#endif
        }

        lexbor_array_clean(dobject->cache);
    }
}

void
lexbor_dobject_rewind(lexbor_dobject_t *dobject)
{
    lexbor_mem_t *mem;
    lexbor_mem_chunk_t *chunk, *prev;

    mem = dobject->mem;
    chunk = mem->chunk->prev;

    while (chunk != NULL) {
        prev = chunk->prev;

        lexbor_mem_chunk_destroy(mem, chunk, true);

        chunk = prev;
    }

    mem->chunk->prev = NULL;
    mem->chunk->length = 0;

    mem->chunk_first = mem->chunk;
    mem->chunk_length = 1;

    dobject->cache->length = 0;
    dobject->allocated = 0UL;

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    ASAN_POISON_MEMORY_REGION(mem->chunk->data, mem->chunk->size);
#endif
}

lexbor_dobject_t *
lexbor_dobject_destroy(lexbor_dobject_t *dobject, bool destroy_self)
{
    if (dobject == NULL)
        return NULL;

    dobject->mem = lexbor_mem_destroy(dobject->mem, true);
    dobject->cache = lexbor_array_destroy(dobject->cache, true);

    if (destroy_self == true) {
        return lexbor_free(dobject);
    }

    return dobject;
}

void *
lexbor_dobject_alloc(lexbor_dobject_t *dobject)
{
    void *data;
    lexbor_mem_t *mem;
    lexbor_array_t *cache;
    lexbor_mem_chunk_t *chunk;

    cache = dobject->cache;

    if (cache->length != 0) {
        dobject->allocated++;

        cache->length--;
        data = cache->list[cache->length];

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
        ASAN_UNPOISON_MEMORY_REGION(data, dobject->struct_size);
#endif

        return data;
    }

    mem = dobject->mem;
    chunk = mem->chunk;

    if ((chunk->length + dobject->struct_size) > chunk->size) {
        if (chunk->size <= SIZE_MAX / 2) {
            mem->chunk_min_size = chunk->size * 2;
        }
        else {
            mem->chunk_min_size = chunk->size;
        }

        data = lexbor_mem_alloc(mem, dobject->struct_size);
        if (data == NULL) {
            return NULL;
        }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
        ASAN_POISON_MEMORY_REGION(mem->chunk->data, mem->chunk->size);
#endif
    }
    else {
        data = &chunk->data[chunk->length];
        chunk->length += dobject->struct_size;
    }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    ASAN_UNPOISON_MEMORY_REGION(data, dobject->struct_size);
#endif

    dobject->allocated++;

    return data;
}

void *
lexbor_dobject_calloc(lexbor_dobject_t *dobject)
{
    void *data = lexbor_dobject_alloc(dobject);

    if (data != NULL) {
        memset(data, 0, dobject->struct_size);
    }

    return data;
}

void *
lexbor_dobject_free(lexbor_dobject_t *dobject, void *data)
{
    lexbor_array_t *cache;

    if (data == NULL) {
        return NULL;
    }

#if defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    ASAN_POISON_MEMORY_REGION(data, dobject->struct_size);
#endif

    cache = dobject->cache;

    if (cache->length < cache->size) {
        cache->list[cache->length] = data;
        cache->length++;
    }
    else if (lexbor_array_push(cache, data) != LXB_STATUS_OK) {
        return data;
    }

    dobject->allocated--;

    return NULL;
}

void *
lexbor_dobject_rewind_alloc(lexbor_dobject_t *dobject)
{
#if !defined(LEXBOR_HAVE_ADDRESS_SANITIZER)
    lexbor_mem_chunk_t *chunk;

    chunk = dobject->mem->chunk;

    if (chunk == dobject->mem->chunk_first) {
        chunk->length = dobject->struct_size;

        dobject->cache->length = 0;
        dobject->allocated = 1UL;

        return chunk->data;
    }
#endif

    lexbor_dobject_rewind(dobject);

    return lexbor_dobject_alloc(dobject);
}

void *
lexbor_dobject_by_absolute_position(lexbor_dobject_t *dobject, size_t pos)
{
    size_t chunk_pos;
    lexbor_mem_chunk_t *chunk;

    if (pos > (SIZE_MAX / dobject->struct_size)) {
        return NULL;
    }

    chunk_pos = pos * dobject->struct_size;
    chunk = dobject->mem->chunk_first;

    while (chunk_pos >= chunk->size) {
        chunk_pos -= chunk->size;
        chunk = chunk->next;

        if (chunk == NULL) {
            return NULL;
        }
    }

    if (chunk_pos >= chunk->length) {
        return NULL;
    }

    return &chunk->data[chunk_pos];
}

/*
 * No inline functions for ABI.
 */
size_t
lexbor_dobject_allocated_noi(lexbor_dobject_t *dobject)
{
    return lexbor_dobject_allocated(dobject);
}

size_t
lexbor_dobject_cache_length_noi(lexbor_dobject_t *dobject)
{
    return lexbor_dobject_cache_length(dobject);
}
