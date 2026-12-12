--TEST--
Locale lists ISO language and country codes
--EXTENSIONS--
intl
--FILE--
<?php
$languages = Locale::getISOLanguages();
var_dump(array_is_list($languages));
var_dump(in_array('en', $languages, true), in_array('fil', $languages, true));
var_dump($languages === locale_get_iso_languages());

$countries = Locale::getISOCountries();
var_dump(array_is_list($countries));
var_dump(in_array('TW', $countries, true), in_array('TWN', $countries, true));
var_dump($countries === locale_get_iso_countries());
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(false)
bool(true)
