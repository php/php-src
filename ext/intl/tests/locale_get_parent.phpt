--TEST--
Locale::getParent() uses the last underscore in the locale ID
--EXTENSIONS--
intl
--INI--
intl.default_locale=en_US
--FILE--
<?php
var_dump(Locale::getParent('zh_Hant_TW'));
var_dump(locale_get_parent('zh_Hant'));
var_dump(Locale::getParent('de_DE@collation=phonebook;currency=EUR_X'));
var_dump(Locale::getParent('zh'));
var_dump(Locale::getParent('zh-Hant-TW'));
var_dump(locale_get_parent('_GB'));
var_dump(locale_get_parent(''));
var_dump(intl_get_error_code() === U_ZERO_ERROR);

try {
    Locale::getParent("en_US\0fr_CA");
} catch (ValueError $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
string(7) "zh_Hant"
string(2) "zh"
string(38) "de_DE@collation=phonebook;currency=EUR"
string(0) ""
string(0) ""
string(0) ""
string(0) ""
bool(true)
Locale::getParent(): Argument #1 ($locale) must not contain any null bytes
