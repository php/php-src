--TEST--
Locale ISO3 getters return the three-letter codes for the requested locale components
--EXTENSIONS--
intl
--INI--
intl.default_locale=en_US
--FILE--
<?php
var_dump(Locale::getISO3Language('zh-Hant-TW'), Locale::getISO3Country('zh-Hant-TW'));
var_dump(locale_get_iso3_language('fr_CA'), locale_get_iso3_country('fr_CA'));
var_dump(Locale::getISO3Country('en'), Locale::getISO3Language('_GB'));
var_dump(locale_get_iso3_language('zz_ZZ'), locale_get_iso3_country('zz_ZZ'));
var_dump(Locale::getISO3Language(''), Locale::getISO3Country(''));
foreach ([Locale::getISO3Language(...), locale_get_iso3_country(...)] as $get) {
    try {
        $get("en_US\0fr_CA");
    } catch (ValueError $e) {
        echo $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
string(3) "zho"
string(3) "TWN"
string(3) "fra"
string(3) "CAN"
string(0) ""
string(0) ""
string(0) ""
string(0) ""
string(0) ""
string(0) ""
Locale::getISO3Language(): Argument #1 ($locale) must not contain any null bytes
locale_get_iso3_country(): Argument #1 ($locale) must not contain any null bytes
