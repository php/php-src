--TEST--
mb_str_pad(): $length beyond the maximum string length on narrow size_t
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
/* The length was truncated to size_t, so 2**32 + 5 padded to 5 characters
 * and 2**32 didn't pad at all. Like str_pad(), lengths beyond the maximum
 * string length are rejected, as each character takes at least one byte. */
$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;

$lengths = [
    'PHP_STRING_MAX_LENGTH + 1' => PHP_STRING_MAX_LENGTH + 1,
    '$sizeMax' => $sizeMax,
    '$sizeMax + 1' => $sizeMax + 1,
    '$sizeMax + 6' => $sizeMax + 6,
    'PHP_INT_MAX' => PHP_INT_MAX,
];

foreach (['mb_str_pad', 'str_pad'] as $function) {
    foreach ($lengths as $label => $length) {
        echo "$function(..., $label): ";
        try {
            var_dump($function("äbc", $length, "-"));
        } catch (Error $e) {
            echo $e::class, ": ", $e->getMessage(), "\n";
        }
    }
}
?>
--EXPECTF--
mb_str_pad(..., PHP_STRING_MAX_LENGTH + 1): ValueError: mb_str_pad(): Argument #2 ($length) must be less than or equal to %d
mb_str_pad(..., $sizeMax): ValueError: mb_str_pad(): Argument #2 ($length) must be less than or equal to %d
mb_str_pad(..., $sizeMax + 1): ValueError: mb_str_pad(): Argument #2 ($length) must be less than or equal to %d
mb_str_pad(..., $sizeMax + 6): ValueError: mb_str_pad(): Argument #2 ($length) must be less than or equal to %d
mb_str_pad(..., PHP_INT_MAX): ValueError: mb_str_pad(): Argument #2 ($length) must be less than or equal to %d
str_pad(..., PHP_STRING_MAX_LENGTH + 1): ValueError: str_pad(): Argument #2 ($length) must be less than or equal to %d
str_pad(..., $sizeMax): ValueError: str_pad(): Argument #2 ($length) must be less than or equal to %d
str_pad(..., $sizeMax + 1): ValueError: str_pad(): Argument #2 ($length) must be less than or equal to %d
str_pad(..., $sizeMax + 6): ValueError: str_pad(): Argument #2 ($length) must be less than or equal to %d
str_pad(..., PHP_INT_MAX): ValueError: str_pad(): Argument #2 ($length) must be less than or equal to %d
