--TEST--
GH-25961: getimagesize() rejects a JPEG SOF with a missing component count
--FILE--
<?php
$jpeg = "\xFF\xD8\xFF\xC0" . pack('n', 8) . "\x08"
      . pack('nn', 1, 1);
var_dump(getimagesizefromstring($jpeg));
?>
--EXPECT--
bool(false)
