--TEST--
Fatal error backtrace on a timeout during an FFI call
--EXTENSIONS--
ffi
--SKIPIF--
<?php
if (PHP_VERSION_ID < 80500) die('skip fatal_error_backtraces is available as of PHP 8.5');
if (getenv('SKIP_SLOW_TESTS')) die('skip slow test');
try {
    FFI::cdef('int PKCS5_PBKDF2_HMAC_SHA1(const char *pass, int passlen, const unsigned char *salt, int saltlen, int iter, int keylen, unsigned char *out);', 'libcrypto.so.3');
} catch (Throwable $e) {
    die('skip libcrypto.so.3 not available');
}
?>
--INI--
ffi.enable=1
max_execution_time=1
fatal_error_backtraces=1
--FILE--
<?php
$ffi = FFI::cdef('
    int PKCS5_PBKDF2_HMAC_SHA1(
        const char *pass, int passlen,
        const unsigned char *salt, int saltlen,
        int iter, int keylen, unsigned char *out
    );
', 'libcrypto.so.3');

$output = $ffi->new('unsigned char[20]');

$ffi->PKCS5_PBKDF2_HMAC_SHA1(
    'password', 8, null, 0, 10_000_000, 20, $output,
);
?>
--EXPECTF--
Fatal error: Maximum execution time of 1 second exceeded in %s on line %d
Stack trace:
#0 {main}
