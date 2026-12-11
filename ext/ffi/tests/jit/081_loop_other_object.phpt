--TEST--
FFI/JIT 081: A loop trace follows the CData passed on later calls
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
function sum_n($a, int $n) {
    $x = 0;
    for ($i = 0; $i < $n; $i++) {
        $x += $a[$i];
    }
    return $x;
}
function hit($fn) {
    try {
        $fn();
        echo "no throw\n";
    } catch (FFI\Exception $e) {
        echo $e->getMessage(), "\n";
    }
}

$ffi = FFI::cdef();
$a = $ffi->new("int32_t[4]");
$b = $ffi->new("int32_t[4]");
for ($i = 0; $i < 4; $i++) {
    $a[$i] = $i + 1;
    $b[$i] = ($i + 1) * 10;
}
var_dump(sum_n($a, 4));
var_dump(sum_n($b, 4));
var_dump(sum_n($b, 2));
var_dump(sum_n($a, 0));
hit(function () use ($b) { sum_n($b, 5); });
var_dump($b[0], $b[3]);
?>
--EXPECT--
int(10)
int(100)
int(30)
int(0)
C array index out of bounds
int(10)
int(40)
