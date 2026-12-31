--TEST--
FFI: repeated non-variadic and variadic calls reuse prepared CIF
--EXTENSIONS--
ffi
--SKIPIF--
<?php
try {
    FFI::cdef("size_t strlen(const char *s);", "libc.so.6");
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
int printf(const char *format, ...);
HEADER, "libc.so.6");

// Non-variadic: first call prepares CIF, subsequent calls must reuse it.
var_dump($ffi->strlen("abc"));
var_dump($ffi->strlen("abcdef"));
var_dump($ffi->abs(-7));
var_dump($ffi->abs(11));

// Variadic still works (CIF cannot be fully cached across different arg counts).
$ffi->printf("hello %s %d\n", "world", 42);
$ffi->printf("only-string %s\n", "ok");
?>
--EXPECT--
int(3)
int(6)
int(7)
int(11)
hello world 42
only-string ok
