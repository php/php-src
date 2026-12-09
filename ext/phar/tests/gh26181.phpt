--TEST--
GH-26181 (PharFileInfo::__construct() frees an interned string for paths without a directory component)
--EXTENSIONS--
phar
--FILE--
<?php
$fname = __DIR__ . '/gh26181-fixture.php';
file_put_contents($fname, 'not a phar');

try {
    new PharFileInfo('phar://' . $fname);
} catch (RuntimeException $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh26181-fixture.php');
?>
--EXPECTF--
RuntimeException: Cannot open phar file 'phar://%sgh26181-fixture.php': internal corruption of phar "%sgh26181-fixture.php" (truncated entry)
