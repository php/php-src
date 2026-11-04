--TEST--
parse_ini_string() with values longer than 2 GiB
--SKIPIF--
<?php
if (!getenv('RUN_RESOURCE_HEAVY_TESTS')) die('skip resource-heavy test');
if (PHP_INT_SIZE != 8) die('skip this test is for 64bit platforms only');
if (getenv('SKIP_SLOW_TESTS')) die('skip slow tests excluded by request');
if (getenv('SKIP_MSAN')) die('skip Crashes CI with MSAN');
$memInfo = @file_get_contents('/proc/meminfo');
if ($memInfo && preg_match('/MemAvailable:\s+(\d+) kB/', $memInfo, $m) && $m[1] < 10 * 1024 * 1024) {
    die('skip Insufficient available memory (less than 10 GiB)');
}
?>
--CONFLICTS--
all
--INI--
memory_limit=-1
--FILE--
<?php
define('BIG', str_repeat('x', 2**30));
$r = parse_ini_string('a = BIG BIG');
var_dump(strlen($r['a']));
unset($r);

$x = BIG . BIG;
$s = "a = \"$x\"";
unset($x);
$r = parse_ini_string($s);
unset($s);
var_dump(strlen($r['a']));
unset($r);

$s = 'a = ' . BIG . BIG;
$r = parse_ini_string($s, false, INI_SCANNER_TYPED);
unset($s);
var_dump(strlen($r['a']));
?>
--EXPECT--
int(2147483649)
int(2147483648)
int(2147483648)
