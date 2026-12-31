--TEST--
FFI: completing an incomplete struct tag after a failed call
--EXTENSIONS--
ffi
--SKIPIF--
<?php
try {
    FFI::cdef("struct div_s; struct div_s div(int n, int d);", "libc.so.6");
} catch (Throwable $_) {
    die('skip libc.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef("struct div_s; struct div_s div(int n, int d);", "libc.so.6");
try {
    $ffi->div(7, 2);
    echo "call with incomplete tag succeeded\n";
} catch (FFI\Exception $e) {
    echo $e->getMessage(), "\n";
}
$ffi->new("struct div_s { int quot; int rem; }");
var_dump($ffi->div(7, 2)->quot);
var_dump($ffi->div(7, 2)->quot);
?>
--EXPECT--
Cannot prepare function call CIF
int(3)
int(3)
