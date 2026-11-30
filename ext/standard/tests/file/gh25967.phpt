--TEST--
GH-25967 (umask() accepts out-of-range values)
--SKIPIF--
<?php
if (substr(PHP_OS, 0, 3) == 'WIN') {
    die('skip.. only for Linux');
}
?>
--FILE--
<?php

umask(077);

$largeMask = PHP_INT_SIZE >= 8 ? 4294967296 : PHP_INT_MAX;
foreach ([$largeMask, -1] as $mask) {
    try {
        umask($mask);
        echo "No exception thrown\n";
    } catch (ValueError $e) {
        echo $e->getMessage(), "\n";
    }
    var_dump(umask());
}

var_dump(umask(022));
var_dump(umask());

?>
--EXPECT--
umask(): Argument #1 ($mask) must be between 0 and 0777
int(63)
umask(): Argument #1 ($mask) must be between 0 and 0777
int(63)
int(63)
int(18)
