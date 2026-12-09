--TEST--
FFI/JIT 072: Array bounds checks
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
  $a = FFI::cdef()->new("int32_t[4]");
  for ($i = 0; $i < 4; $i++) {
    $a[$i] = $i + 1;
  }
  $x = 0;
  for ($i = 0; $i < 4; $i++) {
    $x += $a[$i];
  }
  var_dump($x);
  try {
    $a[-1] = 7;
    echo "negative accepted\n";
  } catch (FFI\Exception $e) {
    echo $e->getMessage(), "\n";
  }
  try {
    $y = $a[4];
    echo "oob accepted\n";
  } catch (FFI\Exception $e) {
    echo $e->getMessage(), "\n";
  }
  var_dump($a[0]);
}
test();
?>
--EXPECTF--
int(10)
C array index out of bounds
C array index out of bounds
int(1)
