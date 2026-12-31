--TEST--
GH-26485 (mb_ereg_search_getregs() after a search with an invalid pattern and a nested search in the error handler)
--EXTENSIONS--
mbstring
--SKIPIF--
<?php
if (!function_exists("mb_ereg")) print "skip mb_ereg() not available";
?>
--FILE--
<?php
error_reporting(E_ALL & ~E_DEPRECATED);

set_error_handler(function (int $errno, string $message) {
    echo $message, "\n";
    var_dump(mb_ereg_search());
    return true;
}, E_WARNING);

mb_ereg_search_init('abcb', 'b');
var_dump(mb_ereg_search('('));
var_dump(mb_ereg_search_getregs());

mb_ereg_search_init('abcb', 'b');
var_dump(mb_ereg_search_init('abcb', '('));
var_dump(mb_ereg_search_getregs());
?>
--EXPECT--
mb_ereg_search(): mbregex compile err: end pattern with unmatched parenthesis
bool(true)
bool(false)
bool(false)
mb_ereg_search_init(): mbregex compile err: end pattern with unmatched parenthesis
bool(true)
bool(false)
bool(false)
