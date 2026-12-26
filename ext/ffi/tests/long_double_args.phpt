--TEST--
FFI: long double arguments use a correctly sized and aligned slot
--EXTENSIONS--
ffi
--SKIPIF--
<?php
try {
    FFI::cdef("long double fabsl(long double x);", "libm.so.6");
} catch (Throwable $_) {
    die('skip libm.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef(<<<HEADER
long double fabsl(long double x);
long double ldexpl(long double x, int exp);
long double fmal(long double x, long double y, long double z);
HEADER, "libm.so.6");

var_dump($ffi->fabsl(-2.5));
var_dump($ffi->ldexpl(1.5, 2));
var_dump($ffi->fmal(2.0, 3.0, 1.0));
var_dump($ffi->fabsl(-2.5));
var_dump($ffi->ldexpl(1.5, 2));
var_dump($ffi->fmal(2.0, 3.0, 1.0));
?>
--EXPECT--
float(2.5)
float(6)
float(7)
float(2.5)
float(6)
float(7)
