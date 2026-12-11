--TEST--
FFI/JIT 074: Native callback wrapper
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
  $ffi = FFI::cdef("typedef int (*cb_t)(int); struct S { cb_t f; };");
  $s = $ffi->new("struct S");
  $s->f = function (int $v): int {
    return $v + 1;
  };
  $x = 0;
  for ($i = 0; $i < 5; $i++) {
    $x += ($s->f)($i);
  }
  var_dump($x);
}
test();
?>
--EXPECTF--
int(15)
