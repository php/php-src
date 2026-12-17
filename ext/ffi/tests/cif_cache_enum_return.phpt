--TEST--
FFI: enum return reuses cached CIF on repeated calls
--EXTENSIONS--
ffi
zend_test
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef(<<<HEADER
enum bug_gh16013_enum {
	BUG_GH16013_A = 1,
	BUG_GH16013_B = 2,
};
enum bug_gh16013_enum bug_gh16013_return_enum(void);
HEADER);

var_dump($ffi->bug_gh16013_return_enum());
var_dump($ffi->bug_gh16013_return_enum());
?>
--EXPECT--
int(2)
int(2)