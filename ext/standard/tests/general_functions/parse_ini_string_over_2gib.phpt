--TEST--
parse_ini_string() with values of 2 GiB or more
--SKIPIF--
<?php
if (!getenv('RUN_RESOURCE_HEAVY_TESTS')) die('skip resource-heavy test');
if (PHP_INT_SIZE != 8) die('skip this test is for 64bit platforms only');
if (getenv('SKIP_SLOW_TESTS')) die('skip slow tests excluded by request');
if (PHP_OS === 'FreeBSD') die('skip FreeBSD CI kills this resource-heavy test');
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
$s = 'a = "' . str_repeat('x', 2**31) . '"';
$r = parse_ini_string($s);
unset($s);
echo 'quoted: ';
var_dump(strlen($r['a']));
unset($r);

$s = 'a = ' . str_repeat('x', 2**31);
$r = parse_ini_string($s, false, INI_SCANNER_TYPED);
unset($s);
echo 'typed: ';
var_dump(strlen($r['a']));
unset($r);

function parseRuntimeIni(string $ini): array {
    return parse_ini_string($ini);
}

define('BIG', str_repeat('x', 2**30));
$r = parseRuntimeIni('a = BIG BIG');
echo 'expanded: ';
var_dump(strlen($r['a']));
?>
--EXPECT--
quoted: int(2147483648)
typed: int(2147483648)
expanded: int(2147483649)
