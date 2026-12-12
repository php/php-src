--TEST--
mb_strcut() on UTF-16 includes the whole surrogate pair when cutting starts at its second half
--EXTENSIONS--
mbstring
--FILE--
<?php
foreach (['UTF-16BE', 'UTF-16LE', 'UTF-16'] as $encoding) {
    $str = mb_convert_encoding("abc\u{1F600}def", $encoding, 'UTF-8');
    // Byte 8 is the low surrogate of U+1F600
    $cut = mb_strcut($str, 8, 4, $encoding);
    echo $encoding, ': ', bin2hex($cut), ' ', var_export(mb_check_encoding($cut, $encoding), true), "\n";
    echo mb_convert_encoding($cut, 'UTF-8', $encoding) === "\u{1F600}" ? "OK\n" : "FAIL\n";
}
?>
--EXPECT--
UTF-16BE: d83dde00 true
OK
UTF-16LE: 3dd800de true
OK
UTF-16: d83dde00 true
OK
