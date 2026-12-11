--TEST--
FFI/JIT 011: Modify Variable (struct ptr)
--EXTENSIONS--
ffi
zend_test
--INI--
ffi.enable=1
;opcache.jit=tracing
opcache.jit_hot_loop=1
opcache.jit_hot_func=0
opcache.jit_hot_return=0
opcache.jit_hot_side_exit=0
;opcache.jit_debug=0x180005
--SKIPIF--
<?php
try {
    FFI::cdef("extern void *zend_test_ffi_ptr;");
} catch (Throwable $_) {
    die('skip zend_test FFI symbols not exported');
}
?>
--FILE--
<?php
function test() {
  $ffi = FFI::cdef(<<<EOF
    typedef struct _zend_test_ffi_file {int32_t x;} FILE;
    extern FILE *zend_test_ffi_ptr;
    EOF);

  $old = $ffi->zend_test_ffi_ptr;
  $ffi->zend_test_ffi_ptr = $old;
  $ffi->zend_test_ffi_ptr = $ffi->cast('FILE*', 42);
  for ($i = 0; $i < 5; $i++) {
  	$ffi->zend_test_ffi_ptr += $i;
  }
  $out = $ffi->cast('intptr_t', $ffi->zend_test_ffi_ptr)->cdata;
  $ffi->zend_test_ffi_ptr = $old;
  var_dump($out);
}
test();
?>
--EXPECT--
int(82)
