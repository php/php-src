--TEST--
posix_setrlimit(): limits beyond rlim_t
--EXTENSIONS--
posix
--SKIPIF--
<?php
if (!function_exists('posix_setrlimit')) die('skip posix_setrlimit() not found');
// rlim_t is as wide as size_t where PHP is not built with _FILE_OFFSET_BITS=64, e.g. on 32-bit glibc
if (PHP_SYS_SIZE >= PHP_INT_SIZE) die('skip only where rlim_t is narrower than zend_long');
$limits = posix_getrlimit(POSIX_RLIMIT_FSIZE);
if ($limits === false || $limits[1] !== 'unlimited') die('skip hard file size limit is not unlimited');
?>
--FILE--
<?php

function test(string $label, int $soft, int $hard): void {
	try {
		$ok = posix_setrlimit(POSIX_RLIMIT_FSIZE, $soft, $hard);
		echo $label, ': ', var_export($ok, true), ' ', json_encode(posix_getrlimit(POSIX_RLIMIT_FSIZE)), PHP_EOL;
	} catch (\ValueError $e) {
		echo $label, ': ', $e->getMessage(), PHP_EOL;
	}
}

test('soft 2**32', 2**32, -1);
test('soft 4096', 4096, -1);
test('soft 2**32 + 4096', 2**32 + 4096, -1);
test('soft 4096', 4096, -1);
test('soft PHP_INT_MAX', PHP_INT_MAX, -1);
test('soft 4096', 4096, -1);
test('soft 2**32 + 1, hard POSIX_RLIMIT_INFINITY', 2**32 + 1, POSIX_RLIMIT_INFINITY);
test('soft 2**33, hard 2**32', 2**33, 2**32);
test('soft 4096, hard 2**32 + 1', 4096, 2**32 + 1);

?>
--EXPECT--
soft 2**32: true ["unlimited","unlimited"]
soft 4096: true [4096,"unlimited"]
soft 2**32 + 4096: true ["unlimited","unlimited"]
soft 4096: true [4096,"unlimited"]
soft PHP_INT_MAX: true ["unlimited","unlimited"]
soft 4096: true [4096,"unlimited"]
soft 2**32 + 1, hard POSIX_RLIMIT_INFINITY: true ["unlimited","unlimited"]
soft 2**33, hard 2**32: posix_setrlimit(): Argument #2 ($soft_limit) must be lower or equal to 4294967296
soft 4096, hard 2**32 + 1: true [4096,"unlimited"]
