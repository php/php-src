--TEST--
FFI: array lengths beyond SIZE_MAX are rejected on narrow size_t
--EXTENSIONS--
ffi
--INI--
ffi.enable=1
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
?>
--FILE--
<?php
/* An array of zero-size elements (GNU C) never overflows in size, but its
 * length still has to fit a size_t, the same as for any other array. */
$len = 2 ** (PHP_SYS_SIZE * 8);  // SIZE_MAX + 1

$cases = [
    'FFI::arrayType()' =>
        fn() => FFI::arrayType(FFI::cdef("struct e {};")->type('struct e'), [$len]),
    'FFI::arrayType() outer dimension' =>
        fn() => FFI::arrayType(FFI::cdef("struct e {};")->type('struct e'), [$len, 2]),
    'cdef array' =>
        fn() => FFI::cdef("struct e {}; typedef struct e t[$len];"),
    'cdef nested declarator' =>
        fn() => FFI::cdef("struct e {}; typedef struct e (t[$len]);"),
];

foreach ($cases as $label => $fn) {
    try {
        $fn();
        echo "$label: unexpected success\n";
    } catch (FFI\Exception $e) {
        echo "$label: ", $e::class, ": ", $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
FFI::arrayType(): FFI\Exception: array size is too large
FFI::arrayType() outer dimension: FFI\Exception: array size is too large
cdef array: FFI\ParserException: Array size is too large at line 1
cdef nested declarator: FFI\ParserException: Array size is too large at line 1
