--TEST--
mb_strimwidth(): $width beyond size_t on narrow size_t
--EXTENSIONS--
mbstring
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
?>
--FILE--
<?php
/* The width was truncated to size_t, so 2**32 trimmed the string down to the
 * trim marker and 2**32 + 3 to a width of 3. A width beyond size_t is wider
 * than any string, so nothing is trimmed. */
$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;

$widths = [
    '$sizeMax' => $sizeMax,
    '$sizeMax + 1' => $sizeMax + 1,
    '$sizeMax + 4' => $sizeMax + 4,
    'PHP_INT_MAX' => PHP_INT_MAX,
];

foreach ([0, 1] as $start) {
    foreach ($widths as $label => $width) {
        echo "mb_strimwidth(..., $start, $label): ";
        var_dump(mb_strimwidth("äbcdefgh", $start, $width, "…", "UTF-8"));
    }
}
?>
--EXPECT--
mb_strimwidth(..., 0, $sizeMax): string(9) "äbcdefgh"
mb_strimwidth(..., 0, $sizeMax + 1): string(9) "äbcdefgh"
mb_strimwidth(..., 0, $sizeMax + 4): string(9) "äbcdefgh"
mb_strimwidth(..., 0, PHP_INT_MAX): string(9) "äbcdefgh"
mb_strimwidth(..., 1, $sizeMax): string(7) "bcdefgh"
mb_strimwidth(..., 1, $sizeMax + 1): string(7) "bcdefgh"
mb_strimwidth(..., 1, $sizeMax + 4): string(7) "bcdefgh"
mb_strimwidth(..., 1, PHP_INT_MAX): string(7) "bcdefgh"
