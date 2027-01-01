--TEST--
mb_ereg_replace_callback(): callback that compiles the same pattern with other options
--EXTENSIONS--
mbstring
--SKIPIF--
<?php
if (!function_exists("mb_ereg")) print "skip mb_ereg() not available";
?>
--FILE--
<?php
error_reporting(E_ALL & ~E_DEPRECATED);

var_dump(mb_ereg_replace_callback("a", function ($m) {
    mb_ereg_match("a", "a", "i");
    return "x";
}, "aAaa"));

// Nested calls share the regex, which has to survive the inner call
var_dump(mb_ereg_replace_callback("(?<c>a)", function ($m) {
    return mb_ereg_replace_callback("(?<c>a)", function ($m) {
        mb_ereg_match("(?<c>a)", "a", "i");
        mb_ereg_match("(?<c>a)", "a");
        return "<" . $m["c"] . ">";
    }, "aa");
}, "a-A-a"));
?>
--EXPECT--
string(4) "xAxx"
string(15) "<a><a>-A-<a><a>"
