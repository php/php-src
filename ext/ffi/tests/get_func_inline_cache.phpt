--TEST--
FFI: per-object method cache returns the right C function across repeated and alternating calls
--EXTENSIONS--
ffi
--SKIPIF--
<?php
try {
	FFI::cdef("int abs(int n); size_t strlen(const char *s); int atoi(const char *s);", "libc.so.6");
} catch (Throwable $_) {
	die('skip libc.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
$ffi1 = FFI::cdef("int abs(int n); size_t strlen(const char *s); int atoi(const char *s);", "libc.so.6");
$ffi2 = FFI::cdef("int abs(int n); size_t strlen(const char *s); int atoi(const char *s);", "libc.so.6");

$sum = 0;
for ($i = 0; $i < 3; $i++) {
	$sum += $ffi1->abs(-1);
	$sum += $ffi1->strlen("ab");
	$sum += $ffi1->atoi("4");
	$sum += $ffi2->abs(-4);
}
var_dump($sum);

$m = "abs";
var_dump($ffi1->$m(-6));
var_dump($ffi2->strlen("xyz"));
var_dump($ffi1->atoi("12"));
?>
--EXPECT--
int(33)
int(6)
int(3)
int(12)
