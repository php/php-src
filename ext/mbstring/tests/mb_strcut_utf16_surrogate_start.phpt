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

    $last = mb_convert_encoding("\u{1F600}", $encoding, 'UTF-8');
    foreach ([2, 3] as $offset) {
        echo 'Final pair at offset ', $offset, ': ', bin2hex(mb_strcut($last, $offset, 4, $encoding)), "\n";
    }

    $tail = mb_convert_encoding("\u{1F600}x", $encoding, 'UTF-8');
    echo 'To end: ', bin2hex(mb_strcut($tail, 2, null, $encoding)), "\n";
}
?>
--EXPECT--
UTF-16BE: d83dde00 true
OK
Final pair at offset 2: d83dde00
Final pair at offset 3: d83dde00
To end: d83dde000078
UTF-16LE: 3dd800de true
OK
Final pair at offset 2: 3dd800de
Final pair at offset 3: 3dd800de
To end: 3dd800de7800
UTF-16: d83dde00 true
OK
Final pair at offset 2: d83dde00
Final pair at offset 3: d83dde00
To end: d83dde000078
