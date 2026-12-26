--TEST--
GH-26217 (Assertion failure in UTF7-IMAP decoder when input ends in Base64 mode with a full buffer)
--EXTENSIONS--
mbstring
--FILE--
<?php
/* With 112 leading bytes, the decoder fills all of its output buffer except the slot it
 * reserves for the error marker of an unterminated Base64 section */
$s = str_repeat('a', 112) . '&diZWW1Aq6I7I,evrcAURx9hlzXAZl9h,DUZ239Dh';
var_dump(mb_strlen($s, 'UTF7-IMAP'));
var_dump(bin2hex(substr(mb_convert_encoding($s, 'UTF-32BE', 'UTF7-IMAP'), -8)));
var_dump(mb_check_encoding($s, 'UTF7-IMAP'));
?>
--EXPECT--
int(128)
string(16) "0000d0e10000003f"
bool(false)
