--TEST--
Undefined function error prints a name containing a NUL byte in full
--FILE--
<?php
try {
    "foo\0bar"();
} catch (Error $e) {
    echo $e::class, ': ', addcslashes($e->getMessage(), "\0"), "\n";
}
?>
--EXPECT--
Error: Call to undefined function foo\000bar()
