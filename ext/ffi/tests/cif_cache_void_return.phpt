--TEST--
FFI: void return and repeated calls reuse cached CIF
--EXTENSIONS--
ffi
zend_test
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef(<<<HEADER
void bug_gh9090_void_none(void);
void bug_gh9090_void_int_char(int i, char *s);
HEADER);

$ffi->bug_gh9090_void_none();
$ffi->bug_gh9090_void_none();
$ffi->bug_gh9090_void_int_char(7, "cif");
?>
--EXPECT--
bug_gh9090_none
bug_gh9090_none
bug_gh9090_int_char 7 cif