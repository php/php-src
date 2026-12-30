--TEST--
JIT: "Class not found" error is not truncated at a NUL byte in the class name
--EXTENSIONS--
opcache
--INI--
opcache.enable_cli=1
opcache.jit=1205
--FILE--
<?php
function test_new($class) {
    new $class;
}

function test_static_call() {
    ("foo\0bar")::method();
}

foreach ([fn() => test_new("foo\0bar"), test_static_call(...)] as $fn) {
    try {
        $fn();
    } catch (Error $e) {
        echo $e::class, ': ', addcslashes($e->getMessage(), "\0"), "\n";
    }
}
?>
--EXPECT--
Error: Class "foo\000bar" not found
Error: Class "foo\000bar" not found
