--TEST--
FFI: cached CIF for calls via function pointer CData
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
$ffi = FFI::cdef("size_t strlen(const char *s);", "libc.so.6");
$strlen = $ffi->strlen;

var_dump($strlen("a"));
var_dump($strlen("abcd"));
var_dump(($ffi->strlen)("xy"));
?>
--EXPECT--
int(1)
int(4)
int(2)