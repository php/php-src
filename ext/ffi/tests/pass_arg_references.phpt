--TEST--
FFI: trampoline accepts arguments passed by reference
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
$ffi = FFI::cdef("
    int abs(int n);
    size_t strlen(const char *s);
", "libc.so.6");

$n = -7;
var_dump($ffi->abs($n));

$s = "abcd";
var_dump($ffi->strlen($s));

$abs = $ffi->abs;
var_dump($abs($n));
?>
--EXPECT--
int(7)
int(4)
int(7)
