--TEST--
Large allocation at memory_limit succeeds when zend_mm_gc() can release a chunk
--SKIPIF--
<?php
if (getenv("USE_ZEND_ALLOC") === "0") {
    die("skip requires ZendMM");
}
?>
--INI--
memory_limit=16M
--FILE--
<?php

const MEMORY_LIMIT = 16 * 1024 * 1024;
const CHUNK_SIZE = 2 * 1024 * 1024;
const PAGE_SIZE = 4096;

// Use a huge block to leave room for exactly one more chunk under memory_limit
// (with some margin so that a second one can not fit).
$huge = str_repeat('a', MEMORY_LIMIT - memory_get_usage(true) - CHUNK_SIZE - CHUNK_SIZE / 2);

// Preallocate, so that the array is not reallocated in the new chunk
$strings = array_fill(0, CHUNK_SIZE / 2048, null);

// Allocate small blocks until a new chunk is allocated
$real_usage = memory_get_usage(true);
for ($i = 0; memory_get_usage(true) === $real_usage; $i++) {
    // Length is not constant, so that this is not evaluated at compile time
    $strings[$i] = str_repeat('b', 2000 + $i % 2);
}

// The new chunk now holds only free small blocks. These are retained in the
// free lists until zend_mm_gc() is called, so the chunk is not released yet.
unset($strings);

// This is a large block (not a huge one) that requires all the pages of a
// chunk, so it doesn't fit in any existing one. We can not allocate a new chunk
// without exceeding memory_limit, but zend_mm_gc() will release the one
// allocated above and move it to the chunk cache, so the allocation should
// succeed.
$large = str_repeat('c', CHUNK_SIZE - PAGE_SIZE - 1024);

var_dump(strlen($large));
var_dump(memory_get_usage(true) <= MEMORY_LIMIT);

?>
--EXPECT--
int(2092032)
bool(true)
