--TEST--
FFI/JIT 082: Reassigning the CData or the limit stays inside the loop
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
function sum_switch($a, $b) {
    $x = 0;
    for ($i = 0; $i < 2; $i++) {
        $x += $a[$i];
        $a = $b;
    }
    return $x;
}
function sum_grow($a) {
    $n = 2;
    $x = 0;
    for ($i = 0; $i < $n; $i++) {
        $x += $a[$i];
        $n++;
    }
    return $x;
}

$ffi = FFI::cdef();
$a = $ffi->new("int32_t[4]");
$b = $ffi->new("int32_t[4]");
$a[0] = 1;
$a[1] = 10;
$b[0] = 5;
$b[1] = 7;
var_dump(sum_switch($a, $b));
var_dump($a[0], $b[1]);

for ($i = 0; $i < 4; $i++) {
    $a[$i] = $i + 1;
}
try {
    var_dump(sum_grow($a));
    echo "no throw\n";
} catch (FFI\Exception $e) {
    echo $e->getMessage(), "\n";
}
var_dump($a[0], $a[3]);
?>
--EXPECT--
int(8)
int(1)
int(7)
C array index out of bounds
int(1)
int(4)
