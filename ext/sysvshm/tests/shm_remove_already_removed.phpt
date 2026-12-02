--TEST--
shm_remove() warning prints shared memory id instead of object pointer address
--EXTENSIONS--
sysvshm
--SKIPIF--
<?php
if (!function_exists('ftok')) die('skip needs ftok');
if (PHP_OS_FAMILY === 'Linux' || PHP_OS_FAMILY === 'Windows' || PHP_OS === 'FreeBSD') {
    die('skip platform allows repeated IPC_RMID while attached');
}
?>
--FILE--
<?php

$key = ftok(__FILE__, 'r');
$s = shm_attach($key, 1024);

var_dump(shm_remove($s));

$warning = null;
set_error_handler(function (int $errno, string $errstr) use (&$warning): bool {
    $warning = $errstr;
    return true;
});
var_dump(shm_remove($s));
restore_error_handler();

var_dump(preg_match('/^shm_remove\(\): Failed for key 0x[0-9a-f]+, id (\d+): /', (string) $warning, $m) === 1);
$id = (int) $m[1];
var_dump($id >= 0 && $id <= 0x7fffffff);

shm_detach($s);
echo "Done\n";
?>
--EXPECT--
bool(true)
bool(false)
bool(true)
bool(true)
Done
