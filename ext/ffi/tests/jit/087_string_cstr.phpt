--TEST--
FFI/JIT 087: FFI::string() without a size uses strlen and zend_string_init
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
function read_cstr($p) {
    $last = null;
    for ($i = 0; $i < 5; $i++) {
        $last = FFI::string($p);
    }
    return $last;
}

function read_null_size($p) {
    $last = null;
    $size = null;
    for ($i = 0; $i < 5; $i++) {
        $last = FFI::string($p, $size);
    }
    return $last;
}

$ffi = FFI::cdef();

$buf = $ffi->new("char[16]");
FFI::memcpy($buf, "abcd", 4);
var_dump(read_cstr($buf));

$one = $ffi->new("char[2]");
FFI::memcpy($one, "Q", 1);
var_dump(read_cstr($one));

$empty = $ffi->new("char[4]");
var_dump(read_cstr($empty));

$long = $ffi->new("char[32]");
FFI::memcpy($long, "hello world!!", 13);
var_dump(read_cstr($long));

$ptr = $ffi->cast("char*", $buf);
var_dump(read_cstr($ptr));
var_dump(read_null_size($buf));

$ints = $ffi->new("int");
try {
    var_dump(read_cstr($ints));
    echo "no throw\n";
} catch (FFI\Exception $e) {
    echo $e->getMessage(), "\n";
}

$mid = $ffi->new("struct { uint8_t pad; char s[8]; }");
$mid->pad = 1;
FFI::memcpy($mid->s, "xyz", 3);
var_dump(read_cstr($mid->s));
?>
--EXPECT--
string(4) "abcd"
string(1) "Q"
string(0) ""
string(13) "hello world!!"
string(4) "abcd"
string(4) "abcd"
FFI\Cdata is not a C string
string(3) "xyz"
