--TEST--
GH-25948 (BMP height INT32_MIN invokes undefined behavior in abs())
--CREDITS--
kid-lxy
--FILE--
<?php
$bmp = 'BM' . pack('VVV', 54, 0, 54)
     . pack('VVV', 40, 1, 0x80000000)
     . pack('vv', 1, 24)
     . str_repeat("\0", 24);
var_dump(getimagesizefromstring($bmp));

$bmp = 'BM' . pack('VVV', 54, 0, 54)
     . pack('VVV', 40, 1, -2)
     . pack('vv', 1, 24)
     . str_repeat("\0", 24);
var_dump(getimagesizefromstring($bmp)[1]);
?>
--EXPECT--
bool(false)
int(2)
