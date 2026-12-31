--TEST--
FFI: CData function pointer calls use a specialized handler
--EXTENSIONS--
ffi
zend_test
--SKIPIF--
<?php
try {
	FFI::cdef("int abs(int n); char *strchr(const char *s, int c);", "libc.so.6");
} catch (Throwable $_) {
	die('skip libc.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
$libc = FFI::cdef("int abs(int n); char *strchr(const char *s, int c);", "libc.so.6");
$zend = FFI::cdef("const char *get_zend_version(void);");

$abs = $libc->abs;
$strchr = $libc->strchr;
$version = $zend->get_zend_version;

var_dump($abs(-9));
var_dump($abs(-9));
var_dump(FFI::string($strchr("abcd", 99)));
var_dump(is_callable($version));
var_dump(str_starts_with($version(), "Zend Engine"));

function ffi_call_ptr($fn, ...$args) {
	return $fn(...$args);
}

var_dump(ffi_call_ptr($abs, -3));
var_dump($abs(-4));
?>
--EXPECT--
int(9)
int(9)
string(2) "cd"
bool(true)
bool(true)
int(3)
int(4)
