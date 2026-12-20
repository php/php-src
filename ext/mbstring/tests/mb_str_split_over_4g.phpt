--TEST--
mb_str_split() on a string with more than 4G characters fails as too large
--EXTENSIONS--
mbstring
--INI--
memory_limit=6G
--SKIPIF--
<?php
if (PHP_INT_SIZE != 8) die('skip 64-bit only');
if (!getenv('RUN_RESOURCE_HEAVY_TESTS')) die('skip resource-heavy test');
?>
--FILE--
<?php
// The number of chunks (4G + 1) does not fit into the uint32_t array size
mb_str_split(str_repeat("a", 4 * 1024 * 1024 * 1024 + 1), 1, "UTF-8");
echo "not reached\n";
?>
--EXPECTF--
Fatal error: Possible integer overflow in memory allocation (%d * %d + %d) in %s on line %d
