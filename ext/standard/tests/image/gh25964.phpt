--TEST--
GH-25964 (getimagesize(): WebP VP8/VP8L dimensions are accepted with an invalid signature)
--CREDITS--
kid-lxy
--FILE--
<?php
$webp = 'RIFF' . pack('V', 22) . 'WEBP'
      . 'VP8 ' . pack('V', 10)
      . "\x00\x00\x00"
      . "\x9d\x01\x2b"
      . "\xff\x3f\xff\x3f";
var_dump(getimagesizefromstring($webp));

$webp = 'RIFF' . pack('V', 22) . 'WEBP'
      . 'VP8L' . pack('V', 10)
      . "\x00"
      . "\xff\xff\xff\xff"
      . "\x00\x00\x00\x00\x00";
var_dump(getimagesizefromstring($webp));
?>
--EXPECT--
bool(false)
bool(false)
