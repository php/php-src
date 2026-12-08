--TEST--
FFI: each declared function prepares and reuses its own CIF
--EXTENSIONS--
ffi
--SKIPIF--
<?php
try {
    FFI::cdef("int strcmp(const char *a, const char *b);", "libc.so.6");
} catch (Throwable $_) {
    die('skip libc.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef(<<<HEADER
size_t strlen(const char *s);
int abs(int n);
int strcmp(const char *a, const char *b);
HEADER, "libc.so.6");

var_dump($ffi->strcmp("b", "a"));
var_dump($ffi->strcmp("a", "b"));
var_dump($ffi->strlen(""));
var_dump($ffi->strlen("0123456789"));
var_dump($ffi->abs(0));
var_dump($ffi->abs(-100));
?>
--EXPECT--
int(1)
int(-1)
int(0)
int(10)
int(0)
int(100)