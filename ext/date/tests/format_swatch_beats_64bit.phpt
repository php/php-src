--TEST--
Swatch Internet Time formatting with timestamps outside the signed 32-bit range
--SKIPIF--
<?php
if (PHP_INT_SIZE !== 8) die('skip 64-bit only');
?>
--INI--
date.timezone=UTC
--FILE--
<?php
foreach ([
    2147483647,
    2147483648,
    4294967301,
    -2147483648,
    -2147483649,
    -4294967301,
    -3601,
    -3600,
    0,
    82799,
    82800,
] as $timestamp) {
    $date = new DateTimeImmutable('@' . $timestamp);
    printf("%d: %s %s %03d %s\n", $timestamp,
        date('B', $timestamp), gmdate('B', $timestamp),
        idate('B', $timestamp), $date->format('B'));
}
?>
--EXPECT--
2147483647: 176 176 176 176
2147483648: 176 176 176 176
4294967301: 311 311 311 311
-2147483648: 906 906 906 906
-2147483649: 906 906 906 906
-4294967301: 771 771 771 771
-3601: 999 999 999 999
-3600: 000 000 000 000
0: 041 041 041 041
82799: 999 999 999 999
82800: 000 000 000 000
