--TEST--
FFI: char arguments with length other than 1 must fail before the C call
--EXTENSIONS--
ffi
zend_test
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef(<<<HEADER
int ffi_char_call_count;
int ffi_identity_char(char c);
HEADER);

$ffi->ffi_char_call_count = 0;
var_dump($ffi->ffi_identity_char("A"));
var_dump($ffi->ffi_char_call_count);

try {
    $ffi->ffi_identity_char("AB");
    echo "long string accepted\n";
} catch (FFI\Exception $e) {
    echo $e->getMessage(), "\n";
}
var_dump($ffi->ffi_char_call_count);

try {
    $ffi->ffi_identity_char("");
    echo "empty string accepted\n";
} catch (FFI\Exception $e) {
    echo $e->getMessage(), "\n";
}
var_dump($ffi->ffi_char_call_count);
?>
--EXPECTF--
int(65)
int(1)
Passing incompatible %s
int(1)
Passing incompatible %s
int(1)
