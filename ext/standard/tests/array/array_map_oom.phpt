--TEST--
array_map() with null callback finishes packed hash fill before returning on OOM
--SKIPIF--
<?php
if (getenv('USE_ZEND_ALLOC') === '0') die('skip requires ZendMM');
?>
--FILE--
<?php
$before = memory_get_usage();
$a = range(1, 512 * 1024);
$size = memory_get_usage() - $before;
$base = memory_get_usage();
register_shutdown_function(function () use ($base) {
    var_dump(memory_get_usage() - $base < 200000);
});
ini_set('memory_limit', memory_get_usage(true) + 2 * $size);
array_map(null, $a, $a, $a);
?>
--EXPECTF--
Fatal error: Allowed memory size of %d bytes exhausted %S(tried to allocate %d bytes) in %s on line %d
bool(true)
