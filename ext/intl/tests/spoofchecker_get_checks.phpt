--TEST--
Spoofchecker::getChecks() reflects changes to the checker
--EXTENSIONS--
intl
--FILE--
<?php
$checker = new Spoofchecker();
$checker->setChecks(Spoofchecker::INVISIBLE);
var_dump($checker->getChecks() === Spoofchecker::INVISIBLE);

$checker->setAllowedLocales('en');
var_dump($checker->getChecks() === (Spoofchecker::INVISIBLE | Spoofchecker::CHAR_LIMIT));
$checker->setAllowedLocales('');
var_dump($checker->getChecks() === Spoofchecker::INVISIBLE);

$checker->setChecks(0);
var_dump($checker->getChecks());
$checker->setAllowedChars('[a-z]');
var_dump($checker->getChecks() === Spoofchecker::CHAR_LIMIT);
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
int(0)
bool(true)
