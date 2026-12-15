--TEST--
UAF on EX(func)->common.function_name when freeing FFI trampolines
--EXTENSIONS--
ffi
zend_test
--ENV--
USE_ZEND_ALLOC=0
--SKIPIF--
<?php
if (getenv("ZEND_MM_DEBUG")) {
    die("skip zend_test.observe_opline_in_zendmm not compatible with ZEND_MM_DEBUG");
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
class MagicSink {
    public function __call(string $name, array $args): int {
        return $args[0];
    }
}

$ffi = FFI::cdef('int abs(int x);');
$m = new MagicSink();

ini_set('zend_test.observe_opline_in_zendmm', '1');
var_dump($m->dyn($ffi->{str_repeat('a', 1) . 'bs'}(-42)));
ini_set('zend_test.observe_opline_in_zendmm', '0');
echo "Done.\n";
?>
--EXPECT--
int(42)
Done.
