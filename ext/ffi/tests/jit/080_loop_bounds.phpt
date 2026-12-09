--TEST--
FFI/JIT 080: Loop-invariant array bounds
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
function fill_n($a, int $n) {
    for ($i = 0; $i < $n; $i++) {
        $a[$i] = $i + 1;
    }
}
function sum_n($a, int $n) {
    $x = 0;
    for ($i = 0; $i < $n; $i++) {
        $x += $a[$i];
    }
    return $x;
}
function sum_le($a, int $n) {
    $x = 0;
    for ($i = 0; $i <= $n; $i++) {
        $x += $a[$i];
    }
    return $x;
}
function sum_field($s, int $n) {
    $x = 0;
    for ($i = 0; $i < $n; $i++) {
        $x += $s->a[$i];
    }
    return $x;
}
function sum_neg($a) {
    $x = 0;
    for ($i = -1; $i < 2; $i++) {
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

$ffi = FFI::cdef("typedef struct { int32_t a[4]; } S;");
$a = $ffi->new("int32_t[4]");
fill_n($a, 4);
var_dump(sum_n($a, 4));
var_dump(sum_n($a, 0));
var_dump(sum_n($a, 2));
var_dump(sum_le($a, 3));
hit(function () use ($a) { fill_n($a, 5); });
hit(function () use ($a) { sum_n($a, 5); });

$s = $ffi->new("S");
for ($i = 0; $i < 4; $i++) {
    $s->a[$i] = $i + 1;
}
var_dump(sum_field($s, 4));
var_dump(sum_field($s, 2));
hit(function () use ($s) { sum_field($s, 5); });
hit(function () use ($a) { sum_neg($a); });
?>
--EXPECT--
int(10)
int(0)
int(3)
int(10)
C array index out of bounds
C array index out of bounds
int(10)
int(3)
C array index out of bounds
C array index out of bounds
