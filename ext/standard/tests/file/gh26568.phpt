--TEST--
GH-26568 (rename() across filesystems does not invalidate the realpath cache)
--SKIPIF--
<?php
if (!is_dir('/dev/shm') || !is_writable('/dev/shm')) die('skip /dev/shm is not available');
if (stat(__DIR__)['dev'] === stat('/dev/shm')['dev']) die('skip needs two filesystems');
?>
--FILE--
<?php
$source = __DIR__ . '/gh26568_source.txt';
$target = '/dev/shm/gh26568_target_' . getmypid() . '.txt';

file_put_contents($source, 'test');
var_dump(realpath($source) !== false);
var_dump(rename($source, $target));
var_dump(realpath($source));
var_dump(file_get_contents($target));
unlink($target);
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh26568_source.txt');
array_map('unlink', glob('/dev/shm/gh26568_target_*.txt'));
?>
--EXPECT--
bool(true)
bool(true)
bool(false)
string(4) "test"
