--TEST--
FFI: builtin new/cast/type lookups stay case-insensitive and do not hide short C names
--EXTENSIONS--
ffi
--SKIPIF--
<?php
try {
	FFI::cdef("int abs(int n); long labs(long n);", "libc.so.6");
} catch (Throwable $_) {
	die('skip libc.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef("int abs(int n); long labs(long n);", "libc.so.6");

$p = $ffi->NEW("int");
$p->cdata = 7;
var_dump($ffi->CAST("int", $p)->cdata);
var_dump(FFI::sizeof($ffi->TYPE("int")));

var_dump($ffi->abs(-2));
var_dump($ffi->labs(-3));

try {
	$ffi->ABS(-4);
} catch (FFI\Exception $e) {
	echo $e->getMessage(), "\n";
}
?>
--EXPECT--
int(7)
int(4)
int(2)
int(3)
Attempt to call undefined C function 'ABS'
