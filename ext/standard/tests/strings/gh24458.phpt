--TEST--
GH-24458 (quoted_printable_encode() does not encode trailing space)
--FILE--
<?php
var_dump(quoted_printable_encode("hello "));
var_dump(quoted_printable_encode("hello  "));
var_dump(quoted_printable_encode("hello\t"));
var_dump(bin2hex(quoted_printable_encode("hello \r\nworld")));
var_dump(quoted_printable_encode("hello \nworld"));
var_dump(quoted_printable_encode("hello world"));
echo "Done\n";
?>
--EXPECT--
string(9) "hello=20"
string(10) "hello =20"
string(9) "hello=09"
string(30) "68656c6c6f3d32300d0a776f726c64"
string(16) "hello=20=0Aworld"
string(11) "hello world"
Done
