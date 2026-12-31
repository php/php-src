--TEST--
FFI: scalar argument fast paths convert bool, int, float and one-byte strings
--EXTENSIONS--
ffi
zend_test
--SKIPIF--
<?php
try {
	FFI::cdef("int abs(int n);", "libc.so.6");
	FFI::cdef("double fabs(double x);", "libm.so.6");
} catch (Throwable $_) {
	die('skip libc.so.6 or libm.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
$libc = FFI::cdef("int abs(int n);", "libc.so.6");

$libm = FFI::cdef("double fabs(double x);", "libm.so.6");

$ffi = FFI::cdef(<<<HEADER
int ffi_identity_char(char c);
void bug_gh9090_void_int_char_var(int i, char *fmt, ...);
HEADER);

var_dump($libc->abs(true));
var_dump($libc->abs(false));
var_dump($libc->abs(-3.9));
var_dump($libm->fabs(4));
var_dump($libm->fabs(true));
var_dump($libm->fabs(false));

$n = -5;
var_dump($libc->abs($n));
$f = 2.5;
var_dump($libm->fabs($f));

var_dump($ffi->ffi_identity_char("Q"));

$ffi->bug_gh9090_void_int_char_var(true, "%s", "ok");
$ffi->bug_gh9090_void_int_char_var(-2.2, "%s", "ok");
?>
--EXPECT--
int(1)
int(0)
int(3)
float(4)
float(1)
float(0)
int(5)
float(2.5)
int(81)
bug_gh9090_void_int_char_var ok
bug_gh9090_void_int_char_var ok
