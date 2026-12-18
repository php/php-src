--TEST--
The default locale follows setlocale() when intl.default_locale isn't set
--EXTENSIONS--
intl
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip ICU uses the locale of the user on Windows');
foreach (['de_DE.UTF-8', 'fr_FR.UTF-8'] as $locale) {
    if (setlocale(LC_ALL, $locale) === false) die("skip locale $locale not available");
}
?>
--ENV--
LC_ALL=C
--FILE--
<?php
function show(string $title): void {
    printf("%s: %s, %s, %s, %s\n", $title, Locale::getDefault(),
        (new IntlDateFormatter(null, IntlDateFormatter::LONG, IntlDateFormatter::NONE, 'UTC'))->format(0),
        IntlGregorianCalendar::createFromDate(2026, 0, 1)->getLocale(Locale::VALID_LOCALE),
        IntlGregorianCalendar::createFromDateTime(2026, 0, 2, 3, 4, 5)->getLocale(Locale::VALID_LOCALE));
}

date_default_timezone_set('UTC');

show('initial');
setlocale(LC_ALL, 'de_DE.UTF-8');
show('de_DE');
setlocale(LC_ALL, 'fr_FR.UTF-8');
show('fr_FR');

Locale::setDefault('es_ES');
show('setDefault(es_ES)');
Locale::setDefault('');
show('setDefault("")');
ini_restore('intl.default_locale');

setlocale(LC_ALL, 'C');
show('C');

// The fields that aren't set are 0
var_dump(IntlGregorianCalendar::createFromDate(2026, 0, 2)->getTime());
var_dump(IntlGregorianCalendar::createFromDateTime(2026, 0, 2, 3, 4)->getTime());
var_dump(IntlGregorianCalendar::createFromDateTime(2026, 0, 2, 3, 4, 5)->getTime());
?>
--EXPECT--
initial: en_US_POSIX, January 1, 1970, en_US_POSIX, en_US_POSIX
de_DE: de_DE, 1. Januar 1970, de_DE, de_DE
fr_FR: fr_FR, 1 janvier 1970, fr_FR, fr_FR
setDefault(es_ES): es_ES, 1 de enero de 1970, es_ES, es_ES
setDefault(""): fr_FR, 1 janvier 1970, fr_FR, fr_FR
C: en_US_POSIX, January 1, 1970, en_US_POSIX, en_US_POSIX
float(1767312000000)
float(1767323040000)
float(1767323045000)
