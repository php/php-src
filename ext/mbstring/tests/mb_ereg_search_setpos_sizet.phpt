--TEST--
mb_ereg_search_setpos(): positions beyond size_t on narrow size_t
--EXTENSIONS--
mbstring
--SKIPIF--
<?php
if (!function_exists('mb_ereg')) die('skip mbregex support not available');
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
?>
--INI--
error_reporting=E_ALL & ~E_DEPRECATED
--FILE--
<?php
/* The position was truncated to size_t, so 2**32 was accepted as 0 and
 * 2**32 + 1 as 1. A position beyond size_t is out of range of any string. */
$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;

$positions = [
    '$sizeMax + 1' => $sizeMax + 1,
    '$sizeMax + 2' => $sizeMax + 2,
    'PHP_INT_MAX' => PHP_INT_MAX,
];

foreach (['without search string' => false, 'with search string' => true] as $case => $init) {
    foreach ($positions as $label => $position) {
        if ($init) {
            mb_ereg_search_init("abc", "a");
        }
        echo "mb_ereg_search_setpos($label) $case: ";
        try {
            var_dump(mb_ereg_search_setpos($position));
        } catch (ValueError $e) {
            echo $e::class, ": ", $e->getMessage(), "\n";
        }
    }
}
?>
--EXPECT--
mb_ereg_search_setpos($sizeMax + 1) without search string: ValueError: mb_ereg_search_setpos(): Argument #1 ($offset) is out of range
mb_ereg_search_setpos($sizeMax + 2) without search string: ValueError: mb_ereg_search_setpos(): Argument #1 ($offset) is out of range
mb_ereg_search_setpos(PHP_INT_MAX) without search string: ValueError: mb_ereg_search_setpos(): Argument #1 ($offset) is out of range
mb_ereg_search_setpos($sizeMax + 1) with search string: ValueError: mb_ereg_search_setpos(): Argument #1 ($offset) is out of range
mb_ereg_search_setpos($sizeMax + 2) with search string: ValueError: mb_ereg_search_setpos(): Argument #1 ($offset) is out of range
mb_ereg_search_setpos(PHP_INT_MAX) with search string: ValueError: mb_ereg_search_setpos(): Argument #1 ($offset) is out of range
