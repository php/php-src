--TEST--
SplFileObject::fread() $length overflow on narrow size_t
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
?>
--FILE--
<?php
/* SplFileObject::fread() reaches zend_string_alloc($length) via
 * php_stream_read_to_str(). Above PHP_STRING_MAX_LENGTH the allocation size
 * wraps around, so the buffer gets far too small and is then overrun by the
 * read. Beyond SIZE_MAX the length was silently truncated, so for example
 * SIZE_MAX + 6 read only 5 bytes. */
$file = new SplFileObject(__FILE__);
$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;

$lengths = [
    'STR_MAX+1'  => PHP_STRING_MAX_LENGTH + 1,
    'SIZE_MAX'   => $sizeMax,
    'SIZE_MAX+1' => $sizeMax + 1,
    'SIZE_MAX+6' => $sizeMax + 6,
    'INT_MAX'    => PHP_INT_MAX,
];

foreach ($lengths as $label => $length) {
    try {
        $data = $file->fread($length);
        echo "$label: unexpected success, got ", strlen($data), " bytes\n";
    } catch (ValueError $e) {
        echo "$label: {$e->getMessage()}\n";
    }
}
?>
--EXPECTF--
STR_MAX+1: SplFileObject::fread(): Argument #1 ($length) must be less than or equal to %d
SIZE_MAX: SplFileObject::fread(): Argument #1 ($length) must be less than or equal to %d
SIZE_MAX+1: SplFileObject::fread(): Argument #1 ($length) must be less than or equal to %d
SIZE_MAX+6: SplFileObject::fread(): Argument #1 ($length) must be less than or equal to %d
INT_MAX: SplFileObject::fread(): Argument #1 ($length) must be less than or equal to %d
