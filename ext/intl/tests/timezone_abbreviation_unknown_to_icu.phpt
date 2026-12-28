--TEST--
Time zone abbreviations that ICU does not know are converted to fixed offsets
--EXTENSIONS--
intl
--INI--
date.timezone=UTC
--FILE--
<?php
foreach (['2024-07-01T12:00:00Z', '2024-07-01 12:00:00 CEST', '2024-07-01 12:00:00 EDT'] as $date) {
    $dt = new DateTime($date);
    echo $dt->format('H:i P'), "\n";
    echo IntlDateFormatter::formatObject($dt, 'HH:mm xxx', 'en'), "\n";
    var_dump(IntlCalendar::fromDateTime($dt, 'en')->getTimeZone()->getID());
}

echo "-- DateTimeZone\n";
foreach (['Z', 'CEST', 'DMT'] as $abbr) {
    $tz = IntlTimeZone::fromDateTimeZone(new DateTimeZone($abbr));
    var_dump($tz->getID(), $tz->getRawOffset(), $tz->useDaylightTime());
}

$fmt = new IntlDateFormatter('en', timezone: new DateTimeZone('CEST'), pattern: 'HH:mm xxx');
echo $fmt->format(new DateTime('2024-07-01T12:00:00Z')), "\n";

echo "-- Abbreviations that ICU knows keep their ID\n";
foreach (['UTC', 'PST', 'CET'] as $abbr) {
    var_dump(IntlTimeZone::fromDateTimeZone(new DateTimeZone($abbr))->getID());
}
?>
--EXPECT--
12:00 +00:00
12:00 +00:00
string(3) "GMT"
12:00 +02:00
12:00 +02:00
string(9) "GMT+02:00"
12:00 -04:00
12:00 -04:00
string(9) "GMT-04:00"
-- DateTimeZone
string(3) "GMT"
int(0)
bool(false)
string(9) "GMT+02:00"
int(7200000)
bool(false)
string(12) "GMT-00:25:21"
int(-1521000)
bool(false)
14:00 +02:00
-- Abbreviations that ICU knows keep their ID
string(3) "UTC"
string(3) "PST"
string(3) "CET"
