--TEST--
FFI/JIT 086: Small constant FFI::memcpy and FFI::memset become direct loads and stores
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
function hex_bytes($a, $n) {
    $s = '';
    for ($i = 0; $i < $n; $i++) {
        $s .= sprintf('%02x', $a[$i]);
    }
    return $s;
}
function set4($p) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memset($p, 0x1AB, 4);
    }
}
function set8($p) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memset($p, 0x2C, 8);
    }
}
function set16($p) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memset($p, 0x3D, 16);
    }
}
function set0($p) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memset($p, 0xFF, 0);
    }
}
function copy4($d, $s) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memcpy($d, $s, 4);
    }
}
function copy8($d, $s) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memcpy($d, $s, 8);
    }
}
function copy12($d, $s) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memcpy($d, $s, 12);
    }
}
function copy16($d, $s) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memcpy($d, $s, 16);
    }
}
function copy_str($d, $s) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memcpy($d, $s, 4);
    }
}
function copy_n($d, $s, $n) {
    for ($i = 0; $i < 4; $i++) {
        FFI::memcpy($d, $s, $n);
    }
}
function hit($fn) {
    try {
        $fn();
        echo "no throw\n";
    } catch (Throwable $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }
}
function fill($a, $n, $v) {
    for ($i = 0; $i < $n; $i++) {
        $a[$i] = $v;
    }
}

$ffi = FFI::cdef();
$p = $ffi->new('uint8_t[20]');
for ($i = 0; $i < 20; $i++) {
    $p[$i] = $i + 1;
}
set4($p);
echo hex_bytes($p, 8), "\n";
for ($i = 0; $i < 20; $i++) {
    $p[$i] = $i + 1;
}
set8($p);
echo hex_bytes($p, 10), "\n";
fill($p, 20, 0x5A);
set16($p);
echo hex_bytes($p, 18), "\n";
fill($p, 8, 0x11);
set0($p);
echo hex_bytes($p, 4), "\n";

$s = $ffi->new('uint8_t[16]');
$d = $ffi->new('uint8_t[20]');
for ($i = 0; $i < 16; $i++) {
    $s[$i] = 0xA0 + $i;
}
fill($d, 20, 0xFF);
copy4($d, $s);
echo hex_bytes($d, 6), "\n";
fill($d, 20, 0xFF);
copy8($d, $s);
echo hex_bytes($d, 10), "\n";
fill($d, 20, 0xFF);
copy12($d, $s);
echo hex_bytes($d, 14), "\n";
fill($d, 20, 0xFF);
copy16($d, $s);
echo hex_bytes($d, 18), "\n";
fill($d, 20, 0xFF);
copy_str($d, 'wxyz!');
echo hex_bytes($d, 6), "\n";

$mid = FFI::cdef('typedef struct { uint8_t pad; uint8_t b[6]; } Mid;');
$sd = $mid->new('Mid');
$ss = $mid->new('Mid');
$sd->pad = 0x10;
$ss->pad = 0x80;
for ($i = 0; $i < 6; $i++) {
    $sd->b[$i] = 0x11 + $i;
    $ss->b[$i] = 0x81 + $i;
}
copy4($sd->b, $ss->b);
echo sprintf('%02x', $sd->pad), hex_bytes($sd->b, 6), "\n";

fill($d, 20, 0xFF);
copy_n($d, $s, 4);
echo hex_bytes($d, 6), "\n";
hit(function () use ($d, $s) { copy_n($d, $s, 100); });
hit(function () use ($d) { copy_str($d, 'ab'); });
hit(function () use ($p) { FFI::memset($p, 1, -1); });
$tiny = $ffi->new('uint8_t[4]');
hit(function () use ($tiny) { FFI::memcpy($tiny, '12345678', 8); });
hit(function () use ($tiny) { FFI::memset($tiny, 1, 8); });
echo hex_bytes($tiny, 4), "\n";
?>
--EXPECT--
abababab05060708
2c2c2c2c2c2c2c2c090a
3d3d3d3d3d3d3d3d3d3d3d3d3d3d3d3d5a5a
11111111
a0a1a2a3ffff
a0a1a2a3a4a5a6a7ffff
a0a1a2a3a4a5a6a7a8a9aaabffff
a0a1a2a3a4a5a6a7a8a9aaabacadaeafffff
7778797affff
10818283841516
a0a1a2a3ffff
FFI\Exception: Attempt to write over data boundary
FFI\Exception: Attempt to read over string boundary
ValueError: FFI::memset(): Argument #3 ($size) must be greater than or equal to 0
FFI\Exception: Attempt to write over data boundary
FFI\Exception: attempt to write over data boundary
00000000
