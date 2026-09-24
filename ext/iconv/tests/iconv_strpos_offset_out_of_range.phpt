--TEST--
iconv_strpos(): offsets far outside the haystack throw a ValueError
--EXTENSIONS--
iconv
--SKIPIF--
<?php if (PHP_INT_SIZE < 8) die("skip 64-bit integers only"); ?>
--FILE--
<?php
/* With a 64-bit zend_long and a 32-bit size_t, offsets beyond size_t must not
 * be truncated, which turned 2**32 into 0 and 2**32 + 1 into 1. */
$offsets = [
    '2**32 - 1' => 2**32 - 1,
    '2**32' => 2**32,
    '2**32 + 1' => 2**32 + 1,
    '-(2**32) + 1' => -(2**32) + 1,
    '-(2**32)' => -(2**32),
    'PHP_INT_MAX' => PHP_INT_MAX,
    'PHP_INT_MIN' => PHP_INT_MIN,
];

foreach ($offsets as $label => $offset) {
    echo "$label: ";
    try {
        var_dump(iconv_strpos("äbc", "ä", $offset, "UTF-8"));
    } catch (ValueError $e) {
        echo $e::class, ": ", $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
2**32 - 1: ValueError: iconv_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
2**32: ValueError: iconv_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
2**32 + 1: ValueError: iconv_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
-(2**32) + 1: ValueError: iconv_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
-(2**32): ValueError: iconv_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
PHP_INT_MAX: ValueError: iconv_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
PHP_INT_MIN: ValueError: iconv_strpos(): Argument #3 ($offset) must be contained in argument #1 ($haystack)
