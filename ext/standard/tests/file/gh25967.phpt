--TEST--
GH-25967 (umask() accepts out-of-range values)
--SKIPIF--
<?php
if (substr(PHP_OS, 0, 3) == 'WIN') {
    die('skip.. only for Linux');
}
if (PHP_INT_SIZE < 8) {
    die('skip.. requires 64-bit integers');
}
?>
--FILE--
<?php

umask(077);

foreach ([4294967296, -2147483649] as $mask) {
    try {
        umask($mask);
        echo "No exception thrown\n";
    } catch (ValueError $e) {
        echo $e->getMessage(), "\n";
    }
    var_dump(umask());
}

var_dump(umask(01022));
umask(077);
var_dump(umask(022));
var_dump(umask());

?>
--EXPECT--
umask(): Argument #1 ($mask) must be between -2147483648 and 2147483647
int(63)
umask(): Argument #1 ($mask) must be between -2147483648 and 2147483647
int(63)
int(63)
int(63)
int(18)
