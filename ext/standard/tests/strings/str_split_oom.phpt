--TEST--
str_split() finishes packed hash fill before returning on OOM
--SKIPIF--
<?php
if (getenv('USE_ZEND_ALLOC') === '0') die('skip requires ZendMM');
?>
--FILE--
<?php
$s = str_repeat('a', 8 * 1024 * 1024);
$base = memory_get_usage();
register_shutdown_function(function () use ($base) {
    var_dump(memory_get_usage() - $base < 200000);
});
ini_set('memory_limit', memory_get_usage(true) + 2 * strlen($s));
str_split($s, 16);
?>
--EXPECTF--
Fatal error: Allowed memory size of %d bytes exhausted %S(tried to allocate %d bytes) in %s on line %d
bool(true)
