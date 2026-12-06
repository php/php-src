--TEST--
grapheme_* functions reset the intl error on success
--EXTENSIONS--
intl
--FILE--
<?php
$df = new IntlDateFormatter('en_US', IntlDateFormatter::NONE, IntlDateFormatter::NONE, 'UTC', IntlDateFormatter::GREGORIAN, 'yyyy');

$calls = [
    'grapheme_strlen' => fn() => grapheme_strlen('héllo'),
    'grapheme_strpos' => fn() => grapheme_strpos('héllo', 'z'),
    'grapheme_stripos' => fn() => grapheme_stripos('héllo', 'L'),
    'grapheme_strrpos' => fn() => grapheme_strrpos('héllo', 'l'),
    'grapheme_strripos' => fn() => grapheme_strripos('héllo', 'L'),
    'grapheme_substr' => fn() => grapheme_substr('héllo', 1, 2),
    'grapheme_strstr' => fn() => grapheme_strstr('héllo', 'l'),
    'grapheme_stristr' => fn() => grapheme_stristr('héllo', 'L'),
    'grapheme_extract' => fn() => grapheme_extract('héllo', 2),
    'grapheme_str_split' => fn() => grapheme_str_split('hé'),
];

foreach ($calls as $name => $call) {
    $df->parse('x');
    echo $name, ': ', json_encode($call(), JSON_UNESCAPED_UNICODE), ' ', intl_error_name(intl_get_error_code()), ' ', intl_get_error_message(), "\n";
}

echo "\nA failed call reports its own error:\n";
$df->parse('x');
var_dump(grapheme_strpos("abc\xff", 'b'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());
var_dump(grapheme_strpos('abc', 'z'));
var_dump(intl_error_name(intl_get_error_code()));
var_dump(intl_get_error_message());
?>
--EXPECTF--
grapheme_strlen: 5 U_ZERO_ERROR U_ZERO_ERROR
grapheme_strpos: false U_ZERO_ERROR U_ZERO_ERROR
grapheme_stripos: 2 U_ZERO_ERROR U_ZERO_ERROR
grapheme_strrpos: 3 U_ZERO_ERROR U_ZERO_ERROR
grapheme_strripos: 3 U_ZERO_ERROR U_ZERO_ERROR
grapheme_substr: "él" U_ZERO_ERROR U_ZERO_ERROR
grapheme_strstr: "llo" U_ZERO_ERROR U_ZERO_ERROR
grapheme_stristr: "llo" U_ZERO_ERROR U_ZERO_ERROR
grapheme_extract: "hé" U_ZERO_ERROR U_ZERO_ERROR
grapheme_str_split: ["h","é"] U_ZERO_ERROR U_ZERO_ERROR

A failed call reports its own error:
bool(false)
string(20) "U_INVALID_CHAR_FOUND"
string(%d) "%SError converting input string to UTF-16: U_INVALID_CHAR_FOUND"
bool(false)
string(12) "U_ZERO_ERROR"
string(12) "U_ZERO_ERROR"
