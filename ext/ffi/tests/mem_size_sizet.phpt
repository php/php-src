--TEST--
FFI::memcpy(), FFI::memcmp(), FFI::memset() and FFI::string() with a size beyond size_t on narrow size_t
--EXTENSIONS--
ffi
--INI--
ffi.enable=1
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
?>
--FILE--
<?php
/* Truncated to size_t, a size of 2**32 + 3 would access 3 bytes instead */
$ffi = FFI::cdef();
$array = $ffi->new("char[4]");
FFI::memcpy($array, "abcd", 4);
$pointer = FFI::addr($array[0]);
$size = 2**32 + 3;

$cases = [
    'FFI::memcpy($pointer, $pointer)' => fn() => FFI::memcpy($pointer, $pointer, $size),
    'FFI::memcmp($pointer, $pointer)' => fn() => FFI::memcmp($pointer, $pointer, $size),
    'FFI::memset($pointer, ord("x"))' => fn() => FFI::memset($pointer, ord("x"), $size),
];
foreach ($cases as $label => $case) {
    try {
        $result = var_export($case(), true);
        echo "$label: $result\n";
    } catch (Throwable $e) {
        echo "$label: ", $e::class, ": ", $e->getMessage(), "\n";
    }
}

/* On 64-bit, allocating a string of this size fails */
var_dump(FFI::string($pointer, $size));
?>
--EXPECTF--
FFI::memcpy($pointer, $pointer): ValueError: FFI::memcpy(): Argument #3 ($size) must be less than or equal to %d
FFI::memcmp($pointer, $pointer): ValueError: FFI::memcmp(): Argument #3 ($size) must be less than or equal to %d
FFI::memset($pointer, ord("x")): ValueError: FFI::memset(): Argument #3 ($size) must be less than or equal to %d

Fatal error: Possible integer overflow in memory allocation (4294967299 + %d) in %s on line %d
