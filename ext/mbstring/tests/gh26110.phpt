--TEST--
GH-26110 (mb_decode_mimeheader() with internal encoding UUENCODE returns a string with a wrong length)
--EXTENSIONS--
mbstring
--CREDITS--
joemax-o360
--FILE--
<?php
mb_internal_encoding("UUENCODE");
$s = "\x89\xa3\x97\x9e\x8d\x8c\x9a\x8b\xc2\x00\xff\xff\x00\nG\n\x00\x9f\nK\x00\n\x9fs/\x00\x00\x00\xff\xff\x00\x87G\x00\n\x9f\nK\x00\n\x9f";
var_dump(strlen(mb_decode_mimeheader($s)));
?>
--EXPECT--
int(82)
