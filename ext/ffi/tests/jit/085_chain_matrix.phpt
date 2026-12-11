--TEST--
FFI/JIT 085: Matrix indexes pass the row address without an intermediate CData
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
function sum2($m) {
    $x = 0;
    for ($i = 0; $i < 2; $i++) {
        for ($j = 0; $j < 3; $j++) {
            $x += $m[$i][$j];
        }
    }
    return $x;
}
function sum_var($m, int $n, int $k) {
    $x = 0;
    for ($i = 0; $i < $n; $i++) {
        for ($j = 0; $j < $k; $j++) {
            $x += $m[$i][$j];
        }
    }
    return $x;
}
function sum_saved($m) {
    $x = 0;
    for ($i = 0; $i < 4; $i++) {
        $row = $m[0];
        $x += $row[0] + $row[2];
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
$m = $ffi->new("int32_t[2][3]");
$n = 1;
for ($i = 0; $i < 2; $i++) {
    for ($j = 0; $j < 3; $j++) {
        $m[$i][$j] = $n;
        $n++;
    }
}
var_dump(sum2($m));
var_dump(sum_var($m, 2, 3));
var_dump(sum_var($m, 1, 2));
hit(function () use ($m) { $m[0][3]; });
hit(function () use ($m) { $m[2][0]; });
$row = $m[1];
var_dump($row[0] + $row[2]);
var_dump(sum_saved($m));
var_dump($m[0][0], $m[1][2]);
?>
--EXPECT--
int(21)
int(21)
int(3)
C array index out of bounds
C array index out of bounds
int(10)
int(16)
int(1)
int(6)
