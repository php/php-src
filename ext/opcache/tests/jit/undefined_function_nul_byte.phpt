--TEST--
JIT: undefined function error prints a name containing a NUL byte in full
--EXTENSIONS--
opcache
--INI--
opcache.enable_cli=1
opcache.jit=1205
--FILE--
<?php
function test() {
    try {
        "foo\0bar"();
    } catch (Error $e) {
        echo $e::class, ': ', addcslashes($e->getMessage(), "\0"), "\n";
    }
}

test();
?>
--EXPECT--
Error: Call to undefined function foo\000bar()
