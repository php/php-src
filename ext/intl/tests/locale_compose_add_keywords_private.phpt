--TEST--
Locale::composeLocale() with Locale::COMPOSE_ADD_KEYWORDS keeps the whole private use part and any keyword
--EXTENSIONS--
intl
--FILE--
<?php

foreach ([
    'ja-JP-u-ca-japanese-x-a-b',
    'en-US-x-a-b',
] as $locale) {
    $parts = [...Locale::parseLocale($locale), ...Locale::getKeywords($locale) ?? []];
    echo $locale, ' => ', Locale::composeLocale($parts, Locale::COMPOSE_ADD_KEYWORDS), PHP_EOL;
}

var_dump(Locale::composeLocale(['language' => 'en', 'private0' => 'a', 'x' => 'a-b'], Locale::COMPOSE_ADD_KEYWORDS));
var_dump(Locale::composeLocale(['language' => 'en', 'name' => 'English'], Locale::COMPOSE_ADD_KEYWORDS));

?>
--EXPECT--
ja-JP-u-ca-japanese-x-a-b => ja_JP_x_a_b@calendar=japanese
en-US-x-a-b => en_US_x_a_b
string(8) "en_x_a_b"
string(15) "en@name=English"
