--TEST--
GH-26226 (mb_strpos() with an offset counts characters differently from mb_substr() on invalid UTF-8)
--EXTENSIONS--
mbstring
--FILE--
<?php
/* Invalid lead byte followed by ASCII: one invalid character, then '<' */
$t = "\xE3<b><img src=x onerror=alert(1)>";
var_dump(mb_strpos($t, '<', 1));
var_dump(mb_strpos($t, '<', 4));
var_dump(bin2hex(mb_substr($t, 4, 1)));
var_dump(mb_strrpos($t, '<', 2));

/* Stray continuation bytes count as one character each */
$u = "\x80\x80<b>";
var_dump(mb_strpos($u, '<'));
var_dump(mb_strrpos($u, '<'));
var_dump(mb_stripos($u, '<'));
var_dump(mb_strlen($u));
var_dump(mb_strpos($u, 'b', -2));
var_dump(mb_strstr($u, '<', true) === mb_substr($u, 0, 2));

/* Truncated sequence in the middle of the string */
$v = "\xE3\x81a\u{3042}<";
var_dump(mb_strlen($v));
var_dump(mb_strpos($v, '<'));
var_dump(mb_strpos($v, "\u{3042}", 2));
?>
--EXPECT--
int(1)
int(4)
string(2) "3c"
int(4)
int(2)
int(2)
int(2)
int(5)
int(3)
bool(true)
int(4)
int(3)
int(2)
