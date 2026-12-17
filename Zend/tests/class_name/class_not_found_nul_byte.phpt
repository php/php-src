--TEST--
"Class not found" error is not truncated at a NUL byte in the class name
--FILE--
<?php

$class = "foo\0bar";
$anon = "class@anonymous\0/in/file.php:3\$0";

foreach ([
    fn() => new $class,
    fn() => new $anon,
    fn() => new ("foo\0bar"),
    fn() => $class::method(),
    fn() => ("foo\0bar")::method(),
    fn() => $class::$prop,
    fn() => $class::CONSTANT,
    fn() => "foo\0bar::method"(),
    fn() => ["foo\0bar", "method"](),
    fn() => constant("foo\0bar::CONSTANT"),
] as $fn) {
    try {
        $fn();
    } catch (Error $e) {
        echo $e::class, ': ', addcslashes($e->getMessage(), "\0"), "\n";
    }
}

?>
--EXPECT--
Error: Class "foo\000bar" not found
Error: Class "class@anonymous\000/in/file.php:3$0" not found
Error: Class "foo\000bar" not found
Error: Class "foo\000bar" not found
Error: Class "foo\000bar" not found
Error: Class "foo\000bar" not found
Error: Class "foo\000bar" not found
Error: Class "foo\000bar" not found
Error: Class "foo\000bar" not found
Error: Class "foo\000bar" not found
