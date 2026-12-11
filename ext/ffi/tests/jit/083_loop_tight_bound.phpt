--TEST--
FFI/JIT 083: The shortest array and a non-zero field offset bound the loop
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
function sum_both($short, $long, int $n) {
    $x = 0;
    for ($i = 0; $i < $n; $i++) {
        $x += $long[$i];
        $x += $short[$i];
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
function fill_field($s, int $n) {
    for ($i = 0; $i < $n; $i++) {
        $s->a[$i] = ($i + 1) * 3;
    }
}
function sum_call($a, int $n) {
    $x = 0;
    for ($i = 0; $i < $n; $i++) {
        $x += $a[$i] + id(0);
    }
    return $x;
}
function id($v) {
    return $v;
}
function hit($fn) {
    try {
        $fn();
        echo "no throw\n";
    } catch (FFI\Exception $e) {
        echo $e->getMessage(), "\n";
    }
}

$ffi = FFI::cdef("typedef struct { int32_t head; int32_t a[4]; int32_t tail; } S;");
$short = $ffi->new("int32_t[2]");
$long = $ffi->new("int32_t[4]");
$short[0] = 1;
$short[1] = 2;
$long[0] = 10;
$long[1] = 20;
$long[2] = 30;
$long[3] = 40;
var_dump(sum_both($short, $long, 2));
hit(function () use ($short, $long) { sum_both($short, $long, 3); });
var_dump($short[0], $short[1], $long[3]);

$a = $ffi->new("int32_t[4]");
for ($i = 0; $i < 4; $i++) {
    $a[$i] = $i + 1;
}
var_dump(sum_le($a, 3));
hit(function () use ($a) { sum_le($a, 4); });

$s = $ffi->new("S");
$s->head = 100;
$s->tail = 50;
for ($i = 0; $i < 4; $i++) {
    $s->a[$i] = $i + 1;
}
var_dump(sum_field($s, 4));
var_dump($s->head, $s->tail);
fill_field($s, 4);
var_dump(sum_field($s, 4));
var_dump($s->head, $s->a[0], $s->tail);
hit(function () use ($s) { fill_field($s, 5); });
var_dump($s->head, $s->a[3], $s->tail);

var_dump(sum_call($a, 4));
hit(function () use ($a) { sum_call($a, 5); });
?>
--EXPECT--
int(33)
C array index out of bounds
int(1)
int(2)
int(40)
int(10)
C array index out of bounds
int(10)
int(100)
int(50)
int(30)
int(100)
int(3)
int(50)
C array index out of bounds
int(100)
int(12)
int(50)
int(10)
C array index out of bounds
