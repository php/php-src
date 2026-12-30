--TEST--
Spoofchecker::getAllowedLocales() reflects changes to the checker
--EXTENSIONS--
intl
--FILE--
<?php
$checker = new Spoofchecker();
var_dump($checker->getAllowedLocales());

$checker->setAllowedLocales('en');
$locales = $checker->getAllowedLocales();
$checker->setAllowedLocales('');
var_dump($checker->getAllowedLocales(), $locales);
?>
--EXPECT--
string(0) ""
string(0) ""
string(2) "en"
