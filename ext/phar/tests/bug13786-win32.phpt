--TEST--
Phar: bug #13786: "PHP crashes on phar recreate after unlink" (Windows)
--EXTENSIONS--
phar
--SKIPIF--
<?php
if (PHP_OS_FAMILY !== 'Windows') die('skip Windows only');
?>
--INI--
phar.require_hash=0
phar.readonly=0
--FILE--
<?php

try {
for ($i = 0; $i < 2; $i++) {
    $fname = "DataArchive.phar";
    $path = __DIR__ . DIRECTORY_SEPARATOR . $fname;
    $phar = new Phar($path);
    $phar->addFromString($i, "file $i in $fname");
    var_dump(file_get_contents($phar[$i]));
    unset($phar);
    unlink($path);
}

echo("\nWritten files: $i\n");
} catch (Exception $e) {
echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECTF--
string(26) "file 0 in DataArchive.phar"
PharException: unable to seek to start of file "0" while creating new phar "%sDataArchive.phar"
