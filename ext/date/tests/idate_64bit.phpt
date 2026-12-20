--TEST--
idate() does not truncate timestamps and years to 32 bits
--SKIPIF--
<?php
if (PHP_INT_SIZE !== 8) die('skip 64-bit only');
?>
--INI--
date.timezone=UTC
--FILE--
<?php
foreach ([2147483647, 2147483648, 4294967301, -2147483648, -2147483649, -4294967301] as $timestamp) {
    var_dump(idate('U', $timestamp));
}

foreach (['+2147483650-01-01', '-2147483650-12-31'] as $date) {
    $timestamp = (new DateTimeImmutable($date))->getTimestamp();
    var_dump(idate('Y', $timestamp), idate('o', $timestamp));
}
?>
--EXPECT--
int(2147483647)
int(2147483648)
int(4294967301)
int(-2147483648)
int(-2147483649)
int(-4294967301)
int(2147483650)
int(2147483649)
int(-2147483650)
int(-2147483650)
