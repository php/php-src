--TEST--
mb_parse_str() and parse_str() don't allocate per separator beyond max_input_vars
--CREDITS--
justlife4x4
lcfr-hax
--EXTENSIONS--
mbstring
--INI--
mbstring.encoding_translation=1
max_input_vars=3
memory_limit=8M
--FILE--
<?php
/* Empty variables don't count towards max_input_vars, so 1 MB of separators
 * is valid input. It used to cost 32 MB of name/value tables. */
$atLimit = 'a=1&b=2' . str_repeat('&', 1024 * 1024) . 'c=3';
$overLimit = 'a=1&b=2&c=3&d=4';

var_dump(mb_parse_str($atLimit, $result));
var_dump($result);

parse_str($atLimit, $result);
var_dump($result);

var_dump(mb_parse_str($overLimit, $result));
var_dump($result);

parse_str($overLimit, $result);
var_dump($result);
?>
--EXPECTF--
bool(true)
array(3) {
  ["a"]=>
  string(1) "1"
  ["b"]=>
  string(1) "2"
  ["c"]=>
  string(1) "3"
}
array(3) {
  ["a"]=>
  string(1) "1"
  ["b"]=>
  string(1) "2"
  ["c"]=>
  string(1) "3"
}

Warning: mb_parse_str(): Input variables exceeded 3. To increase the limit change max_input_vars in php.ini. in %s on line %d
bool(false)
array(0) {
}

Warning: parse_str(): Input variables exceeded 3. To increase the limit change max_input_vars in php.ini. in %s on line %d
array(0) {
}
