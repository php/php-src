--TEST--
mb_strpos() and friends: offsets far outside the haystack throw a ValueError
--EXTENSIONS--
mbstring
--SKIPIF--
<?php if (PHP_INT_SIZE < 8) die("skip 64-bit integers only"); ?>
--FILE--
<?php
/* With a 64-bit zend_long and a 32-bit ssize_t, offsets beyond ssize_t must not
 * be truncated, which turned 2**32 into 0 and 2**32 - 1 into -1. */
$offsets = [
    '2**32 - 1' => 2**32 - 1,
    '2**32' => 2**32,
    '2**32 + 1' => 2**32 + 1,
    '-(2**32) + 1' => -(2**32) + 1,
    '-(2**32)' => -(2**32),
    'PHP_INT_MAX' => PHP_INT_MAX,
    'PHP_INT_MIN' => PHP_INT_MIN,
];

foreach (['mb_strpos', 'mb_strrpos', 'mb_stripos', 'mb_strripos'] as $function) {
    foreach ($offsets as $label => $offset) {
        echo "$function(..., $label): ";
        try {
            var_dump($function("äbc", "ä", $offset, "UTF-8"));
        } catch (ValueError $e) {
            echo $e::class, ": ", $e->getMessage(), "\n";
        }
    }
}
?>
--EXPECT--
mb_strpos(..., 2**32 - 1): ValueError: mb_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strpos(..., 2**32): ValueError: mb_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strpos(..., 2**32 + 1): ValueError: mb_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strpos(..., -(2**32) + 1): ValueError: mb_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strpos(..., -(2**32)): ValueError: mb_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strpos(..., PHP_INT_MAX): ValueError: mb_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strpos(..., PHP_INT_MIN): ValueError: mb_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strrpos(..., 2**32 - 1): ValueError: mb_strrpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strrpos(..., 2**32): ValueError: mb_strrpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strrpos(..., 2**32 + 1): ValueError: mb_strrpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strrpos(..., -(2**32) + 1): ValueError: mb_strrpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strrpos(..., -(2**32)): ValueError: mb_strrpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strrpos(..., PHP_INT_MAX): ValueError: mb_strrpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strrpos(..., PHP_INT_MIN): ValueError: mb_strrpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_stripos(..., 2**32 - 1): ValueError: mb_stripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_stripos(..., 2**32): ValueError: mb_stripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_stripos(..., 2**32 + 1): ValueError: mb_stripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_stripos(..., -(2**32) + 1): ValueError: mb_stripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_stripos(..., -(2**32)): ValueError: mb_stripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_stripos(..., PHP_INT_MAX): ValueError: mb_stripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_stripos(..., PHP_INT_MIN): ValueError: mb_stripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strripos(..., 2**32 - 1): ValueError: mb_strripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strripos(..., 2**32): ValueError: mb_strripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strripos(..., 2**32 + 1): ValueError: mb_strripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strripos(..., -(2**32) + 1): ValueError: mb_strripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strripos(..., -(2**32)): ValueError: mb_strripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strripos(..., PHP_INT_MAX): ValueError: mb_strripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
mb_strripos(..., PHP_INT_MIN): ValueError: mb_strripos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
