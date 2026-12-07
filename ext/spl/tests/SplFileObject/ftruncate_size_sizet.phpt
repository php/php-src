--TEST--
SplFileObject::ftruncate() $size overflow on narrow size_t
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
?>
--FILE--
<?php
/* The size was passed on to php_stream_truncate_set_size() as size_t without
 * an upper bound, so anything beyond SIZE_MAX was silently truncated and cut
 * the file down instead of failing: SIZE_MAX + 2 truncated it to 1 byte.
 * ftruncate() already rejects these sizes. */
$path = __DIR__ . '/ftruncate_size_sizet.tmp';
file_put_contents($path, str_repeat('A', 100));
$file = new SplFileObject($path, 'r+');
$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;

$sizes = [
    'SIZE_MAX+1' => $sizeMax + 1,
    'SIZE_MAX+2' => $sizeMax + 2,
    'INT_MAX'    => PHP_INT_MAX,
];

foreach ($sizes as $label => $size) {
    try {
        var_dump($file->ftruncate($size));
        echo "$label: unexpected success\n";
    } catch (ValueError $e) {
        echo "$label: {$e->getMessage()}\n";
    }
}

$file = null;
clearstatcache();
var_dump(filesize($path));
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/ftruncate_size_sizet.tmp');
?>
--EXPECTF--
SIZE_MAX+1: SplFileObject::ftruncate(): Argument #1 ($size) must be less than or equal to %d
SIZE_MAX+2: SplFileObject::ftruncate(): Argument #1 ($size) must be less than or equal to %d
INT_MAX: SplFileObject::ftruncate(): Argument #1 ($size) must be less than or equal to %d
int(100)
