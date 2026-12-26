--TEST--
FFI: calls with up to 8 arguments and more than 8 arguments
--EXTENSIONS--
ffi
zend_test
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef(<<<HEADER
int ffi_identity_char(char c);
int ffi_sum9(int a, int b, int c, int d, int e, int f, int g, int h, int i);
HEADER);

var_dump($ffi->ffi_identity_char("Z"));
var_dump($ffi->ffi_sum9(1, 2, 3, 4, 5, 6, 7, 8, 9));
var_dump($ffi->ffi_sum9(1, 2, 3, 4, 5, 6, 7, 8, 9));
?>
--EXPECT--
int(90)
int(45)
int(45)
