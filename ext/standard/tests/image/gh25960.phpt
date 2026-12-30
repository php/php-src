--TEST--
GH-25960 (getimagesize(): JPEG 2000 Csiz is accepted without component descriptors)
--CREDITS--
kid-lxy
--FILE--
<?php
$jpc = "\xFF\x4F\xFF\x51"
     . pack('nn', 47, 0)
     . pack('NN', 1, 1)
     . str_repeat("\0", 24)
     . pack('n', 3);
var_dump(getimagesizefromstring($jpc));
var_dump(getimagesizefromstring($jpc . "\x07\x01\x01\x07\x01"));
$info = getimagesizefromstring($jpc . "\x07\x01\x01\x0B\x01\x01\x07\x01\x01");
var_dump($info['bits'], $info['channels']);
?>
--EXPECT--
bool(false)
bool(false)
int(12)
int(3)
