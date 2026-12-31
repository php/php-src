--TEST--
FFI: cached return conversion for pointers, const char*, scalars and structs
--EXTENSIONS--
ffi
zend_test
--SKIPIF--
<?php
try {
	FFI::cdef("void *malloc(size_t size); void free(void *ptr); char *strchr(const char *s, int c);", "libc.so.6");
	FFI::cdef("double fabs(double x);", "libm.so.6");
} catch (Throwable $_) {
	die('skip libc.so.6 or libm.so.6 not available');
}
try {
	FFI::cdef("extern void *zend_printf;");
} catch (Throwable $e) {
	die('skip PHP symbols not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
require_once('utils.inc');

$libc = FFI::cdef(<<<HEADER
void *malloc(size_t size);
void free(void *ptr);
char *strchr(const char *s, int c);
int abs(int n);
void *memset(void *s, int c, size_t n);
HEADER, "libc.so.6");

$libm = FFI::cdef("double fabs(double x);", "libm.so.6");

$zend = FFI::cdef("const char *get_zend_version(void);");

$header = <<<HEADER
struct bug_gh16013_int_struct {
	int field;
};
enum bug_gh16013_enum {
	BUG_GH16013_A = 1,
	BUG_GH16013_B = 2,
};
struct bug_gh16013_int_struct bug_gh16013_return_struct();
enum bug_gh16013_enum bug_gh16013_return_enum();
HEADER;

if (PHP_OS_FAMILY !== 'Windows') {
	$test = FFI::cdef($header);
} else {
	try {
		$test = FFI::cdef($header, 'php_zend_test.dll');
	} catch (FFI\Exception $ex) {
		$test = FFI::cdef($header, ffi_get_php_dll_name());
	}
}

var_dump($libc->abs(-7));
var_dump($libm->fabs(-1.5));

$ptr = $libc->malloc(4);
var_dump($ptr instanceof FFI\CData);
$libc->memset($ptr, 0, 4);
$libc->free($ptr);

var_dump($libc->strchr("abc", 122));
$found = $libc->strchr("abc", 98);
var_dump($found instanceof FFI\CData);
var_dump(FFI::string($found));

$version = $zend->get_zend_version();
var_dump(is_string($version));
var_dump(str_starts_with($version, "Zend Engine"));

$s = $test->bug_gh16013_return_struct();
var_dump($s instanceof FFI\CData);
var_dump($s->field);
var_dump($test->bug_gh16013_return_enum());
?>
--EXPECT--
int(7)
float(1.5)
bool(true)
NULL
bool(true)
string(2) "bc"
bool(true)
bool(true)
bool(true)
int(123456789)
int(2)
