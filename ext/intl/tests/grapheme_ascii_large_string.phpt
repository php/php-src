--TEST--
grapheme functions on an ASCII string longer than 4 GiB
--EXTENSIONS--
intl
--SKIPIF--
<?php
if (!getenv('RUN_RESOURCE_HEAVY_TESTS')) die('skip resource-heavy test');
if (PHP_INT_SIZE != 8) die('skip 64-bit only');
if (getenv('SKIP_SLOW_TESTS')) die('skip slow tests excluded by request');
if (PHP_OS === 'FreeBSD') die('skip Worker does not handle OOM gracefully');
if (getenv('SKIP_MSAN')) die('skip Crashes CI with MSAN');
// grapheme_stripos() copies the haystack, so the peak memory usage exceeds 8 GiB.
$memInfo = @file_get_contents('/proc/meminfo');
if ($memInfo && preg_match('/MemAvailable:\s+(\d+) kB/', $memInfo, $m) && $m[1] < 9 * 1024 * 1024) {
    die('skip Insufficient available memory (less than 9 GiB)');
}
?>
--CONFLICTS--
all
--INI--
memory_limit=-1
--FILE--
<?php
$s = str_repeat('a', 2**32);
$s .= 'xyz';
$s[0] = 'X';

var_dump(grapheme_strlen($s));
var_dump(grapheme_strpos($s, 'xyz', 1));
var_dump(grapheme_stripos($s, 'X', -3));
var_dump(grapheme_strrpos($s, 'a', 1));
var_dump(grapheme_strripos($s, 'A', -10));
var_dump(grapheme_strstr($s, 'xyz'));
?>
--EXPECT--
int(4294967299)
int(4294967296)
int(4294967296)
int(4294967295)
int(4294967289)
string(3) "xyz"
