--TEST--
preg_match() and preg_match_all(): offsets far outside the subject
--SKIPIF--
<?php if (PHP_INT_SIZE < 8) die("skip 64-bit integers only"); ?>
--FILE--
<?php
/* With a 64-bit zend_long and a 32-bit size_t, offsets beyond size_t must not
 * be truncated, which turned 2**32 into 0, 2**32 + 1 into 1 and made -(2**32)
 * start at the end of the subject instead of its beginning. */
$offsets = [
    '2**32 - 1' => 2**32 - 1,
    '2**32' => 2**32,
    '2**32 + 1' => 2**32 + 1,
    'PHP_INT_MAX' => PHP_INT_MAX,
    '-(2**32) + 1' => -(2**32) + 1,
    '-(2**32)' => -(2**32),
    '-(2**32) - 1' => -(2**32) - 1,
    '-PHP_INT_MAX' => -PHP_INT_MAX,
    'PHP_INT_MIN' => PHP_INT_MIN,
];

foreach (['preg_match', 'preg_match_all'] as $function) {
    foreach ($offsets as $label => $offset) {
        $result = $function('/./', 'abc', $matches, PREG_OFFSET_CAPTURE, $offset);
        echo "$function(..., $label): ", var_export($result, true), ", ", preg_last_error_msg(), "\n";
    }
}
?>
--EXPECT--
preg_match(..., 2**32 - 1): false, Internal error
preg_match(..., 2**32): false, Internal error
preg_match(..., 2**32 + 1): false, Internal error
preg_match(..., PHP_INT_MAX): false, Internal error
preg_match(..., -(2**32) + 1): 1, No error
preg_match(..., -(2**32)): 1, No error
preg_match(..., -(2**32) - 1): 1, No error
preg_match(..., -PHP_INT_MAX): 1, No error
preg_match(..., PHP_INT_MIN): 1, No error
preg_match_all(..., 2**32 - 1): false, Internal error
preg_match_all(..., 2**32): false, Internal error
preg_match_all(..., 2**32 + 1): false, Internal error
preg_match_all(..., PHP_INT_MAX): false, Internal error
preg_match_all(..., -(2**32) + 1): 3, No error
preg_match_all(..., -(2**32)): 3, No error
preg_match_all(..., -(2**32) - 1): 3, No error
preg_match_all(..., -PHP_INT_MAX): 3, No error
preg_match_all(..., PHP_INT_MIN): 3, No error
