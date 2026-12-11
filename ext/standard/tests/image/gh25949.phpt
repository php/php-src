--TEST--
GH-25949 (BMP width above INT_MAX is published as a negative HTML attribute)
--CREDITS--
kid-lxy
--FILE--
<?php
$bmp = 'BM' . pack('VVV', 54, 0, 54)
     . pack('VVV', 40, 0x80000001, 1)
     . pack('vv', 1, 24)
     . str_repeat("\0", 24);
var_dump(getimagesizefromstring($bmp));
?>
--EXPECT--
bool(false)
