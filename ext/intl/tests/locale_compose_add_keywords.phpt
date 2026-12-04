--TEST--
Locale::composeLocale() with Locale::COMPOSE_ADD_KEYWORDS adds keywords (GH-20393)
--EXTENSIONS--
intl
--FILE--
<?php

function show(string|false $result): void
{
    var_dump($result);
    if ($result === false) {
        echo intl_get_error_message(), PHP_EOL;
    }
}

echo "-- GH-20393: change language and region, keep the keywords\n";
$first = 'en_US@timezone=Europe/Amsterdam';
$merged = [
    ...Locale::parseLocale($first),
    ...Locale::getKeywords($first) ?? [],
    ...Locale::parseLocale('nl_NL'),
];
show(Locale::composeLocale($merged));
show(Locale::composeLocale($merged, Locale::COMPOSE_ADD_KEYWORDS));

echo "-- BCP 47 keys and types become the legacy ones\n";
show(Locale::composeLocale(['language' => 'en', 'region' => 'US', 'tz' => 'nlams'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'de', 'ca' => 'gregory', 'cu' => 'eur'], Locale::COMPOSE_ADD_KEYWORDS));

echo "-- Legacy values keep their case, as in getKeywords() and canonicalize()\n";
show(Locale::composeLocale(['language' => 'en', 'calendar' => 'Buddhist', 'currency' => 'EUR'], Locale::COMPOSE_ADD_KEYWORDS));

echo "-- Several keywords are sorted, with script and variants\n";
show(Locale::composeLocale([
    'language' => 'sr',
    'script' => 'Latn',
    'region' => 'RS',
    'variant0' => 'POSIX',
    'numbers' => 'latn',
    'currency' => 'RSD',
    'calendar' => 'gregorian',
], Locale::COMPOSE_ADD_KEYWORDS));

echo "-- Round trip of parseLocale() + getKeywords()\n";
foreach ([
    'en_US@timezone=Europe/Amsterdam',
    'de_DE@collation=phonebook;currency=EUR',
    'ja_JP@calendar=japanese',
    'zh_Hant_TW@collation=stroke',
    'fr',
] as $locale) {
    $parts = [...Locale::parseLocale($locale), ...Locale::getKeywords($locale) ?? []];
    $composed = Locale::composeLocale($parts, Locale::COMPOSE_ADD_KEYWORDS);
    echo $locale, ' => ', $composed, ' ', $composed === $locale ? 'same' : 'DIFFERENT', PHP_EOL;
}

echo "-- BCP 47 input: getKeywords() reads the extensions, the private use part is not repeated\n";
foreach ([
    'en-US-u-tz-nlams',
    'de-DE-1996-u-co-phonebk',
    'sr-Latn-RS-u-nu-latn',
    'ja-JP-u-ca-japanese-x-foo',
    'en-US-x-private',
] as $locale) {
    $parts = [...Locale::parseLocale($locale), ...Locale::getKeywords($locale) ?? []];
    echo $locale, ' => ', Locale::composeLocale($parts, Locale::COMPOSE_ADD_KEYWORDS), PHP_EOL;
}

echo "-- The x keyword alone is the private use part\n";
show(Locale::composeLocale(['language' => 'en', 'x' => 'abc-def', 'calendar' => 'buddhist'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', 'x' => 'a--b'], Locale::COMPOSE_ADD_KEYWORDS));

echo "-- Without the flag nothing changes\n";
show(Locale::composeLocale(['language' => 'en', 'region' => 'US', 'calendar' => 'buddhist']));
show(Locale::composeLocale(['language' => 'en', 'calendar' => []]));

echo "-- Integer keys are ignored, as without the flag\n";
show(Locale::composeLocale(['language' => 'en', 0 => 'ignored', 'currency' => 'USD'], Locale::COMPOSE_ADD_KEYWORDS));

echo "-- Errors\n";
show(Locale::composeLocale(['language' => 'en', 'cal endar' => 'buddhist'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', 'calendar' => 'bud;dhist'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', 'calendar' => "bud\0dhist"], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', 'calendar' => []], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', 'calendar' => ''], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', '' => 'buddhist'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', "cal\0endar" => 'buddhist'], Locale::COMPOSE_ADD_KEYWORDS));
// uloc_setKeywordValue() fails for a value this long before ICU 75, and accepts it since
$long = str_repeat('a', 100);
$result = Locale::composeLocale(['language' => 'en', 'calendar' => $long], Locale::COMPOSE_ADD_KEYWORDS);
var_dump(version_compare(INTL_ICU_VERSION, '75', '<')
    ? $result === false && intl_get_error_code() === U_ILLEGAL_ARGUMENT_ERROR
    : $result === "en@calendar=$long");
foreach ([2, -1] as $flags) {
    try {
        Locale::composeLocale(['language' => 'en'], $flags);
    } catch (ValueError $e) {
        echo $e->getMessage(), PHP_EOL;
    }
}
var_dump(Locale::composeLocale(['language' => 'en', 'currency' => 'EUR'], Locale::COMPOSE_ADD_KEYWORDS), intl_get_error_code());

echo "-- A key that differs from a subtag key only in case is rejected\n";
show(Locale::composeLocale(['language' => 'en', 'LANGUAGE' => 'de'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', 'Region' => 'US'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', 'Variant0' => 'POSIX'], Locale::COMPOSE_ADD_KEYWORDS));

echo "-- Two keys for the same keyword are rejected\n";
show(Locale::composeLocale(['language' => 'en', 'tz' => 'nlams', 'timezone' => 'Europe/Paris'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', 'calendar' => 'buddhist', 'Calendar' => 'japanese'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['language' => 'en', 'x' => 'abc', 'X' => 'def'], Locale::COMPOSE_ADD_KEYWORDS));

echo "-- A grandfathered tag takes no keywords\n";
show(Locale::composeLocale(['grandfathered' => 'i-klingon', 'calendar' => 'buddhist'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['grandfathered' => 'i-klingon'], Locale::COMPOSE_ADD_KEYWORDS));
show(Locale::composeLocale(['grandfathered' => 'i-klingon', 'calendar' => 'buddhist']));

echo "-- Values by reference\n";
$calendar = 'buddhist';
show(Locale::composeLocale(['language' => 'en', 'calendar' => &$calendar], Locale::COMPOSE_ADD_KEYWORDS));

echo "-- Procedural\n";
show(locale_compose(['language' => 'pt', 'region' => 'BR', 'currency' => 'BRL'], Locale::COMPOSE_ADD_KEYWORDS));

?>
--EXPECT--
-- GH-20393: change language and region, keep the keywords
string(5) "nl_NL"
string(31) "nl_NL@timezone=Europe/Amsterdam"
-- BCP 47 keys and types become the legacy ones
string(31) "en_US@timezone=Europe/Amsterdam"
string(34) "de@calendar=gregorian;currency=eur"
-- Legacy values keep their case, as in getKeywords() and canonicalize()
string(33) "en@calendar=Buddhist;currency=EUR"
-- Several keywords are sorted, with script and variants
string(61) "sr_Latn_RS_POSIX@calendar=gregorian;currency=RSD;numbers=latn"
-- Round trip of parseLocale() + getKeywords()
en_US@timezone=Europe/Amsterdam => en_US@timezone=Europe/Amsterdam same
de_DE@collation=phonebook;currency=EUR => de_DE@collation=phonebook;currency=EUR same
ja_JP@calendar=japanese => ja_JP@calendar=japanese same
zh_Hant_TW@collation=stroke => zh_Hant_TW@collation=stroke same
fr => fr same
-- BCP 47 input: getKeywords() reads the extensions, the private use part is not repeated
en-US-u-tz-nlams => en_US@timezone=Europe/Amsterdam
de-DE-1996-u-co-phonebk => de_DE_1996@collation=phonebook
sr-Latn-RS-u-nu-latn => sr_Latn_RS@numbers=latn
ja-JP-u-ca-japanese-x-foo => ja_JP_x_foo@calendar=japanese
en-US-x-private => en_US_x_private
-- The x keyword alone is the private use part
string(30) "en_x_abc_def@calendar=buddhist"
bool(false)
Locale::composeLocale(): parameter array contains an invalid keyword or keyword value: U_ILLEGAL_ARGUMENT_ERROR
-- Without the flag nothing changes
string(5) "en_US"
string(2) "en"
-- Integer keys are ignored, as without the flag
string(15) "en@currency=USD"
-- Errors
bool(false)
Locale::composeLocale(): parameter array contains an invalid keyword or keyword value: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array contains an invalid keyword or keyword value: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array contains an invalid keyword or keyword value: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array element is not a string: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array contains an invalid keyword or keyword value: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array contains an invalid keyword or keyword value: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array contains an invalid keyword or keyword value: U_ILLEGAL_ARGUMENT_ERROR
bool(true)
Locale::composeLocale(): Argument #2 ($flags) must be 0 or Locale::COMPOSE_ADD_KEYWORDS
Locale::composeLocale(): Argument #2 ($flags) must be 0 or Locale::COMPOSE_ADD_KEYWORDS
string(15) "en@currency=EUR"
int(0)
-- A key that differs from a subtag key only in case is rejected
bool(false)
Locale::composeLocale(): parameter array contains a key that differs from a subtag key only in case: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array contains a key that differs from a subtag key only in case: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array contains a key that differs from a subtag key only in case: U_ILLEGAL_ARGUMENT_ERROR
-- Two keys for the same keyword are rejected
bool(false)
Locale::composeLocale(): parameter array contains two keys for the same keyword: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array contains two keys for the same keyword: U_ILLEGAL_ARGUMENT_ERROR
bool(false)
Locale::composeLocale(): parameter array contains two keys for the same keyword: U_ILLEGAL_ARGUMENT_ERROR
-- A grandfathered tag takes no keywords
bool(false)
Locale::composeLocale(): parameter array contains keywords for a grandfathered tag: U_ILLEGAL_ARGUMENT_ERROR
string(9) "i-klingon"
string(9) "i-klingon"
-- Values by reference
string(20) "en@calendar=buddhist"
-- Procedural
string(18) "pt_BR@currency=BRL"
