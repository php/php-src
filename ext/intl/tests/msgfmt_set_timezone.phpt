--TEST--
MessageFormatter::setTimeZone() and MessageFormatter::getTimeZone()
--EXTENSIONS--
intl
--INI--
date.timezone=Asia/Tokyo
--FILE--
<?php
$d = new DateTimeImmutable('2023-03-27 12:00:00', new DateTimeZone('Europe/Paris'));
$args = ['d' => $d, 'n' => 1];
$mf = new MessageFormatter('en', '{d, date,HH:mm} {n, plural, other{{d, date,HH:mm}}}');

var_dump($mf->getTimeZone()->getID());
echo $mf->format($args), "\n";

var_dump($mf->setTimeZone('Europe/Paris'));
var_dump($mf->getTimeZone()->getID());
echo $mf->format($args), "\n";

$mf->setTimeZone(new DateTimeZone('America/New_York'));
echo $mf->format($args), "\n";

$mf->setTimeZone(IntlTimeZone::createTimeZone('UTC'));
echo $mf->format($args), "\n";

echo "clone:\n";
$clone = clone $mf;
$mf->setTimeZone(null);
var_dump($clone->getTimeZone()->getID(), $mf->getTimeZone()->getID());
echo $mf->format($args), "\n";

echo "setPattern() keeps the time zone:\n";
$clone->setPattern('{d, date,HH:mm}');
echo $clone->format($args), "\n";

echo "invalid time zone:\n";
try {
    $clone->setTimeZone('No/Such_Zone');
} catch (IntlException $e) {
    echo $e->getMessage(), "\n";
}
var_dump($clone->getTimeZone()->getID());

echo "parse():\n";
$mf = new MessageFormatter('en', '{0, date,yyyy-MM-dd HH:mm}');
$mf->setTimeZone('Europe/Paris');
var_dump($mf->parse('2023-03-27 12:00')[0]);

echo "more than 10 arguments:\n";
$mf = new MessageFormatter('en', implode(' ', array_map(fn($i) => "{a$i, date,HH:mm}", range(1, 12))));
$mf->setTimeZone('Europe/Paris');
echo $mf->format(array_fill_keys(array_map(fn($i) => "a$i", range(1, 12)), $d)), "\n";

echo "IntlCalendar:\n";
$cal = IntlCalendar::createInstance('UTC');
$cal->setTime(1679911200000); // 2023-03-27 10:00 UTC
$mf = new MessageFormatter('en', '{c, date,HH:mm} {n, plural, other{{c, date,HH:mm}}}');
$mf->setTimeZone('Europe/Paris');
echo $mf->format(['c' => $cal, 'n' => 1]), "\n";
?>
--EXPECT--
string(10) "Asia/Tokyo"
19:00 19:00
bool(true)
string(12) "Europe/Paris"
12:00 12:00
06:00 06:00
10:00 10:00
clone:
string(3) "UTC"
string(10) "Asia/Tokyo"
19:00 19:00
setPattern() keeps the time zone:
10:00
invalid time zone:
MessageFormatter::setTimeZone(): No such time zone: "No/Such_Zone"
string(3) "UTC"
parse():
float(1679911200)
more than 10 arguments:
12:00 12:00 12:00 12:00 12:00 12:00 12:00 12:00 12:00 12:00 12:00 12:00
IntlCalendar:
12:00 12:00
