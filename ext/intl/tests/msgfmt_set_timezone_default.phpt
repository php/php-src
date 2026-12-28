--TEST--
MessageFormatter::getTimeZone() reports the time zone that format() uses
--EXTENSIONS--
intl
--INI--
date.timezone=Asia/Tokyo
--ENV--
TZ=UTC
--FILE--
<?php
$d = new DateTimeImmutable('2023-03-27 10:00:00', new DateTimeZone('UTC'));
$args = ['d' => $d, 'n' => 1];
$pattern = '{d, date,HH:mm} {n, plural, other{{d, date,HH:mm}}}';

echo "-- The default time zone is kept from the first format()\n";
$mf = new MessageFormatter('en', $pattern);
var_dump($mf->getTimeZone()->getID());
echo $mf->format($args), "\n";
date_default_timezone_set('America/New_York');
echo $mf->format($args), "\n";
var_dump($mf->getTimeZone()->getID());

echo "-- setTimeZone(null) goes back to the current default\n";
$mf->setTimeZone(null);
var_dump($mf->getTimeZone()->getID());
echo $mf->format($args), "\n";
date_default_timezone_set('Asia/Tokyo');

echo "-- __construct() called again goes back to the default\n";
$mf = new MessageFormatter('en', $pattern);
$mf->setTimeZone('Europe/Madrid');
echo $mf->format($args), "\n";
$mf->__construct('en', $pattern);
var_dump($mf->getTimeZone()->getID());
echo $mf->format($args), "\n";

echo "-- DateTimeZone with an offset or an abbreviation\n";
foreach (['+02:00', 'EST', '-00:30'] as $tz) {
    $mf = new MessageFormatter('en', $pattern);
    var_dump($mf->setTimeZone(new DateTimeZone($tz)));
    echo $mf->format($args), "\n";
}
echo "-- parse() does not keep the default time zone\n";
date_default_timezone_set('Asia/Tokyo');
$mf = new MessageFormatter('en', '{0,time,HH:mm}');
var_dump($mf->parse('10:00')[0]);
date_default_timezone_set('UTC');
var_dump($mf->getTimeZone()->getID());
echo $mf->format([0]), "\n";
echo "-- setPattern() takes the default time zone again when none was set\n";
date_default_timezone_set('Asia/Tokyo');
$mf = new MessageFormatter('en', '{0,time,HH:mm}');
echo $mf->format([0]), "\n";
date_default_timezone_set('UTC');
$mf->setPattern('{0,time,HH:mm}');
var_dump($mf->getTimeZone()->getID());
echo $mf->format([0]), "\n";
?>
--EXPECT--
-- The default time zone is kept from the first format()
string(10) "Asia/Tokyo"
19:00 19:00
19:00 19:00
string(10) "Asia/Tokyo"
-- setTimeZone(null) goes back to the current default
string(16) "America/New_York"
06:00 06:00
-- __construct() called again goes back to the default
12:00 12:00
string(10) "Asia/Tokyo"
19:00 19:00
-- DateTimeZone with an offset or an abbreviation
bool(true)
12:00 12:00
bool(true)
05:00 05:00
bool(true)
09:30 09:30
-- parse() does not keep the default time zone
float(3600)
string(3) "UTC"
00:00
-- setPattern() takes the default time zone again when none was set
09:00
string(3) "UTC"
00:00
