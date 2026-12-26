--TEST--
Zend MM guards both ends of huge mappings across realloc and releases the guards
--SKIPIF--
<?php
if (PHP_OS_FAMILY !== 'Linux' || PHP_INT_SIZE !== 8) die('skip 64-bit Linux only');
if (getenv('USE_ZEND_ALLOC') === '0') die('skip Zend MM disabled');
if (!@file_get_contents('/proc/self/maps')) die('skip /proc/self/maps not available');
?>
--FILE--
<?php
function guards(): array {
    $ranges = [];
    foreach (file('/proc/self/maps') as $line) {
        if (preg_match('/^([0-9a-f]+)-([0-9a-f]+) ---p /', $line, $m)) {
            $ranges[hexdec($m[1])] = hexdec($m[2]);
        }
    }
    return $ranges;
}

function isGuarded(int $size): bool {
    $ranges = guards();
    foreach ($ranges as $start) {
        if ($start % (2 * 1024 * 1024) === 0 && isset($ranges[$start + $size])) {
            return true;
        }
    }
    return false;
}

gc_mem_caches();
$initial = guards();
$before = memory_get_usage(true);
$s = str_repeat('a', 3 * 1024 * 1024);
var_dump(isGuarded(memory_get_usage(true) - $before));
$s .= str_repeat('b', 256 * 1024);
var_dump(isGuarded(memory_get_usage(true) - $before));
var_dump($s[3 * 1024 * 1024]);
unset($s);
var_dump(memory_get_usage(true) === $before);
// Leave room for the string header and debug metadata inside the last page.
foreach ([2, 2, 4, 4] as $mib) {
    $size = $mib * 1024 * 1024;
    $s = str_repeat('c', $size - 256);
    var_dump(memory_get_usage(true) - $before === $size && isGuarded($size));
    unset($s);
}
gc_mem_caches();
var_dump(memory_get_usage(true) === $before);
var_dump(guards() === $initial);
?>
--EXPECT--
bool(true)
bool(true)
string(1) "b"
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
