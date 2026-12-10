--TEST--
FFI/JIT 008: Write Variable (struct ptr null)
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
    typedef struct _zend_test_ffi_file FILE;
    extern FILE *zend_test_ffi_ptr;
    EOF);

  $old = $ffi->zend_test_ffi_ptr;
  for ($i = 0; $i < 5; $i++) {
  	$ffi->zend_test_ffi_ptr = null;
  }
  $out = $ffi->zend_test_ffi_ptr;
  $ffi->zend_test_ffi_ptr = $old;
  var_dump($out);
}
test();
?>
--EXPECT--
NULL
