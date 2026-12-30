--TEST--
Locale preserves script subtags and complete display names on older ICU versions
--EXTENSIONS--
intl
--FILE--
<?php
var_dump(Locale::getScript('zh-Hant'));
var_dump(Locale::parseLocale('zh-Hant-TW')['script']);
var_dump(Locale::getDisplayScript('sr-Latn', 'en'));
var_dump(Locale::getDisplayName('de_DE', 'en'));

// Exercise display names of various lengths.
var_dump(Locale::getDisplayName('en_GQ', 'en'));
var_dump(Locale::getDisplayName('zh-Hant-TW', 'en'));

// ICU needs spare buffer space to replace parentheses inside a component.
var_dump(Locale::getDisplayName('my_MM', 'en'));
var_dump(str_contains(Locale::getDisplayName('fr_CD', 'ksh'), '[Kinschasa]'));

// Exercise a display name that exceeds the initial buffer.
$value = str_repeat('a', 140);
var_dump(Locale::getDisplayName("my_MM@alphabet=$value", 'en') === "Burmese (Myanmar [Burma], alphabet=$value)");

// Exercise locale IDs that fill or exceed the initial byte buffer.
$locale = str_pad('en_US_', INTL_MAX_LOCALE_LEN + 1, 'A');
var_dump(Locale::getName($locale) === $locale);
$locale .= 'B';
var_dump(Locale::getName($locale) === $locale);
?>
--EXPECT--
string(4) "Hant"
string(4) "Hant"
string(5) "Latin"
string(16) "German (Germany)"
string(27) "English (Equatorial Guinea)"
string(29) "Chinese (Traditional, Taiwan)"
string(25) "Burmese (Myanmar [Burma])"
bool(true)
bool(true)
bool(true)
bool(true)
