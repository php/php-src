--TEST--
mb_ereg_replace_callback(): recursive callback
--EXTENSIONS--
mbstring
--SKIPIF--
<?php
if (!function_exists("mb_ereg")) print "skip mb_ereg() not available";
?>
--FILE--
<?php
error_reporting(E_ALL & ~E_DEPRECATED);

foreach (["z", "j", "d"] as $syntax) {
    $callback = function ($m) use (&$callback, $syntax) {
        return "[" . mb_ereg_replace_callback("a(b*)", $callback, $m[1], $syntax) . "]";
    };
    var_dump(mb_ereg_replace_callback("a(b*)", $callback, "ababab", $syntax));
}
?>
--EXPECT--
string(9) "[b][b][b]"
string(9) "[b][b][b]"
string(9) "[b][b][b]"
