--TEST--
grapheme_trim(), grapheme_ltrim(), grapheme_rtrim() CRLF composability and embedded NUL handling
--EXTENSIONS--
intl
--FILE--
<?php

// CRLF behavior (UAX #29 GB3: CR x LF is a single grapheme cluster)
var_dump(bin2hex(grapheme_trim("abc\r\n")));
var_dump(bin2hex(grapheme_rtrim("abc\r\n", ["\n"])));
var_dump(bin2hex(grapheme_rtrim("abc\r\n", ["\r"])));
var_dump(bin2hex(grapheme_rtrim("abc\r\n", ["\r\n"])));
var_dump(bin2hex(grapheme_rtrim("abc\n", ["\r\n"])));
var_dump(bin2hex(grapheme_rtrim("abc\r", ["\r\n"])));

// Safely composable trim sets via array_merge()
$cr = ["\r"];
$lf = ["\n"];
$crlf = ["\r\n"];
$crOrLf = array_merge($cr, $lf);
$allNewlines = array_merge($cr, $lf, $crlf);

var_dump(bin2hex(grapheme_rtrim("abc\n", $crOrLf)));
var_dump(bin2hex(grapheme_rtrim("abc\r", $crOrLf)));
var_dump(bin2hex(grapheme_rtrim("abc\r\n", $crOrLf)));
var_dump(bin2hex(grapheme_rtrim("abc\r\n", $allNewlines)));
var_dump(bin2hex(grapheme_rtrim("abc\n", $allNewlines)));
var_dump(bin2hex(grapheme_rtrim("abc\r", $allNewlines)));

var_dump(bin2hex(grapheme_ltrim("\r\nabc", ["\r"])));
var_dump(bin2hex(grapheme_ltrim("\r\nabc", ["\r\n"])));
var_dump(bin2hex(grapheme_trim("\r\nabc\r\n", ["\r\n"])));
var_dump(bin2hex(grapheme_trim("\r\nabc\r\n")));

// Embedded NUL bytes (binary-safe)
var_dump(grapheme_trim("\0abc\0"));
var_dump(bin2hex(grapheme_trim("a\0b")));
var_dump(bin2hex(grapheme_trim("\0a\0b\0", ["\0"])));
var_dump(grapheme_ltrim("a\0b", ["a", "\0"]));
var_dump(grapheme_rtrim("b\0a", ["a", "\0"]));

?>
--EXPECT--
string(6) "616263"
string(10) "6162630d0a"
string(10) "6162630d0a"
string(6) "616263"
string(8) "6162630a"
string(8) "6162630d"
string(6) "616263"
string(6) "616263"
string(10) "6162630d0a"
string(6) "616263"
string(6) "616263"
string(6) "616263"
string(10) "0d0a616263"
string(6) "616263"
string(6) "616263"
string(6) "616263"
string(3) "abc"
string(6) "610062"
string(6) "610062"
string(1) "b"
string(1) "b"
