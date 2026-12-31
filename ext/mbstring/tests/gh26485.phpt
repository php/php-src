--TEST--
GH-26485 (mb_ereg_search_getregs() after mb_ereg_search_init() with an invalid pattern)
--EXTENSIONS--
mbstring
--SKIPIF--
<?php
if (!function_exists("mb_ereg")) print "skip mb_ereg() not available";
?>
--FILE--
<?php
error_reporting(E_ALL & ~E_DEPRECATED);

var_dump(mb_ereg_search_init('abc', 'b'));
var_dump(mb_ereg_search());
var_dump(mb_ereg_search_init('abc', '('));
var_dump(mb_ereg_search_getregs());
?>
--EXPECTF--
bool(true)
bool(true)

Warning: mb_ereg_search_init(): mbregex compile err: end pattern with unmatched parenthesis in %s on line %d
bool(false)
bool(false)
