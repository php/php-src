--TEST--
GH-26129: Phar entries added from strings get 0666 minus the current umask
--EXTENSIONS--
phar
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip not for Windows');
?>
--INI--
phar.readonly=0
--FILE--
<?php
$fname = __DIR__ . '/gh26129.phar';

umask(027);
$phar = new Phar($fname);
$phar->addFromString('a.txt', 'a');
printf("%o\n", $phar['a.txt']->getPerms() & 0777);

umask(0);
$phar->addFromString('b.txt', 'b');
printf("%o\n", $phar['b.txt']->getPerms() & 0777);

umask(0277);
$phar->addFromString('c.txt', 'c');
printf("%o\n", $phar['c.txt']->getPerms() & 0777);
printf("%o\n", umask());
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh26129.phar');
?>
--EXPECT--
640
666
400
277
