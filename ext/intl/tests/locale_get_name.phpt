--TEST--
Locale::getName() retains locale keywords and Locale::getBaseName() omits them
--EXTENSIONS--
intl
--INI--
intl.default_locale=en_US
intl.use_exceptions=0
--FILE--
<?php
$locale = 'DE-de@calendar=gregorian';
var_dump(Locale::getName($locale), Locale::getBaseName($locale));
var_dump(locale_get_name('zh-hant-tw'), locale_get_base_name('zh-hant-tw'));
var_dump(Locale::getName('en_US.UTF-8'));
var_dump(Locale::getName(''), Locale::getBaseName(''));
var_dump(locale_get_name('en_US@calendar='));
var_dump(intl_get_error_code() === U_INVALID_FORMAT_ERROR);
var_dump(locale_get_base_name('fr_CA@currency=CAD'));
var_dump(intl_get_error_code() === U_ZERO_ERROR);

foreach ([Locale::getName(...), locale_get_base_name(...)] as $get) {
    try {
        $get("en_US\0fr_CA");
    } catch (ValueError $e) {
        echo $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
string(24) "de_DE@calendar=gregorian"
string(5) "de_DE"
string(10) "zh_Hant_TW"
string(10) "zh_Hant_TW"
string(11) "en_US.UTF-8"
string(0) ""
string(0) ""
bool(false)
bool(true)
string(5) "fr_CA"
bool(true)
Locale::getName(): Argument #1 ($locale) must not contain any null bytes
locale_get_base_name(): Argument #1 ($locale) must not contain any null bytes
