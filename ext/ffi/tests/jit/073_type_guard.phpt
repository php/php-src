--TEST--
FFI/JIT 073: Distinct non-persistent struct types
--EXTENSIONS--
ffi
--INI--
ffi.enable=1
;opcache.jit=tracing
opcache.jit_hot_loop=1
opcache.jit_hot_func=0
opcache.jit_hot_return=0
opcache.jit_hot_side_exit=0
--FILE--
<?php
function test() {
  $a = FFI::cdef()->new("struct { int32_t a; int32_t b; }");
  $b = FFI::cdef()->new("struct { int32_t b; int32_t a; }");
  $a->a = 2;
  $a->b = 20;
  $b->b = 30;
  $b->a = 3;
  $x = 0;
  for ($i = 0; $i < 5; $i++) {
    $x += $a->a + $b->a;
  }
  var_dump($x);
}
test();
?>
--EXPECTF--
int(25)
