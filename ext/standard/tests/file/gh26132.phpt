--TEST--
GH-26132: umask() without an argument returns the current mask and keeps it
--SKIPIF--
<?php
if (substr(PHP_OS, 0, 3) == 'WIN') die('skip not for Windows');
?>
--FILE--
<?php
printf("%o\n", umask(027));
printf("%o\n", umask());
printf("%o\n", umask());
printf("%o\n", umask(0277));
printf("%o\n", umask());
$f = __DIR__ . '/gh26132.tmp';
touch($f);
clearstatcache();
printf("%o\n", fileperms($f) & 0777);
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh26132.tmp');
?>
--EXPECTF--
%d
27
27
27
277
400
