--TEST--
bzread() $length overflow on narrow size_t
--EXTENSIONS--
bz2
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
?>
--FILE--
<?php
/* bzread() reaches zend_string_alloc($length) via php_stream_read_to_str().
 * Above PHP_STRING_MAX_LENGTH the allocation size wraps around, so the buffer
 * gets far too small and is then overrun by the read. Beyond SIZE_MAX the
 * length was silently truncated, so for example $sizeMax + 6 read only 5 bytes. */
$fd = bzopen(__DIR__ . '/004_1.txt.bz2', 'r');
$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;

$lengths = [
    'PHP_STRING_MAX_LENGTH + 1' => PHP_STRING_MAX_LENGTH + 1,
    '$sizeMax' => $sizeMax,
    '$sizeMax + 1' => $sizeMax + 1,
    '$sizeMax + 6' => $sizeMax + 6,
    'PHP_INT_MAX' => PHP_INT_MAX,
];

foreach ($lengths as $label => $length) {
    echo "bzread(..., $label): ";
    try {
        $data = bzread($fd, $length);
        echo "unexpected success, got ", strlen($data), " bytes\n";
    } catch (ValueError $e) {
        echo $e::class, ": ", $e->getMessage(), "\n";
    }
}

bzclose($fd);
?>
--EXPECTF--
bzread(..., PHP_STRING_MAX_LENGTH + 1): ValueError: bzread(): Argument #2 ($length) must be less than or equal to %d
bzread(..., $sizeMax): ValueError: bzread(): Argument #2 ($length) must be less than or equal to %d
bzread(..., $sizeMax + 1): ValueError: bzread(): Argument #2 ($length) must be less than or equal to %d
bzread(..., $sizeMax + 6): ValueError: bzread(): Argument #2 ($length) must be less than or equal to %d
bzread(..., PHP_INT_MAX): ValueError: bzread(): Argument #2 ($length) must be less than or equal to %d
