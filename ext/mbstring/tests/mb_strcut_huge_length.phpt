--TEST--
mb_strcut() with a length close to PHP_INT_MAX
--EXTENSIONS--
mbstring
--FILE--
<?php
foreach (['UTF-8', 'GB18030'] as $encoding) {
    $str = mb_convert_encoding("abc\u{1F600}def", $encoding, 'UTF-8');
    $cut = mb_strcut($str, 1, PHP_INT_MAX, $encoding);
    var_dump(mb_convert_encoding($cut, 'UTF-8', $encoding));
    $cut = mb_strcut($str, 0, PHP_INT_MAX - 1, $encoding);
    var_dump(mb_convert_encoding($cut, 'UTF-8', $encoding));
}
?>
--EXPECT--
string(9) "bc😀def"
string(10) "abc😀def"
string(9) "bc😀def"
string(10) "abc😀def"
