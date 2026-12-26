--TEST--
FFI: persistent preload scope reuses the last resolved C function
--EXTENSIONS--
ffi
--SKIPIF--
<?php
if (substr(PHP_OS, 0, 3) == 'WIN') die('skip not for Windows');
try {
	FFI::cdef("int abs(int n);", "libc.so.6");
} catch (Throwable $_) {
	die('skip libc.so.6 not available');
}
?>
--INI--
ffi.enable=1
ffi.preload={PWD}/get_func_inline_cache_preload.h
--FILE--
<?php
$ffi = FFI::scope("TEST_GET_FUNC_CACHE");

$sum = 0;
for ($i = 0; $i < 3; $i++) {
	$sum += $ffi->abs(-1);
	$sum += $ffi->strlen("ab");
}
var_dump($sum);

$m = "abs";
var_dump($ffi->$m(-6));
var_dump($ffi->strlen("xyz"));
?>
--EXPECT--
int(9)
int(6)
int(3)
