--TEST--
FFI: many repeated non-variadic calls with cached CIF
--EXTENSIONS--
ffi
--SKIPIF--
<?php
try {
    FFI::cdef("int abs(int n);", "libc.so.6");
} catch (Throwable $_) {
    die('skip libc.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef("int abs(int n);", "libc.so.6");

$sum = 0;
for ($i = -64; $i <= 64; $i++) {
    $sum += $ffi->abs($i);
}
var_dump($sum);
?>
--EXPECT--
int(4160)