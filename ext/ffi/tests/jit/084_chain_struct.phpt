--TEST--
FFI/JIT 084: Nested struct fields are read without keeping the intermediate CData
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
function sum_one($s) {
    $x = 0;
    for ($i = 0; $i < 4; $i++) {
        $x += $s->mid->inner->v;
    }
    return $x;
}
function sum_both($s) {
    $x = 0;
    for ($i = 0; $i < 4; $i++) {
        $x += $s->mid->inner->v + $s->mid->pad;
    }
    return $x;
}
function sum_row($a) {
    $x = 0;
    for ($i = 0; $i < 3; $i++) {
        $x += $a[$i]->mid->inner->v;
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

$ffi = FFI::cdef("
    typedef struct { int32_t pad; int32_t v; } Inner;
    typedef struct { int32_t pad; Inner inner; } Mid;
    typedef struct { int32_t pad; Mid mid; } Outer;
");
$s = $ffi->new("Outer");
$s->pad = 100;
$s->mid->pad = 200;
$s->mid->inner->pad = 300;
$s->mid->inner->v = 3;
var_dump(sum_one($s));
var_dump(sum_both($s));
var_dump($s->pad, $s->mid->pad, $s->mid->inner->pad, $s->mid->inner->v);

$a = $ffi->new("Outer[3]");
for ($i = 0; $i < 3; $i++) {
    $a[$i]->pad = 100;
    $a[$i]->mid->pad = 200;
    $a[$i]->mid->inner->pad = 300;
    $a[$i]->mid->inner->v = ($i + 1) * 3;
}
var_dump(sum_row($a));
hit(function () use ($a) { $a[3]->mid->inner->v; });
$kept = $a[1]->mid;
var_dump($kept->inner->v, $kept->pad);
?>
--EXPECT--
int(12)
int(812)
int(100)
int(200)
int(300)
int(3)
int(18)
C array index out of bounds
int(6)
int(200)
