--TEST--
FFI: CData function pointer calls reuse a trampoline template
--EXTENSIONS--
ffi
--SKIPIF--
<?php
try {
    FFI::cdef("size_t strlen(const char *s);", "libc.so.6");
} catch (Throwable $_) {
    die('skip libc.so.6 not available');
}
?>
--INI--
ffi.enable=1
--FILE--
<?php
$ffi = FFI::cdef("
    size_t strlen(const char *s);
    int abs(int j);
", "libc.so.6");

$strlen = $ffi->strlen;
$abs = $ffi->abs;

var_dump($strlen("abcd"));
var_dump($abs(-6));

try {
    $strlen();
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

class Nested {
    public function __call($name, $args) {
        global $strlen;
        return $strlen($args[0]);
    }
}

$nested = new Nested();
var_dump($nested->len("xy"));
var_dump($strlen("z"));
?>
--EXPECT--
int(4)
int(6)
FFI\Exception: Incorrect number of arguments for C function '__invoke', expecting exactly 1 parameter
int(2)
int(1)
