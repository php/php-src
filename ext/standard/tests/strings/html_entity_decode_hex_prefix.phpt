--TEST--
Hexadecimal character references must not accept a "0x" prefix
--FILE--
<?php

$tests = [
    "&#x3C;",    // valid
    "&#x03C;",   // valid, leading zero
    "&#X3c;",    // valid, upper case X
    "&#x0x3C;",  // "0x" prefix is not part of a character reference
    "&#x0X3C;",
    "&#X0x3C;",
    "&#x0x26;",
    "&#x0x;",
];

foreach ($tests as $t) {
    echo $t, "\n";
    var_dump(html_entity_decode($t));
    var_dump(htmlspecialchars_decode($t));
    var_dump(htmlspecialchars($t, double_encode: false));
}

?>
--EXPECT--
&#x3C;
string(1) "<"
string(1) "<"
string(6) "&#x3C;"
&#x03C;
string(1) "<"
string(1) "<"
string(7) "&#x03C;"
&#X3c;
string(1) "<"
string(1) "<"
string(6) "&#X3c;"
&#x0x3C;
string(8) "&#x0x3C;"
string(8) "&#x0x3C;"
string(12) "&amp;#x0x3C;"
&#x0X3C;
string(8) "&#x0X3C;"
string(8) "&#x0X3C;"
string(12) "&amp;#x0X3C;"
&#X0x3C;
string(8) "&#X0x3C;"
string(8) "&#X0x3C;"
string(12) "&amp;#X0x3C;"
&#x0x26;
string(8) "&#x0x26;"
string(8) "&#x0x26;"
string(12) "&amp;#x0x26;"
&#x0x;
string(6) "&#x0x;"
string(6) "&#x0x;"
string(10) "&amp;#x0x;"
