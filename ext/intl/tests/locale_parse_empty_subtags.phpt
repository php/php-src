--TEST--
Locale::parseLocale() and Locale::getAllVariants() handle delimiter-only subtags without crashing
--EXTENSIONS--
intl
--FILE--
<?php

var_dump(Locale::parseLocale('en-x--'));
var_dump(Locale::parseLocale('x---'));
var_dump(Locale::parseLocale('en_US___'));
var_dump(Locale::getAllVariants('en_US___'));
?>
--EXPECT--
array(1) {
  ["language"]=>
  string(2) "en"
}
array(0) {
}
array(2) {
  ["language"]=>
  string(2) "en"
  ["region"]=>
  string(2) "US"
}
array(0) {
}
