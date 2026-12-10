--TEST--
FFI/JIT 007: Write Variable (scalar cdata)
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
    FFI::cdef("extern intptr_t zend_test_ffi_int;");
} catch (Throwable $_) {
    die('skip zend_test FFI symbols not exported');
}
?>
--FILE--
<?php
function test() {
  $ffi = FFI::cdef(<<<EOF
    extern intptr_t zend_test_ffi_int;
    EOF);

  $old = $ffi->zend_test_ffi_int;
  $x = $ffi->cast('intptr_t', 42);
  var_dump($x);
  for ($i = 0; $i < 5; $i++) {
  	$ffi->zend_test_ffi_int = $x;
  }
  $out = $ffi->zend_test_ffi_int;
  $ffi->zend_test_ffi_int = $old;
  var_dump($out);
}
test();
?>
--EXPECTF--
object(FFI\CData:int%d_t)#%d (1) {
  ["cdata"]=>
  int(42)
}
int(42)
