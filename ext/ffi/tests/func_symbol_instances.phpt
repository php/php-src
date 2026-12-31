--TEST--
FFI: repeated and nested calls on distinct FFI instances
--EXTENSIONS--
ffi
--SKIPIF--
<?php
try {
    FFI::cdef("int abs(int n); size_t strlen(const char *s);", "libc.so.6");
} catch (Throwable $_) {
    die('skip libc.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
function ffi_call_abs(FFI $ffi, int $n): int {
    return $ffi->abs($n);
}

$ffi1 = FFI::cdef("int abs(int n); size_t strlen(const char *s);", "libc.so.6");
$ffi2 = FFI::cdef("int abs(int n); size_t strlen(const char *s);", "libc.so.6");

var_dump(ffi_call_abs($ffi1, -3));
var_dump(ffi_call_abs($ffi2, -4));
var_dump($ffi1->abs($ffi1->abs(-5)));
var_dump($ffi1->strlen("abcd"));
var_dump($ffi2->strlen("xy"));

$m = "abs";
var_dump($ffi1->$m(-6));
?>
--EXPECT--
int(3)
int(4)
int(5)
int(4)
int(2)
int(6)
